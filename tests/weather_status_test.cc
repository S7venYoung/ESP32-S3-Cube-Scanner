#include "../main/scanner/weather_status.h"
#include <cassert>
int main() {
    CubeWeatherCache cache;
    assert(!cache.Get(0).present);
    assert(cache.Apply("WEATHER1 4 930 0 3500", 1000000));
    auto data = cache.Get(1000000);
    assert(data.present && !data.stale && !data.is_day && data.temperature_deci_c == -70);
    assert(!cache.Get(100999999).stale);
    assert(cache.Get(101000000).stale);
    for (const char* invalid :
         {"WEATHER1 7 1000 1 0", "WEATHER1 3 199 1 0", "WEATHER1 3 1000 2 0",
          "WEATHER1 3 1000 1 -1", "WEATHER1 3 1000 1 604801", "WEATHER1 3 1000 1 0 extra",
          "WEATHER1 3 1000 1", "CODEX3 3 1000 1 0"})
        assert(!cache.Apply(invalid, 2000000));
    assert(cache.Get(2000000).temperature_deci_c == -70);
    assert(cache.Apply("WEATHER1 0 1000 1 0", 2000000));
    assert(!cache.Get(2000000).present);
    assert(cache.Apply("WEATHER1 3 1180 1 0", 3000000));
    assert(cache.Get(3603000000LL).stale);
    assert(cache.Get(0).stale);
}
