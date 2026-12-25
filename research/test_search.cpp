#include "window_dp.hpp"
#include "rank.hpp"
#include <iostream>
#include <random>

using namespace ps;
static std::pair<int,State> run_order(State s,const std::vector<int>& order) {
    int cost=0;
    for(int x:order){
        auto t=targets(s);auto j=std::find(s.b.begin(),s.b.end(),x)-s.b.begin();
        auto m=move_at(s,t,static_cast<int>(j));std::vector<Op> ops;
        State direct=s;
        apply_move(direct,m,&ops);
        if(static_cast<int>(ops.size())!=m.cost)throw std::runtime_error("macro cost mismatch");
        for(Op op:ops)apply(s,op);
        if(!(s==direct))throw std::runtime_error("macro mismatch");
        cost+=m.cost;
    }
    return {cost,s};
}
int main(){
    std::mt19937 rng(127);
    for(int trial=0;trial<100;++trial){
        int n=6+static_cast<int>(rng()%8);
        auto v=goal(n).a;std::shuffle(v.begin(),v.end(),rng);
        int split=1+static_cast<int>(rng()%(n-2));
        State s{{v.begin(),v.begin()+split},{v.begin()+split,v.end()}};
        std::sort(s.a.begin(),s.a.end());
        std::rotate(s.a.begin(),s.a.begin()+rng()%s.a.size(),s.a.end());
        RankContext context(s);auto target=targets(s);
        for(int j=0;j<static_cast<int>(s.b.size());++j){
            auto first=move_at(s,target,j);State child=s;apply_move(child,first);
            for(double f:context.get(first))if(!std::isfinite(f))throw std::runtime_error("nonfinite rank feature");
            for(int q=0;q<static_cast<int>(s.b.size());++q)if(j!=q){
                int p=static_cast<int>(std::find(child.b.begin(),child.b.end(),s.b[q])-child.b.begin());
                auto t=targets(child);int c=move_at(child,t,p).cost;
                if(c!=context.next_cost(j,q))throw std::runtime_error("rank next-cost feature mismatch");
            }
        }
        auto order=s.b;std::shuffle(order.begin(),order.end(),rng);
        Start full{s,{},order,0};
        std::vector<Op> reconstructed;
        auto slow=evaluate(full,order,&reconstructed),fast=evaluate(full,order);
        if(slow!=fast||!valid(s,reconstructed))throw std::runtime_error("Fenwick cost mismatch");
        for(std::size_t i=0;i<=order.size();++i){
            std::vector<int> prefix(order.begin(),order.begin()+i);
            auto [cost,end]=run_order(s,prefix);
            if(!(after_prefix(full,order,i)==end))
                throw std::runtime_error("prefix reconstruction mismatch");
            if(partial_order_cost(full,prefix)!=static_cast<std::size_t>(cost+(end.b.empty()?finish_cost(end):0)))
                throw std::runtime_error("partial order cost mismatch");
        }
        order.resize(std::min<std::size_t>(7,order.size()));
        auto ans=optimize_window(s,order);auto [cost,end]=run_order(s,ans);
        auto [original_cost,original_end]=run_order(s,order);
        if(ans.back()!=order.back()||!(end==original_end)||cost>original_cost)
            throw std::runtime_error("fixed-last window invariant violated");
        auto perm=order;std::sort(perm.begin(),perm.end()-1);
        int best=std::numeric_limits<int>::max();
        do {
            auto [c,t]=run_order(s,perm);
            if(!(t==original_end))throw std::runtime_error("window end-state mismatch");
            best=std::min(best,c);
        } while(std::next_permutation(perm.begin(),perm.end()-1));
        if(cost!=best)throw std::runtime_error("window DP missed exact optimum");
    }
    for(int n:{100,500}){
        for(int trial=0;trial<20;++trial){
            auto v=goal(n).a;std::shuffle(v.begin(),v.end(),rng);
            int split=1+static_cast<int>(rng()%(n-1));
            State s{{v.begin(),v.begin()+split},{v.begin()+split,v.end()}};
            std::sort(s.a.begin(),s.a.end());
            std::rotate(s.a.begin(),s.a.begin()+rng()%s.a.size(),s.a.end());
            auto order=s.b;std::shuffle(order.begin(),order.end(),rng);
            Start st{s,{},order,0};std::vector<Op> ops;
            auto fast=evaluate(st,order),slow=evaluate(st,order,&ops);
            if(fast!=slow||!valid(s,ops))throw std::runtime_error("large Fenwick cost mismatch");
            int cut=static_cast<int>(rng()%(order.size()+1));
            std::vector<int> prefix(order.begin(),order.begin()+cut);
            if(!(after_prefix(st,order,cut)==run_order(s,prefix).second))
                throw std::runtime_error("large prefix reconstruction mismatch");
        }
    }
    std::cout<<"100 exact-window and rank-feature differential tests + 40 large order cost tests passed\n";
}
