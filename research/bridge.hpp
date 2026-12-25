#pragma once
#include "optimizer.hpp"
#include <chrono>
#include <limits>
#include <random>

namespace ps {
using BridgeClock=std::chrono::steady_clock;
struct BridgeHash {
    std::uint64_t lo=0,hi=0;
    bool operator==(const BridgeHash& h) const{return lo==h.lo&&hi==h.hi;}
};
struct BridgeHasher {
    std::size_t operator()(const BridgeHash& h) const {
        return static_cast<std::size_t>(h.lo^(h.hi+(h.lo<<6)+(h.lo>>2)));
    }
};
inline std::uint64_t bridge_mix(std::uint64_t x){
    x=(x^(x>>30))*0xbf58476d1ce4e5b9ULL;
    x=(x^(x>>27))*0x94d049bb133111ebULL;
    return x^(x>>31);
}
// Two independent edge fingerprints; every successor edge, including
// the two stack sentinels, participates in the state identity.
class BridgeKeys {
    int size;
    std::vector<BridgeHash> table;
public:
    explicit BridgeKeys(int n):size(n+2){
        if(size<=1024){
            table.resize(static_cast<std::size_t>(size)*size);
            for(int a=0;a<size;++a)for(int b=0;b<size;++b)
                table[static_cast<std::size_t>(a)*size+b]=generate(a,b);
        }
    }
    static BridgeHash generate(int a,int b){
        auto x=(static_cast<std::uint64_t>(a)<<32)|static_cast<unsigned>(b);
        return {bridge_mix(x+0x9e3779b97f4a7c15ULL),bridge_mix(x+0x243f6a8885a308d3ULL)};
    }
    BridgeHash get(int a,int b) const{
        return table.empty()?generate(a,b):table[static_cast<std::size_t>(a)*size+b];
    }
};
class BridgeRing {
    const BridgeKeys& keys;
    int n;
    std::vector<int> next,prev,target_next;
    std::vector<unsigned char> owner,target_owner;
    BridgeHash hash;
    int wrong_edges=0,wrong_owner=0;
    void xor_edge(int a,int b){
        auto k=keys.get(a,b);hash.lo^=k.lo;hash.hi^=k.hi;
    }
    void link(int a,int b){
        wrong_edges-=next[a]!=target_next[a];
        xor_edge(a,next[a]);next[a]=b;prev[b]=a;xor_edge(a,b);
        wrong_edges+=next[a]!=target_next[a];
    }
    void detach(int x){link(prev[x],next[x]);}
    void insert(int a,int x){int b=next[a];link(a,x);link(x,b);}
    void build(const State& s,std::vector<int>& nx,std::vector<unsigned char>& own){
        auto stack=[&](const std::vector<int>& v,int sentinel,unsigned char side){
            int last=sentinel;
            for(int x:v){nx[last]=x;last=x;own[x]=side;}
            nx[last]=sentinel;
        };
        stack(s.a,n,0);stack(s.b,n+1,1);
    }
    bool swap_top(int a){
        int x=next[a];if(x==a||next[x]==a)return false;
        int y=next[x];detach(y);insert(a,y);return true;
    }
    bool rotate(int a,bool reverse){
        int x=next[a];if(x==a||next[x]==a)return false;
        if(reverse){x=prev[a];detach(x);insert(a,x);}
        else{detach(x);insert(prev[a],x);}
        return true;
    }
    bool push(int a,int b){
        int x=next[a];if(x==a)return false;
        wrong_owner-=owner[x]!=target_owner[x];
        owner[x]=static_cast<unsigned char>(b==n+1);
        wrong_owner+=owner[x]!=target_owner[x];
        detach(x);insert(b,x);return true;
    }
public:
    BridgeRing(const State& from,const State& target,const BridgeKeys& k):
      keys(k),n(from.n()),next(n+2),prev(n+2),target_next(n+2),owner(n),target_owner(n){
        if(target.n()!=n)throw std::runtime_error("bridge size mismatch");
        build(from,next,owner);build(target,target_next,target_owner);
        for(int i=0;i<n+2;++i){prev[next[i]]=i;xor_edge(i,next[i]);wrong_edges+=next[i]!=target_next[i];}
        for(int i=0;i<n;++i)wrong_owner+=owner[i]!=target_owner[i];
    }
    BridgeHash id() const{return hash;}
    // Every wrong-stack element must be pushed. Any push can fix at
    // most 3 successor edges, any other instruction at most 6.
    int bound() const{return std::max(wrong_owner,(wrong_edges+3*wrong_owner+5)/6);}
    bool step(Op o){
        bool a=false,b=false;
        switch(o){
            case SA:return swap_top(n);
            case SB:return swap_top(n+1);
            case SS:a=swap_top(n);b=swap_top(n+1);return a||b;
            case PA:return push(n+1,n);
            case PB:return push(n,n+1);
            case RA:return rotate(n,false);
            case RB:return rotate(n+1,false);
            case RR:a=rotate(n,false);b=rotate(n+1,false);return a||b;
            case RRA:return rotate(n,true);
            case RRB:return rotate(n+1,true);
            case RRR:a=rotate(n,true);b=rotate(n+1,true);return a||b;
        }
        return false;
    }
    State state() const{
        State s;
        for(int x=next[n];x!=n;x=next[x])s.a.push_back(x);
        for(int x=next[n+1];x!=n+1;x=next[x])s.b.push_back(x);
        return s;
    }
};
struct BridgeWord {
    std::uint64_t bits=0;
    int length=0;
    Op at(int i) const{return static_cast<Op>((bits>>(4*i))&15);}
    BridgeWord append(Op o) const{return {bits|(static_cast<std::uint64_t>(o)<<(4*length)),length+1};}
    std::vector<Op> unpack() const{
        std::vector<Op> v;v.reserve(length);for(int i=0;i<length;++i)v.push_back(at(i));return v;
    }
};
struct BridgeResult {
    std::optional<std::vector<Op>> path;
    std::size_t nodes=0;
    bool complete=false;
};
struct BridgeFront {
    BridgeRing ring;
    std::unordered_map<BridgeHash,BridgeWord,BridgeHasher> seen;
    std::vector<BridgeWord> layer{{}};
    int depth=0;
    BridgeFront(const State& a,const State& b,const BridgeKeys& keys):ring(a,b,keys){
        seen.emplace(ring.id(),BridgeWord{});
    }
};
// Breadth-first from both endpoints. Expand the smaller frontier;
// keep all edges except true no-ops and admissibly pruned states.
inline BridgeResult bridge_path(const State& from,const State& to,const BridgeKeys& keys,int limit,
        std::size_t cap,BridgeClock::time_point deadline,const std::array<Op,11>& order){
    if(limit<0||limit>14||cap<2)throw std::runtime_error("invalid bridge settings");
    if(from==to)return {std::vector<Op>{},2,true};
    BridgeFront f(from,to,keys),b(to,from,keys);BridgeResult result;
    auto count=[&](){return f.seen.size()+b.seen.size();};
    if(f.ring.bound()>limit)return {std::nullopt,count(),true};
    while(f.depth+b.depth<limit&&!f.layer.empty()&&!b.layer.empty()){
        if(BridgeClock::now()>=deadline||count()>=cap)break;
        bool forward=f.layer.size()<=b.layer.size();
        auto& here=forward?f:b;auto& there=forward?b:f;
        std::vector<BridgeWord> next_layer;
        bool exhausted=false;
        for(const auto& node:here.layer){
            if(count()>=cap||BridgeClock::now()>=deadline){exhausted=true;break;}
            for(int i=0;i<node.length;++i)here.ring.step(node.at(i));
            for(Op o:order){
                if(!here.ring.step(o))continue;
                if(node.length+1+here.ring.bound()<=limit){
                    auto h=here.ring.id();auto child=node.append(o);
                    if(here.seen.emplace(h,child).second){
                        next_layer.push_back(child);
                        auto it=there.seen.find(h);
                        if(it!=there.seen.end()){
                            auto left=forward?child:it->second;
                            auto right=forward?it->second:child;
                            auto path=left.unpack();
                            for(int i=right.length-1;i>=0;--i)path.push_back(inverse(right.at(i)));
                            State check=from;for(Op x:path)apply(check,x);
                            // A fingerprint collision may suppress a search
                            // node, but cannot produce an accepted bad bridge.
                            if(check==to&&static_cast<int>(path.size())<=limit&&
                               (!result.path||path.size()<result.path->size()))result.path=std::move(path);
                        }
                    }
                }
                here.ring.step(inverse(o));
                if(count()>=cap){exhausted=true;break;}
            }
            for(int i=node.length-1;i>=0;--i)here.ring.step(inverse(node.at(i)));
            if(exhausted)break;
        }
        here.layer=std::move(next_layer);++here.depth;
        if(result.path){result.nodes=count();result.complete=!exhausted;return result;}
        if(exhausted){result.nodes=count();return result;}
    }
    result.nodes=count();result.complete=f.depth+b.depth>=limit||f.layer.empty()||b.layer.empty();
    return result;
}
inline std::array<Op,11> bridge_order(){
    return {SA,SB,SS,PA,PB,RA,RB,RR,RRA,RRB,RRR};
}
} // namespace ps
