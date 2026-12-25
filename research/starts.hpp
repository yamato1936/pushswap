#pragma once
#include "state.hpp"
#include <chrono>
#include <functional>

namespace ps {
using Clock = std::chrono::steady_clock;
using Deadline = Clock::time_point;
struct Start {
    State state;
    std::vector<Op> prefix;
    std::vector<int> order;
    std::size_t original_cost = 0;
};

// The same C-generated partitions used by the mandatory solver, not just
// the single winning partition. Callback can stop enumeration by deadline.
void enumerate_c_solutions(const State& initial, Deadline deadline,
    const std::function<void(std::vector<Op>)>& accept);
}
