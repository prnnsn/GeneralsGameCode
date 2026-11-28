"""Offline #131 prototype. No engine integration or automatic upload."""
import argparse
import json
import struct
import sys
import zlib

MAGIC = b"RNGTRC01"
HEADER = struct.Struct("<8sIII")  # magic, version, metadata length, CRC32
BLOCK = struct.Struct("<II")  # byte length, CRC32
EVENT = struct.Struct("<12I")
MAX_META = 1024 * 1024
MAX_BLOCK = 1024 * 1024
MAX_RECORDS = 1000000
MAX_WORD = 0xffffffff

def crc(data):
    return zlib.crc32(data) & MAX_WORD

def read_exact(f, n):
    data = f.read(n)
    if len(data) != n:
        raise ValueError("truncated trace")
    return data

def site_id(name):
    # FNV-1a over UTF-8 canonical source-relative identity.
    h = 2166136261
    for b in name.encode("utf-8"):
        h = ((h ^ b) * 16777619) & MAX_WORD
    return h

def dictionary(names):
    result = {}
    for name in names:
        k = str(site_id(name))
        if k in result and result[k] != name:
            raise ValueError("call-site ID collision")
        result[k] = name
    return result

def validate_meta(m):
    required = {"build", "match", "session", "mode", "filters", "sites",
                "attempted", "dropped", "exhausted", "complete"}
    if not isinstance(m, dict) or not required <= m.keys():
        raise ValueError("missing metadata")
    if any(not isinstance(m[k], str) or not m[k] for k in ("build", "match", "session")):
        raise ValueError("invalid identity")
    if m["mode"] not in ("BASIC", "RNG") or not isinstance(m["filters"], dict):
        raise ValueError("invalid mode/filters")
    if not isinstance(m["sites"], dict) or any(not isinstance(v, str) or not v for v in m["sites"].values()):
        raise ValueError("invalid dictionary")
    if dictionary(m["sites"].values()) != m["sites"]:
        raise ValueError("invalid dictionary IDs")
    if any(type(m[k]) is not int or not 0 <= m[k] <= MAX_WORD for k in ("attempted", "dropped")):
        raise ValueError("invalid counts")
    if m["dropped"] > m["attempted"] or type(m["complete"]) is not bool or type(m["exhausted"]) is not bool:
        raise ValueError("invalid coverage")

def validate_event(e, m, seq):
    frame, number, typ, site, flags, length, *_ = e
    if number != seq or typ not in (1, 2, 3) or length != 24 or str(site) not in m["sites"]:
        raise ValueError("invalid sequence/type/payload/site")
    if flags & ~31 or (m["mode"] == "BASIC" and typ == 1):
        raise ValueError("invalid flags or mode")

def load(f):
    magic, version, n, expected = HEADER.unpack(read_exact(f, HEADER.size))
    if magic != MAGIC or version != 1 or n > MAX_META:
        raise ValueError("unsupported header")
    raw = read_exact(f, n)
    if crc(raw) != expected:
        raise ValueError("metadata checksum mismatch")
    m = json.loads(raw)
    validate_meta(m)
    events = []
    while True:
        size, expected = BLOCK.unpack(read_exact(f, BLOCK.size))
        if size == 0:
            if expected != 0 or f.read(1):
                raise ValueError("invalid terminator")
            break
        if size > MAX_BLOCK or size % EVENT.size:
            raise ValueError("invalid block size")
        if len(events) + size // EVENT.size > MAX_RECORDS:
            raise ValueError("offline record limit exceeded")
        raw = read_exact(f, size)
        if crc(raw) != expected:
            raise ValueError("block checksum mismatch")
        for e in EVENT.iter_unpack(raw):
            validate_event(e, m, len(events))
            events.append(e)
    if len(events) != m["attempted"] - m["dropped"]:
        raise ValueError("capture count mismatch")
    return m, events

