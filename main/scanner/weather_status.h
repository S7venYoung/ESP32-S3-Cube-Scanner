#pragma once
#include <cstdint>
#include <sstream>
#include <string>

struct CubeWeather {
    bool present = false, stale = false, is_day = true;
    uint8_t kind = 0;
    int16_t temperature_deci_c = 0;
};
class CubeWeatherCache {
public:
    bool Apply(const char* line, int64_t now_us) {
        if (!line || now_us < 0)
            return false;
        std::istringstream input(line);
        std::string command, extra;
        int kind, temperature, day, age;
        if (!(input >> command >> kind >> temperature >> day >> age) || command != "WEATHER1" ||
            (input >> extra) || kind < 0 || kind > 6 || temperature < 200 || temperature > 1600 ||
            day < 0 || day > 1 || age < 0 || age > 604800)
            return false;
        value_ = {kind != 0, false, day != 0, static_cast<uint8_t>(kind),
                  static_cast<int16_t>(temperature - 1000)};
        received_us_ = now_us;
        age_seconds_ = age;
        return true;
    }
    CubeWeather Get(int64_t now_us) const {
        auto result = value_;
        result.stale = result.present && (now_us < received_us_ ||
                                          age_seconds_ + (now_us - received_us_) / 1000000 >= 3600);
        return result;
    }

private:
    CubeWeather value_;
    int64_t received_us_ = 0;
    int age_seconds_ = 0;
};
CubeWeather GetCubeWeather();
