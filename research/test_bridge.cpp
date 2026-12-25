#include "collision.hpp"
#include <cassert>
#include <iostream>
#include <queue>

using namespace ps;
static State random_state(int n,std::mt19937& rng){
    auto s=goal(n);std::shuffle(s.a.begin(),s.a.end(),rng);
    int count=rng()%(n+1);
    for(int i=0;i<count;++i)apply(s,PB);
    return s;
}
static int distance(const State& a,const State& b){
    auto target=key(b),start=key(a);
    std::unordered_map<std::uint64_t,int> seen{{start,0}};
    std::vector<std::uint64_t> q{start};
    for(std::size_t i=0;i<q.size();++i){
        auto k=q[i];if(k==target)return seen.at(k);
        auto s=unpack(k,a.n());int d=seen.at(k)+1;
        for(Op o:bridge_order()){auto t=s;apply(t,o);auto h=key(t);if(seen.emplace(h,d).second)q.push_back(h);}
    }
    throw std::runtime_error("unreachable");
}
int main(){
    std::mt19937 rng(918273);int transitions=0,exact=0,large=0;
    for(int n:{1,2,3,5,10,100,500}){
        BridgeKeys keys(n);
        for(int trial=0;trial<20;++trial){
            auto s=random_state(n,rng),target=random_state(n,rng);BridgeRing ring(s,target,keys);
            for(int i=0;i<120;++i){
                Op op=static_cast<Op>(rng()%11);auto before=s;auto hash=ring.id();
                bool changed=ring.step(op);apply(s,op);
                assert(ring.state()==s&&changed==!(s==before));
                BridgeRing rebuilt(s,target,keys);assert(rebuilt.id()==ring.id()&&rebuilt.bound()==ring.bound());
                if(changed){
                    assert(ring.step(inverse(op))&&ring.state()==before&&ring.id()==hash);
                    assert(ring.step(op)&&ring.state()==s);
                }
                ++transitions;
            }
        }
    }
    for(int n=2;n<=6;++n){
        BridgeKeys keys(n);
        for(int trial=0;trial<50;++trial){
            auto a=random_state(n,rng),b=random_state(n,rng);int d=distance(a,b);
            if(d>14)continue;
            BridgeRing ring(a,b,keys);assert(ring.bound()<=d);
            auto order=bridge_order();std::shuffle(order.begin(),order.end(),rng);
            auto deadline=BridgeClock::now()+std::chrono::seconds(10);
            auto good=bridge_path(a,b,keys,d+static_cast<int>(d<14),200000,deadline,order);
            assert(good.path&&good.complete&&static_cast<int>(good.path->size())==d);
            if(d>0){
                auto bad=bridge_path(a,b,keys,d-1,200000,deadline,order);
                assert(!bad.path&&bad.complete);
            }
            ++exact;
        }
    }
    for(int n:{100,500}){
        BridgeKeys keys(n);
        for(int trial=0;trial<40;++trial){
            auto a=random_state(n,rng),b=a;int length=4+rng()%6;
            for(int i=0;i<length;++i)apply(b,static_cast<Op>(rng()%11));
            BridgeRing ring(a,b,keys);assert(ring.bound()<=length);
            auto res=bridge_path(a,b,keys,length,200000,BridgeClock::now()+std::chrono::seconds(5),bridge_order());
            assert(res.path&&res.path->size()<=static_cast<std::size_t>(length));
            auto s=a;for(Op o:*res.path)apply(s,o);assert(s==b);++large;
        }
    }
    int collisions=0;
    for(int trial=0;trial<40;++trial){
        int n=4;BridgeKeys keys(n);std::vector<State> states{random_state(n,rng)};
        for(int i=0;i<12;++i){auto s=states.back();apply(s,static_cast<Op>(rng()%11));states.push_back(s);}
        int expected=0;
        for(int j=1;j<static_cast<int>(states.size());++j)for(int i=0;i<j;++i){
            int d=distance(states[i],states[j]);if(d<=4)expected=std::max(expected,j-i-d);
        }
        auto res=collision_search(states,0,static_cast<int>(states.size())-1,2,keys,100000,
            BridgeClock::now()+std::chrono::seconds(5),bridge_order());
        assert((res.best?res.best->saving():0)==expected);
        ++collisions;
    }
    std::cout<<"bridge tests passed: "<<transitions<<" ring transitions, "<<exact<<" exact pairs, "<<large<<" large bridges, "<<collisions<<" collision oracles\n";
}