def pack(f, m, records):
    # Offline export of stopped capture bytes; validate before writing.
    validate_meta(m)
    if len(records) % EVENT.size or len(records) // EVENT.size != m["attempted"] - m["dropped"]:
        raise ValueError("capture count mismatch")
    if len(records) // EVENT.size > MAX_RECORDS:
        raise ValueError("offline record limit exceeded")
    for seq, e in enumerate(EVENT.iter_unpack(records)):
        validate_event(e, m, seq)
    raw = json.dumps(m, sort_keys=True, separators=(",", ":"), allow_nan=False).encode("utf-8")
    if len(raw) > MAX_META:
        raise ValueError("metadata too large")
    f.write(HEADER.pack(MAGIC, 1, len(raw), crc(raw)))
    f.write(raw)
    chunk = (MAX_BLOCK // EVENT.size) * EVENT.size
    for offset in range(0, len(records), chunk):
        data = records[offset:offset + chunk]
        f.write(BLOCK.pack(len(data), crc(data)))
        f.write(data)
    f.write(BLOCK.pack(0, 0))

def key(e):
    return e[0], e[2], e[3]  # frame, event kind, site

def compare(left, right):
    a, x = left
    b, y = right
    if any(a[k] != b[k] for k in ("build", "match", "mode", "filters")):
        return {"status": "incomparable", "reason": "identity/mode/filter mismatch"}
    for site in a["sites"].keys() & b["sites"].keys():
        if a["sites"][site] != b["sites"][site]:
            return {"status": "incomparable", "reason": "dictionary collision"}
    limited = any(m["dropped"] or m["exhausted"] or not m["complete"] for m in (a,b))
    for i, (u,v) in enumerate(zip(x,y)):
        if u == v:
            continue
        kind = "payload_difference"
        if key(u) != key(v):
            # Local evidence only; repeated call-sites make alignment ambiguous.
            candidates = []
            for d in range(1, 9):
                if i+d < len(x) and key(x[i+d]) == key(v):
                    candidates.append(("extra_left_candidate", d))
                if i+d < len(y) and key(y[i+d]) == key(u):
                    candidates.append(("extra_right_candidate", d))
            kind = candidates[0][0] if len(candidates) == 1 else "alignment_ambiguous"
        return {"status": "first_observed_difference", "index": i, "kind": kind,
                "left": u, "right": v, "limited_coverage": limited, "causality": "not established"}
    if len(x) != len(y):
        return {"status": "coverage_ends" if limited else "first_observed_difference",
                "index": min(len(x),len(y)), "kind": "different_record_counts",
                "left_count": len(x), "right_count": len(y), "causality": "not established"}
    return {"status": "matching_prefix" if limited else "matching_capture", "records": len(x),
            "causality": "not established"}

def main():
    p = argparse.ArgumentParser(description=__doc__)
    sub = p.add_subparsers(dest="cmd", required=True)
    c = sub.add_parser("compare"); c.add_argument("left"); c.add_argument("right")
    e = sub.add_parser("pack"); e.add_argument("metadata"); e.add_argument("records"); e.add_argument("output")
    args = p.parse_args()
    try:
        if args.cmd == "compare":
            with open(args.left, "rb") as f: left = load(f)
            with open(args.right, "rb") as f: right = load(f)
            result = compare(left, right)
            print(json.dumps(result, indent=2))
            return 0 if result["status"] == "matching_capture" else 1
        with open(args.metadata, encoding="utf-8") as f: meta = json.load(f)
        with open(args.records, "rb") as f: raw = f.read(MAX_RECORDS * EVENT.size + 1)
        # Exclusive creation prevents accidental overwrite.
        with open(args.output, "xb") as f: pack(f, meta, raw)
        return 0
    except (OSError, ValueError, UnicodeError, struct.error) as exc:
        print(str(exc), file=sys.stderr)
        return 2

if __name__ == "__main__":
    sys.exit(main())
