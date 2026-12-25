#pragma once
#include "window_dp.hpp"
#include <random>

namespace ps {
// P: removal order, C: circular B order, Q: insertion order.
// The complement of P must be circularly increasing in the original A.
struct Genome {
    std::vector<int> push, cycle, query;
};
inline void canonical_cycle(std::vector<int>& c) {
    if(!c.empty())std::rotate(c.begin(),std::min_element(c.begin(),c.end()),c.end());
}
inline bool genome_valid(const State& initial,const Genome& g) {
    const int n=initial.n();
    if(!initial.b.empty()||g.push.empty()||g.push.size()>=initial.a.size()||
       g.cycle.size()!=g.push.size()||g.query.size()!=g.push.size())return false;
    std::vector<int> seen(n,0);
    for(auto* v:{&g.push,&g.cycle,&g.query}){
        int flag=v==&g.push?1:v==&g.cycle?2:4;
        for(int x:*v){if(x<0||x>=n||(seen[x]&flag))return false;seen[x]|=flag;}
    }
    std::vector<int> keep;
    for(int x:initial.a){if(seen[x]==0)keep.push_back(x);else if(seen[x]!=7)return false;}
    return !keep.empty()&&descents(keep,true)==0;
}
inline std::size_t genome_cost(const State& initial,const Genome& g) {
    if(!genome_valid(initial,g))return std::numeric_limits<std::size_t>::max();
    const int n=initial.n(),r=static_cast<int>(g.push.size());
    Fenwick source(n),b(r),a(n);
    std::vector<int> pos(n),cp(n,-1);
    for(int i=0;i<n;++i){pos[initial.a[i]]=i;source.add(i,1);}
    for(int i=0;i<r;++i)cp[g.cycle[i]]=i;
    int atop=0,btop=0,m=n,k=0;
    std::size_t cost=0;
    for(int x:g.push) {
        int p=pos[x],q=cp[x];
        int i=source.circular(atop,p,m),j=k?b.circular(btop,q,k)%k:0;
        cost+=rotation_cost(i,j,m,k)+1;
        source.add(p,-1);b.add(q,1);
        atop=(p+1)%n;btop=q;--m;++k;
    }
    while(cp[initial.a[atop]]>=0)atop=(atop+1)%n;
    atop=initial.a[atop];
    for(int x:initial.a)if(cp[x]<0)a.add(x,1);
    for(int x:g.query){
        int p=cp[x],i=a.circular(atop,x,m)%m,j=b.circular(btop,p,k);
        cost+=rotation_cost(i,j,m,k)+1;
        a.add(x,1);b.add(p,-1);
        atop=x;btop=(p+1)%r;++m;--k;
    }
    return cost+std::min(atop,n-atop);
}
inline std::vector<int> cycle_positions(const Genome& g,int n){
    std::vector<int> pos(n,-1);
    for(int i=0;i<static_cast<int>(g.cycle.size());++i)pos[g.cycle[i]]=i;
    return pos;
}
inline void push_to_b(State& s,int i,int j,std::vector<Op>* ops=nullptr){
    auto [a,b]=rotation_choice(i,j,s.a.size(),s.b.size());
    if(ops){auto path=rotation_path(i,j,s.a.size(),s.b.size());ops->insert(ops->end(),path.begin(),path.end());ops->push_back(PB);}
    rotate_by(s.a,a);rotate_by(s.b,b);
    s.b.insert(s.b.begin(),s.a.front());s.a.erase(s.a.begin());
}
// For every absent cycle rank, locate its circular successor in B.
inline std::vector<int> b_targets(const State& s,const std::vector<int>& cp,int r){
    std::vector<int> t(r,-1);
    if(s.b.empty())return std::vector<int>(r,0);
    for(int i=0;i<static_cast<int>(s.b.size());++i)t[cp[s.b[i]]]=i;
    int p=*std::find_if(t.begin(),t.end(),[](int x){return x>=0;});
    for(int x=r-1;x>=0;--x){if(t[x]>=0)p=t[x];else t[x]=p;}
    return t;
}
inline Start genome_start(const State& initial,const Genome& g){
    Start start{initial,{},g.query,0};
    auto cp=cycle_positions(g,initial.n());
    for(int x:g.push){
        auto t=b_targets(start.state,cp,g.cycle.size());
        int i=static_cast<int>(std::find(start.state.a.begin(),start.state.a.end(),x)-start.state.a.begin());
        push_to_b(start.state,i,t[cp[x]],&start.prefix);
    }
    return start;
}
// Physical state after P is determined by K, C and the last PB only.
// Avoid replaying O(n^2) vector rotations when no primitive prefix is needed.
inline State genome_phase_state(const State& initial,const Genome& g){
    const int n=initial.n(),r=static_cast<int>(g.cycle.size()),last=g.push.back();
    auto cp=cycle_positions(g,n);
    int p=static_cast<int>(std::find(initial.a.begin(),initial.a.end(),last)-initial.a.begin());
    State s;
    for(int i=1;i<n;++i){int x=initial.a[(p+i)%n];if(cp[x]<0)s.a.push_back(x);}
    for(int i=0;i<r;++i)s.b.push_back(g.cycle[(cp[last]+i)%r]);
    return s;
}
inline std::vector<Op> decode_genome(const State& initial,const Genome& g) {
    if(!genome_valid(initial,g))throw std::runtime_error("invalid genome");
    auto st=genome_start(initial,g);std::vector<Op> ops;
    auto c=evaluate(st,g.query,&ops);
    if(c!=genome_cost(initial,g)||ops.size()!=c||!valid(initial,ops))
        throw std::runtime_error("genome reconstruction mismatch");
    return ops;
}
inline std::optional<Genome> extract_genome(const State& initial,const std::vector<Op>& ops){
    auto st=extract_start(initial,ops);
    if(!st)return std::nullopt;
    Genome g{{},st->state.b,st->order};State s=initial;
    for(Op o:st->prefix){
        if(o==PB&&!s.a.empty())g.push.push_back(s.a.front());
        apply(s,o);
    }
    canonical_cycle(g.cycle);
    if(!genome_valid(initial,g))return std::nullopt;
    return g;
}
inline void greedy_push(const State& initial,Genome& g,std::mt19937& rng,int noise=0){
    State s=initial;auto cp=cycle_positions(g,initial.n());g.push.clear();
    while(g.push.size()<g.cycle.size()){
        auto t=b_targets(s,cp,g.cycle.size());int bi=-1,bj=0,best=1000000000;
        for(int i=0;i<static_cast<int>(s.a.size());++i){
            int x=s.a[i];if(cp[x]<0)continue;
            int j=t[cp[x]];
            int c=rotation_cost(i,j,s.a.size(),s.b.size())*8+(noise?static_cast<int>(rng()%noise):0);
            if(c<best){bi=i;bj=j;best=c;}
        }
        g.push.push_back(s.a[bi]);push_to_b(s,bi,bj);
    }
}
inline void greedy_query(const State& initial,Genome& g){
    auto s=genome_phase_state(initial,g);g.query.clear();greedy_finish(s,g.query);
}
inline void shuffle_mutation(std::vector<int>& v,std::mt19937& rng){
    int n=static_cast<int>(v.size());if(n<2)return;
    int i=rng()%n,j=rng()%n;
    if(rng()%3){int d=1+static_cast<int>(rng()%std::min(12,n-1));j=(i+(rng()%2?d:n-d))%n;}
    if(i==j)return;
    switch(rng()%3){
        case 0:std::swap(v[i],v[j]);break;
        case 1:{int x=v[i];v.erase(v.begin()+i);v.insert(v.begin()+j,x);break;}
        default:if(i>j)std::swap(i,j);std::reverse(v.begin()+i,v.begin()+j+1);break;
    }
}
inline void repair(std::vector<int>& v,const std::vector<bool>& removed,std::mt19937& rng){
    std::vector<bool> seen(removed.size(),false);
    v.erase(std::remove_if(v.begin(),v.end(),[&](int x){if(!removed[x]||seen[x])return true;seen[x]=true;return false;}),v.end());
    for(int x=0;x<static_cast<int>(removed.size());++x)
        if(removed[x]&&!seen[x])v.insert(v.begin()+rng()%(v.size()+1),x);
}
inline bool keep_valid(const State& initial,const std::vector<bool>& rem){
    std::vector<int> keep;for(int x:initial.a)if(!rem[x])keep.push_back(x);
    return !keep.empty()&&keep.size()<initial.a.size()&&descents(keep,true)==0;
}
inline void change_keep(const State& initial,Genome& g,std::mt19937& rng){
    int n=initial.n();std::vector<bool> rem(n,false);
    for(int x:g.push)rem[x]=true;
    // Add/drop a retained element, or exchange one retained and one removed.
    auto trial=rem;
    if(rng()%3!=0){int x;do{x=rng()%n;}while(trial[x]);trial[x]=true;}
    if(rng()%4!=0){
        int x=g.push[rng()%g.push.size()];trial[x]=false;
        // Prefer an exchange that preserves the circular increasing subsequence.
        for(int i=0;i<12&&!keep_valid(initial,trial);++i){
            trial[x]=true;x=g.push[rng()%g.push.size()];trial[x]=false;
        }
    }
    if(!keep_valid(initial,trial))return;
    repair(g.push,trial,rng);repair(g.cycle,trial,rng);repair(g.query,trial,rng);
    canonical_cycle(g.cycle);
}
inline std::vector<int> order_cross(std::vector<int> a,std::vector<int> b,const std::vector<bool>& rem,std::mt19937& rng){
    repair(a,rem,rng);repair(b,rem,rng);
    int n=static_cast<int>(a.size());if(n<2)return a;
    int i=rng()%n,j=rng()%n;if(i>j)std::swap(i,j);
    std::vector<int> out(n,-1);std::vector<bool> used(rem.size(),false);
    for(int k=i;k<=j;++k){out[k]=a[k];used[a[k]]=true;}
    int p=(j+1)%n;
    for(int k=0;k<n;++k){
        int x=b[(j+1+k)%n];if(used[x])continue;
        out[p]=x;p=(p+1)%n;
    }
    return out;
}
inline Genome crossover(const State& initial,const Genome& a,const Genome& b,std::mt19937& rng){
    std::vector<bool> rem(initial.n(),false);
    for(int x:a.push)rem[x]=true;
    Genome g{order_cross(a.push,b.push,rem,rng),order_cross(a.cycle,b.cycle,rem,rng),order_cross(a.query,b.query,rem,rng)};
    canonical_cycle(g.cycle);return g;
}
// Transform PB into PA by exchanging stack roles and relabeling ranks in C
// order. Fix the first push, then exact-window DP can optimize the suffix.
inline void polish_push(const State& initial,Genome& g,int from,int length){
    if(g.push.size()<3||from<1||length<2)return;
    int n=initial.n(),r=static_cast<int>(g.cycle.size());
    auto cp=cycle_positions(g,n);
    std::vector<int> inverse=g.cycle;
    for(int x:initial.a)if(cp[x]<0){cp[x]=static_cast<int>(inverse.size());inverse.push_back(x);}
    State s=initial;int first=g.push.front();
    int i=static_cast<int>(std::find(s.a.begin(),s.a.end(),first)-s.a.begin());
    push_to_b(s,i,0);
    State mapped;for(int x:s.b)mapped.a.push_back(cp[x]);for(int x:s.a)mapped.b.push_back(cp[x]);
    Start start{mapped,{}, {},0};std::vector<int> order;
    for(int k=1;k<r;++k)order.push_back(cp[g.push[k]]);
    order=reorder_window(start,order,from-1,std::min(length,r-from));
    for(int k=1;k<r;++k)g.push[k]=inverse[order[k-1]];
}
inline void polish_query(const State& initial,Genome& g,int from,int length){
    Start st{genome_phase_state(initial,g),{},g.query,0};
    g.query=reorder_window(st,g.query,from,std::min(length,static_cast<int>(g.query.size())-from));
}
} // namespace ps
