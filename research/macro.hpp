#pragma once
#include "starts.hpp"
#include <limits>
#include <optional>

namespace ps {
// A macro has its actual signed rotations and one PA. Directly rotate
// vectors once rather than replaying every single primitive while searching.
struct Move {
    int a, b, j, cost;
};
inline int signed_cost(int a, int b) {
    return ((a>=0&&b>=0)||(a<=0&&b<=0)) ? std::max(std::abs(a),std::abs(b))
                                        : std::abs(a)+std::abs(b);
}
inline Move move_at(const State& s, const std::vector<int>& target, int j) {
    auto [a,b]=rotation_choice(target[s.b[j]],j,s.a.size(),s.b.size());
    return {a,b,j,signed_cost(a,b)+1};
}
inline void rotate_by(std::vector<int>& v,int offset) {
    if (offset<0) offset+=static_cast<int>(v.size());
    if (offset) std::rotate(v.begin(),v.begin()+offset,v.end());
}
inline void apply_move(State& s,const Move& m,std::vector<Op>* ops=nullptr) {
    if (ops) {
        int a=m.a,b=m.b;
        while(a>0&&b>0){ops->push_back(RR);--a;--b;}
        while(a<0&&b<0){ops->push_back(RRR);++a;++b;}
        while(a>0){ops->push_back(RA);--a;} while(a<0){ops->push_back(RRA);++a;}
        while(b>0){ops->push_back(RB);--b;} while(b<0){ops->push_back(RRB);++b;}
        ops->push_back(PA);
    }
    rotate_by(s.a,m.a);
    rotate_by(s.b,m.b);
    s.a.insert(s.a.begin(),s.b.front());
    s.b.erase(s.b.begin());
}
inline int finish_cost(const State& s) {
    if(s.a.empty())return 0;
    int p=static_cast<int>(std::min_element(s.a.begin(),s.a.end())-s.a.begin());
    return std::min(p,static_cast<int>(s.a.size())-p);
}
inline Move greedy_move(const State& s) {
    auto t=targets(s);
    Move best=move_at(s,t,0);
    for(int j=1;j<static_cast<int>(s.b.size());++j) {
        auto m=move_at(s,t,j);
        if(m.cost<best.cost)best=m;
    }
    return best;
}
inline int rollout_cost(State s,int depth) {
    int cost=0;
    for(int i=0;i<depth&&!s.b.empty();++i) {
        auto m=greedy_move(s);
        cost+=m.cost;apply_move(s,m);
    }
    return cost+(s.b.empty()?finish_cost(s):0);
}
inline void greedy_finish(State& s,std::vector<int>& order) {
    while(!s.b.empty()) {
        auto m=greedy_move(s);
        order.push_back(s.b[m.j]);apply_move(s,m);
    }
}
inline std::optional<Start> extract_start(const State& initial,const std::vector<Op>& ops) {
    State s=initial;std::size_t k=0;
    while(k<ops.size()&&ops[k]!=PA)apply(s,ops[k++]);
    if(s.a.empty()||s.b.empty()||descents(s.a,true)!=0)return std::nullopt;
    Start start{s,{ops.begin(),ops.begin()+k},{},ops.size()};
    for(;k<ops.size();++k) {
        if(ops[k]==PB)return std::nullopt;
        if(ops[k]==PA&&!s.b.empty())start.order.push_back(s.b.front());
        apply(s,ops[k]);
    }
    if(!s.goal()||start.order.size()!=start.state.b.size())return std::nullopt;
    return start;
}
// Fixed insertion orders can be evaluated without constructing stacks.
// Fenwick trees count present A ranks and surviving positions in the original
// circular B order; this reduces a full order evaluation to O(n log n).
class Fenwick {
    std::vector<int> tree;
public:
    explicit Fenwick(int n):tree(n+1,0){}
    void add(int p,int delta){for(++p;p<static_cast<int>(tree.size());p+=p&-p)tree[p]+=delta;}
    int prefix(int p) const {int s=0;for(;p>0;p-=p&-p)s+=tree[p];return s;}
    int circular(int from,int to,int total) const {
        return prefix(to)-prefix(from)+(to<from?total:0);
    }
};
inline std::size_t partial_order_cost(const Start& st,const std::vector<int>& order) {
    const int n=st.state.n(),bsize=static_cast<int>(st.state.b.size());
    if(order.size()>st.state.b.size()||st.state.a.empty())return std::numeric_limits<std::size_t>::max();
    if(order.empty())return st.prefix.size()+(st.state.b.empty()?finish_cost(st.state):0);
    Fenwick a(n),b(bsize);std::vector<int> pos(n,-1);
    for(int x:st.state.a)a.add(x,1);
    for(int i=0;i<bsize;++i){b.add(i,1);pos[st.state.b[i]]=i;}
    int m=static_cast<int>(st.state.a.size()),k=bsize,atop=st.state.a.front(),btop=0;
    std::size_t cost=st.prefix.size();
    for(int x:order){
        if(x<0||x>=n||pos[x]<0)return std::numeric_limits<std::size_t>::max();
        int p=pos[x];
        int i=a.circular(atop,x,m)%m,j=b.circular(btop,p,k);
        cost+=rotation_cost(i,j,m,k)+1;
        a.add(x,1);b.add(p,-1);pos[x]=-1;
        atop=x;btop=(p+1)%bsize;++m;--k;
    }
    return cost+(k==0?std::min(atop,n-atop):0);
}
inline std::size_t evaluate_fast(const Start& st,const std::vector<int>& order) {
    if(order.size()!=st.state.b.size())return std::numeric_limits<std::size_t>::max();
    return partial_order_cost(st,order);
}
inline State after_prefix(const Start& start,const std::vector<int>& order,int count) {
    if(!count)return start.state;
    int n=start.state.n(),last=order[count-1];
    std::vector<bool> in_a(n,false);
    for(int x:start.state.a)in_a[x]=true;
    for(int i=0;i<count;++i)in_a[order[i]]=true;
    State s;
    for(int i=0;i<n;++i){int x=(i+last)%n;if(in_a[x])s.a.push_back(x);}
    auto& b=start.state.b;int m=static_cast<int>(b.size());
    int pos=static_cast<int>(std::find(b.begin(),b.end(),last)-b.begin());
    for(int i=1;i<=m;++i){int x=b[(pos+i)%m];if(!in_a[x])s.b.push_back(x);}
    return s;
}
inline std::size_t evaluate(const Start& start,const std::vector<int>& order,
        std::vector<Op>* ops=nullptr) {
    if(!ops)return evaluate_fast(start,order);
    State s=start.state;
    std::size_t cost=start.prefix.size();
    if(ops)*ops=start.prefix;
    for(int x:order){
        auto it=std::find(s.b.begin(),s.b.end(),x);
        if(it==s.b.end())return std::numeric_limits<std::size_t>::max();
        auto t=targets(s);auto m=move_at(s,t,static_cast<int>(it-s.b.begin()));
        cost+=m.cost;apply_move(s,m,ops);
    }
    if(!s.b.empty())return std::numeric_limits<std::size_t>::max();
    cost+=finish_cost(s);
    if(ops)finalize(s,*ops);
    return cost;
}
inline std::string signature(const State& s) {
    std::string key;key.reserve((s.n()+1)*sizeof(int));
    auto append=[&](int x){key.append(reinterpret_cast<const char*>(&x),sizeof(x));};
    append(static_cast<int>(s.a.size()));
    for(int x:s.a)append(x);
    for(int x:s.b)append(x);
    return key;
}
} // namespace ps
