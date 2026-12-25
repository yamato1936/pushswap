#pragma once
#include "state.hpp"
#include <optional>

namespace ps {
inline Op inverse(Op o) {
    if(o==PA)return PB;
    if(o==PB)return PA;
    if(o>=RA&&o<=RR)return static_cast<Op>(o+3);
    if(o>=RRA)return static_cast<Op>(o-3);
    return o;
}

// Exact search of all paths of length <= 2 between two states.
// Ignore no-op reverse pushes: only state-changing edges are reversible.
inline std::optional<std::vector<Op>> short_path(const State& from,const State& to,int limit) {
    if(from==to)return std::vector<Op>{};
    if(limit<1)return std::nullopt;
    for(int o=0;o<11;++o){
        auto s=from;apply(s,static_cast<Op>(o));
        if(s==to)return std::vector<Op>{static_cast<Op>(o)};
    }
    if(limit<2)return std::nullopt;
    std::array<State,11> reverse;
    for(int o=0;o<11;++o){reverse[o]=to;apply(reverse[o],static_cast<Op>(o));}
    for(int o=0;o<11;++o){
        auto s=from;apply(s,static_cast<Op>(o));
        if(s==from)continue;
        for(int r=0;r<11;++r){
            if(reverse[r]==to||!(s==reverse[r]))continue;
            State verify=s;apply(verify,inverse(static_cast<Op>(r)));
            if(verify==to)return std::vector<Op>{static_cast<Op>(o),inverse(static_cast<Op>(r))};
        }
    }
    return std::nullopt;
}

inline std::vector<Op> optimize_local(const State& initial,std::vector<Op> ops) {
    // A fixed number of passes keeps runtime bounded.
    for(int pass=0;pass<2;++pass){
        std::vector<Op> out;State current=initial;
        std::size_t i=0;
        while(i<ops.size()){
            int window=static_cast<int>(std::min<std::size_t>(3,ops.size()-i));
            State end=current;
            for(int w=0;w<window;++w)apply(end,ops[i+w]);
            auto path=short_path(current,end,window-1);
            if(path){
                out.insert(out.end(),path->begin(),path->end());
                current=std::move(end);i+=window;
            }else{
                apply(current,ops[i]);out.push_back(ops[i]);++i;
            }
        }
        if(out.size()>=ops.size()||!valid(initial,out))break;
        ops=std::move(out);
    }
    return ops;
}
}
