#pragma once
#include <cstdint>
#include <sstream>
#include <string>

class CubeHostClock {
public:
    bool Apply(const char* line, int64_t now_us) {
        if (!line || now_us < 0)
            return false;
        std::istringstream input(line);
        std::string command, extra;
        int64_t utc;
        int offset;
        if (!(input >> command >> utc >> offset) || command != "CLOCK1" || (input >> extra) ||
            utc < 1704067200LL || utc > 4102444800LL || offset < -50400 || offset > 50400)
            return false;
        local_epoch_ = utc + offset;
        received_us_ = now_us;
        present_ = true;
        return true;
    }
    bool Read(int64_t now_us, int64_t& local_epoch) const {
        if (!present_ || now_us < received_us_)
            return false;
        local_epoch = local_epoch_ + (now_us - received_us_) / 1000000;
        return true;
    }

private:
    bool present_ = false;
    int64_t local_epoch_ = 0, received_us_ = 0;
};
bool GetCubeHostLocalTime(int64_t& local_epoch);
