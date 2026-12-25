#pragma once
#include "optimizer.hpp"

namespace ps {
// A ranked permutation p maps position i to rank p[i]. Its inverse
// maps rank to position. The operations are independent of the labels.
inline State inverse_permutation(const State& s){
    if(!s.b.empty())throw std::runtime_error("inverse permutation requires empty B");
    int n=s.n();State t; t.a.assign(n,-1);
    for(int i=0;i<n;++i){
        int x=s.a[i];
        if(x<0||x>=n||t.a[x]>=0)throw std::runtime_error("not a ranked permutation");
        t.a[x]=i;
    }
    return t;
}
// If W sorts p, inverse(W) sorts p^-1: relabel by p^-1 and reverse.
// Pushes on an empty source are not bijective; discard those no-ops
// before reversal. All swaps and rotations are reversible at fixed sizes.
inline std::vector<Op> inverse_solution(const State& initial,const std::vector<Op>& ops){
    State s=initial;std::vector<Op> result;result.reserve(ops.size());
    for(Op o:ops){
        if((o==PA&&s.b.empty())||(o==PB&&s.a.empty()))continue;
        apply(s,o);result.push_back(inverse(o));
    }
    if(!s.goal())throw std::runtime_error("invalid source solution");
    std::reverse(result.begin(),result.end());
    if(!valid(inverse_permutation(initial),result))
        throw std::runtime_error("inverse solution mismatch");
    return result;
}
} // namespace ps
