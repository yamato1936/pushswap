#include "starts.hpp"
extern "C" {
#include "push_swap.h"
}
namespace ps {
void enumerate_c_solutions(const State& initial, Deadline deadline,
        const std::function<void(std::vector<Op>)>& accept) {
    if (initial.n() <= 5 || initial.goal()) return;
    auto ranks = initial.a;
    t_solver p;
    if (!solver_init(&p, ranks.data(), initial.n())) return;
    struct Guard {
        t_solver* p;
        ~Guard() { solver_free(p); }
    } guard{&p};
    static_assert(static_cast<int>(ps::SA) == static_cast<int>(::SA)
                  && static_cast<int>(ps::PA) == static_cast<int>(::PA)
                  && static_cast<int>(ps::RRR) == static_cast<int>(::RRR),
                  "C and C++ operation enumerations must agree");
    const int count = std::min(8, initial.n());
    for (int mode = 0; mode < 16; ++mode) {
        for (int i = 0; i < count; ++i) {
            if (Clock::now() >= deadline) return;
            state_reset(&p.s, ranks.data(), initial.n());
            p.log.len = 0;
            p.log.ok = 1;
            sort_greedy(&p, static_cast<int>(static_cast<std::size_t>(i)*initial.n()/count), mode);
            if (!p.log.ok || !sorted(&p.s)) continue;
            std::vector<Op> ops;
            ops.reserve(p.log.len);
            for (std::size_t j = 0; j < p.log.len; ++j)
                ops.push_back(static_cast<Op>(p.log.data[j]));
            accept(std::move(ops));
        }
    }
}
} // namespace ps
