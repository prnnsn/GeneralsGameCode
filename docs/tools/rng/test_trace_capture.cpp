// Independent golden fixture; not registered in engine CI or executed.
// Compile/run only after explicit owner permission.
#include "trace_capture.h"
#include <assert.h>
#include <string.h>

int main() {
    using namespace RngTrace;
    unsigned char data[RecordBytes + 1];
    memset(data, 0xa5, sizeof(data));
    const unsigned char expected[RecordBytes] = {
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x0c, 0xe4, 0x66, 0x43, 0x66, 0x00, 0x00, 0x00, 0x18, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x80, 0x00, 0x00, 0x80, 0x3f, 0x00, 0x00, 0x00, 0x80, 0x01, 0x00, 0x00, 0x00, 0x02, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00
    };
    const Event event = {0, RngEvent, 0x4366e40cU,
        Consumed | RealBits | HashBefore | HashAfter,
        0x80000000U, 0x3f800000U, 0x80000000U, 1, 2, 0};
    const Word words[6] = {0,1,2,3,4,5};
    assert(seedHash(words) == 0x40964454U);
    Capture capture;
    assert(!capture.append(event));
    capture.start(data, sizeof(data));
    assert(capture.append(event));
    assert(capture.sizeBytes() == RecordBytes);
    assert(memcmp(data, expected, RecordBytes) == 0);
    assert(data[RecordBytes] == 0xa5);
    assert(!capture.append(event));
    assert(capture.attempted() == 2 && capture.dropped() == 1);
    assert(memcmp(data, expected, RecordBytes) == 0);
    capture.stop();
    assert(!capture.append(event));
    assert(capture.attempted() == 2);
    capture.start(data, RecordBytes - 1);
    assert(!capture.append(event));
    assert(capture.sizeBytes() == 0 && capture.attempted() == 1 && capture.dropped() == 1);
    capture.start(0, RecordBytes);
    assert(!capture.append(event) && capture.dropped() == 1);
    capture.start(data, sizeof(data));
    assert(capture.append(event) && capture.attempted() == 1 && capture.dropped() == 0);
    const Word negativeZero = 0x80000000U;
    float f;
    memcpy(&f, &negativeZero, sizeof(f));
    assert(rawFloatBits(f) == negativeZero);
    return 0;
}
