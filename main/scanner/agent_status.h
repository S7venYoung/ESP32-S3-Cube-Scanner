#pragma once
#include <cstdint>
#include <sstream>
#include <string>
class CubeAgentCache {
public:
    bool Apply(const char* line, int64_t now) {
        std::istringstream input(line ? line : "");
        std::string command, extra;
        int state;
        if (now < 0 || !(input >> command >> state) || command != "AGENT1" || (input >> extra) ||
            state < 0 || state > 5)
            return false;
        state_ = state;
        at_ = now;
        return true;
    }
    int Read(int64_t now) const {
        return at_ >= 0 && now >= at_ && now - at_ < 10000000 ? state_ : -1;
    }

private:
    int state_ = 0;
    int64_t at_ = -1;
};
int GetCubeAgentState();
