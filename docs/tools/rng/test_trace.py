"""Unexecuted acceptance fixtures for the offline prototype."""
import io
import unittest
import trace as t

class TraceTest(unittest.TestCase):
    def setUp(self):
        self.site = t.site_id("Core/example.cpp:42:logic-int")
        self.meta = dict(build="build-A", match="fixture-A", session="client-A", mode="RNG",
                         filters={}, sites=t.dictionary(["Core/example.cpp:42:logic-int"]),
                         attempted=1, dropped=0, complete=True, exhausted=False)
        self.event = (0, 0, 1, self.site, 6, 24, 0x80000000, 0x3f800000,
                      0x80000000, 1, 2, 0)

    def encode(self, meta=None, events=None):
        f = io.BytesIO()
        t.pack(f, self.meta if meta is None else meta,
               b"".join(t.EVENT.pack(*e) for e in ([self.event] if events is None else events)))
        return f.getvalue()

    def test_roundtrip_and_raw_bits(self):
        raw = self.encode()
        self.assertEqual(raw[:8], b"RNGTRC01")
        self.assertEqual(t.load(io.BytesIO(raw)), (self.meta, [self.event]))

    def test_bad_inputs(self):
        raw = self.encode()
        for bad in (raw[:-1], raw[:8]+b"\x02"+raw[9:], raw[:-9]+bytes([raw[-9]^1])+raw[-8:]):
            with self.assertRaises(ValueError): t.load(io.BytesIO(bad))

    def test_payload_difference(self):
        changed = list(self.event); changed[9] = 10
        result = t.compare((self.meta,[self.event]),(self.meta,[tuple(changed)]))
        self.assertEqual(result["kind"], "payload_difference")

    def test_filter_and_gap(self):
        self.assertEqual(t.compare((self.meta,[self.event]),(dict(self.meta,filters={"frame":1}),[]))["status"],"incomparable")
        gap = dict(self.meta, attempted=2, dropped=1)
        left = t.load(io.BytesIO(self.encode(gap)))
        self.assertEqual(t.compare(left,(self.meta,[self.event]))["status"],"matching_prefix")

    def test_dictionary_validation(self):
        with self.assertRaises(ValueError):
            self.encode(dict(self.meta,sites={"0":"incorrect"}))

    def test_insert_candidate(self):
        other = t.site_id("Core/example.cpp:43:logic-int")
        m = dict(self.meta,sites=t.dictionary(["Core/example.cpp:42:logic-int","Core/example.cpp:43:logic-int"]))
        extra = list(self.event); extra[3] = other
        shifted = list(self.event); shifted[1] = 1
        result=t.compare((dict(m,attempted=2),[tuple(extra),tuple(shifted)]),(m,[self.event]))
        self.assertEqual(result["kind"],"extra_left_candidate")

if __name__ == "__main__":
    unittest.main()
