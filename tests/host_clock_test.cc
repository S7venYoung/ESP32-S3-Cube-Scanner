#include "../main/scanner/host_clock.h"
#include <cassert>
int main() {
    CubeHostClock clock;
    int64_t value = 0;
    assert(!clock.Read(0, value));
    assert(clock.Apply("CLOCK1 1704067200 28800", 1000000));
    assert(clock.Read(61000000, value) && value == 1704096060);
    assert(!clock.Apply("CLOCK1 1704067200 999999", 61000000));
    assert(!clock.Apply("CLOCK1 0 0", 61000000));
    assert(!clock.Apply("CLOCK1 1704067200 0 extra", 61000000));
    assert(clock.Read(61000000, value) && value == 1704096060);
    assert(clock.Apply("CLOCK1 1704067200 -18000", 61000000));
    assert(clock.Read(61000000, value) && value == 1704049200);
    assert(!clock.Read(0, value));
}
