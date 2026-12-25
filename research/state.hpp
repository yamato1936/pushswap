#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <numeric>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <vector>

namespace ps {
enum Op { SA, SB, SS, PA, PB, RA, RB, RR, RRA, RRB, RRR };
inline constexpr std::array<const char*, 11> names{
    "sa","sb","ss","pa","pb","ra","rb","rr","rra","rrb","rrr"};
struct State {
    std::vector<int> a, b;
    int n() const { return static_cast<int>(a.size()+b.size()); }
    bool goal() const { return b.empty() && std::is_sorted(a.begin(),a.end()); }
    bool operator==(const State& s) const { return a==s.a && b==s.b; }
};
inline State goal(int n) {
    State s; s.a.resize(n); std::iota(s.a.begin(),s.a.end(),0); return s;
}
inline State ranks(std::vector<int> v) {
    auto sorted=v; std::sort(sorted.begin(),sorted.end());
    if (std::adjacent_find(sorted.begin(),sorted.end())!=sorted.end())
        throw std::runtime_error("duplicate");
    for(auto& x:v) x=static_cast<int>(std::lower_bound(sorted.begin(),sorted.end(),x)-sorted.begin());
    return {v,{}};
}
inline void apply(State& s, Op o) {
    auto sw=[](auto& v){if(v.size()>1) std::swap(v[0],v[1]);};
    auto ro=[](auto& v){if(v.size()>1) std::rotate(v.begin(),v.begin()+1,v.end());};
    auto rr=[](auto& v){if(v.size()>1) std::rotate(v.begin(),v.end()-1,v.end());};
    auto push=[](auto& a,auto& b){if(!b.empty()){a.insert(a.begin(),b.front());b.erase(b.begin());}};
    if(o==SA||o==SS) sw(s.a);
    if(o==SB||o==SS) sw(s.b);
    if(o==RA||o==RR) ro(s.a);
    if(o==RB||o==RR) ro(s.b);
    if(o==RRA||o==RRR) rr(s.a);
    if(o==RRB||o==RRR) rr(s.b);
    if(o==PA) push(s.a,s.b);
    if(o==PB) push(s.b,s.a);
}
inline Op parse_op(const std::string& str) {
    auto it=std::find(names.begin(),names.end(),str);
    if(it==names.end()) throw std::runtime_error("invalid instruction");
    return static_cast<Op>(it-names.begin());
}
inline std::uint64_t key(const State& s) {
    if(s.n()>8) throw std::runtime_error("PDB supports n<=8");
    std::uint64_t k=0;
    for(int x:s.a) k=(k<<3)|x;
    for(int x:s.b) k=(k<<3)|x;
    return (k<<4)|s.a.size();
}
inline State unpack(std::uint64_t k,int n) {
    int split=static_cast<int>(k&15); k>>=4;
    State s; s.a.resize(split); s.b.resize(n-split);
    for(int i=n-1;i>=0;--i,k>>=3) (i<split?s.a[i]:s.b[i-split])=k&7;
    return s;
}
using Distances=std::unordered_map<std::uint64_t,int>;
inline Distances exact_bfs(int n) {
    if(n<1||n>8) throw std::runtime_error("n must be 1..8");
    Distances d; auto start=key(goal(n)); d[start]=0;
    std::vector<std::uint64_t> q{start};
    for(std::size_t i=0;i<q.size();++i) {
        auto s=unpack(q[i],n); int next=d.at(q[i])+1;
        for(int op=0;op<11;++op) {
            auto t=s; apply(t,static_cast<Op>(op)); auto k=key(t);
            if(d.emplace(k,next).second) q.push_back(k);
        }
    }
    return d;
}
inline State project(const State& s,const std::vector<int>& keep) {
    State p;
    auto add=[&](const auto& from,auto& to) {
        for(int x:from) {
            auto it=std::lower_bound(keep.begin(),keep.end(),x);
            if(it!=keep.end()&&*it==x) to.push_back(static_cast<int>(it-keep.begin()));
        }
    };
    add(s.a,p.a);add(s.b,p.b);return p;
}
struct PatternDB {
    int k; Distances distances;
    explicit PatternDB(int size):k(size),distances(exact_bfs(size)) {}
    int bound(const State& s) const {
        if(s.n()<k) return static_cast<int>(s.b.size());
        int best=static_cast<int>(s.b.size());
        for(int offset=0;offset<3;++offset) {
            std::vector<int> keep;
            // Select evenly spaced ranks; shift the pattern without duplicates.
            for(int i=0;i<k;++i) keep.push_back((i*s.n()/k+offset*s.n()/3)%s.n());
            std::sort(keep.begin(),keep.end());
            best=std::max(best,distances.at(key(project(s,keep))));
        }
        return best;
    }
};
inline std::pair<int,int> rotation_choice(int i,int j,int m,int k) {
    int ri=i?i-m:0,rj=j?j-k:0;
    std::array<std::pair<int,int>,4> choices{{{i,j},{ri,rj},{i,rj},{ri,j}}};
    auto cost=[](auto x){
        auto [a,b]=x;
        return (a>=0&&b>=0)||(a<=0&&b<=0)?std::max(std::abs(a),std::abs(b)):std::abs(a)+std::abs(b);
    };
    return *std::min_element(choices.begin(),choices.end(),[&](auto x,auto y){return cost(x)<cost(y);});
}
inline int rotation_cost(int i,int j,int m,int k) {
    auto [a,b]=rotation_choice(i,j,m,k);
    return (a>=0&&b>=0)||(a<=0&&b<=0)?std::max(std::abs(a),std::abs(b)):std::abs(a)+std::abs(b);
}
inline std::vector<Op> rotation_path(int i,int j,int m,int k) {
    auto [a,b]=rotation_choice(i,j,m,k);
    std::vector<Op> out;
    while(a>0&&b>0){out.push_back(RR);--a;--b;}
    while(a<0&&b<0){out.push_back(RRR);++a;++b;}
    while(a>0){out.push_back(RA);--a;} while(a<0){out.push_back(RRA);++a;}
    while(b>0){out.push_back(RB);--b;} while(b<0){out.push_back(RRB);++b;}
    return out;
}
inline std::vector<int> targets(const State& s) {
    int n=s.n(); std::vector<int> t(n,-1);
    int minpos=0;
    for(int i=0;i<static_cast<int>(s.a.size());++i) {
        t[s.a[i]]=i;
        if(s.a[i]<s.a[minpos]) minpos=i;
    }
    int p=minpos;
    for(int x=n-1;x>=0;--x){if(t[x]>=0)p=t[x];else t[x]=p;}
    return t;
}
inline int lis(const std::vector<int>& v) {
    std::vector<int> tails;
    for(int x:v){auto it=std::lower_bound(tails.begin(),tails.end(),x);if(it==tails.end())tails.push_back(x);else *it=x;}
    return static_cast<int>(tails.size());
}
inline int breaks(const std::vector<int>& v,int n,bool asc) {
    if(v.size()<2)return 0;
    int b=0;
    for(std::size_t i=0;i<v.size();++i) {
        int x=v[i],y=v[(i+1)%v.size()];
        if(asc?(y!=(x+1)%n):(x!=(y+1)%n)) ++b;
    }
    return b;
}
inline int descents(const std::vector<int>& v,bool asc) {
    if(v.size()<2)return 0;
    int b=0;
    for(std::size_t i=0;i<v.size();++i)
        if(asc?(v[i]>v[(i+1)%v.size()]):(v[i]<v[(i+1)%v.size()])) ++b;
    return std::max(0,b-1);
}
constexpr int features_count=10;
using Features=std::array<double,features_count>;
inline Features features(const State& s) {
    double n=s.n();
    auto it=std::find(s.a.begin(),s.a.end(),0);
    int p=static_cast<int>(it-s.a.begin()),m=static_cast<int>(s.a.size());
    double pos=it==s.a.end()?1.0:std::min(p,m-p)/n;
    auto reversed=s.b; std::reverse(reversed.begin(),reversed.end());
    int ba=breaks(s.a,s.n(),true),bb=breaks(s.b,s.n(),false);
    return {1.0,s.b.size()/n,descents(s.a,true)/n,descents(s.b,false)/n,
        ba/n,bb/n,(m-lis(s.a))/n,(s.b.size()-lis(reversed))/n,pos,1.0/n};
}
inline void finalize(State& s,std::vector<Op>& ops) {
    if(s.a.empty())return;
    int p=static_cast<int>(std::min_element(s.a.begin(),s.a.end())-s.a.begin());
    auto path=rotation_path(p,0,static_cast<int>(s.a.size()),0);
    for(Op o:path){apply(s,o);ops.push_back(o);}
}
inline bool valid(State s,const std::vector<Op>& ops) {
    for(Op o:ops)apply(s,o);
    return s.goal();
}
} // namespace ps
