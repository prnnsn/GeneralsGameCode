// Owner-directed internal prototype for #131. Not wired into either engine build.
// TheSuperHackers @feature Bounded, single-producer diagnostic record capture.
// Caller owns storage and lifetime; export only after capture stops.
#ifndef RNG_TRACE_CAPTURE_H
#define RNG_TRACE_CAPTURE_H
#include <limits.h>
#include <stddef.h>
#include <string.h>

namespace RngTrace {
typedef unsigned int Word;
typedef char Require32BitWord[(UINT_MAX == 0xffffffffU && CHAR_BIT == 8) ? 1 : -1];
enum { RecordBytes = 48, Basic = 1, Rng = 2, RngEvent = 1, CrcEvent = 2, SeedEvent = 3 };
enum { Unchanged = 1, Consumed = 2, RealBits = 4, Cumulative = 8, NoFrame = 16,
       HashBefore = 32, HashAfter = 64 };
// Diagnostic FNV-1a over six little-endian words, never the engine's CRC.
inline Word seedHash(const Word (&words)[6]) {
    Word hash = 2166136261U;
    for (unsigned i = 0; i < 6; ++i) {
        Word word = words[i];
        for (unsigned j = 0; j < 4; ++j) {
            hash = (hash ^ (word & 255U)) * 16777619U;
            word >>= 8;
        }
    }
    return hash;
}
inline void putWord(unsigned char* out, Word n) {
    for (unsigned i = 0; i < 4; ++i) { out[i] = (unsigned char)(n & 255U); n >>= 8; }
}
inline Word rawFloatBits(float value) {
    typedef char RequireFloat32[(sizeof(float) == sizeof(Word)) ? 1 : -1];
    (void)sizeof(RequireFloat32);
    Word bits; memcpy(&bits, &value, sizeof(bits)); return bits;
}
// Payload interpretation is event-specific; no native structs on wire.
struct Event {
    Word frame, type, site, flags, a, b, result, before, after, aux;
};
class Capture {
public:
    Capture() : data_(0), capacity_(0), count_(0), next_(0), dropped_(0), exhausted_(false), active_(false) {}
    void start(unsigned char* storage, size_t bytes) {
        data_ = storage; capacity_ = storage ? bytes / RecordBytes : 0;
        count_ = 0; next_ = 0; dropped_ = 0; exhausted_ = false; active_ = true;
    }
    void stop() { active_ = false; }
    bool append(const Event& e) {
        if (!active_ || exhausted_) return false;
        // Reserve UINT_MAX as the exhaustion sentinel; never wrap sequence.
        if (next_ == UINT_MAX) { exhausted_ = true; return false; }
        const Word seq = next_++;
        if (count_ == capacity_) { ++dropped_; return false; }
        unsigned char* out = data_ + count_ * RecordBytes;
        const Word words[12] = {e.frame, seq, e.type, e.site, e.flags, 24,
            e.a, e.b, e.result, e.before, e.after, e.aux};
        for (unsigned i = 0; i < 12; ++i) putWord(out + i * 4, words[i]);
        ++count_; return true;
    }
    const unsigned char* data() const { return data_; }
    size_t sizeBytes() const { return count_ * RecordBytes; }
    Word attempted() const { return next_; }
    Word dropped() const { return dropped_; }
    bool exhausted() const { return exhausted_; }
private:
    Capture(const Capture&);
    Capture& operator=(const Capture&);
    unsigned char* data_;
    size_t capacity_, count_;
    Word next_, dropped_;
    bool exhausted_, active_;
};
} // namespace RngTrace
#endif
