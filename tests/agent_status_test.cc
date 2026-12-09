#include "../main/scanner/agent_status.h"
#include <cassert>
int main() {
    CubeAgentCache cache;
    assert(cache.Read(0) == -1);
    for (int i = 0; i < 6; i++) {
        auto frame = "AGENT1 " + std::to_string(i);
        assert(cache.Apply(frame.c_str(), 100));
        assert(cache.Read(101) == i);
    }
    assert(!cache.Apply("AGENT1 6", 100));
    assert(!cache.Apply("AGENT1 1 extra", 100));
    assert(cache.Read(101) == 5);
    assert(cache.Read(10000100) == -1);
    assert(cache.Read(99) == -1);
}
