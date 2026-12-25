#include "wave.hpp"
#include <cassert>
#include <iostream>

using namespace ps;
static Genome random_genome(const State& initial,std::mt19937& rng){
    int n=initial.n();std::vector<bool> keep(n,false);keep[rng()%n]=true;
    for(int i=0;i<n;++i){
        int x=rng()%n;if(keep[x])continue;
        keep[x]=true;std::vector<int> s;
        for(int y:initial.a)if(keep[y])s.push_back(y);
        if(s.size()==initial.a.size()||descents(s,true)>0)keep[x]=false;
    }
    Genome g;for(int x:initial.a)if(!keep[x])g.push.push_back(x);
    g.cycle=g.query=g.push;
    for(auto* v:{&g.push,&g.cycle,&g.query})std::shuffle(v->begin(),v->end(),rng);
    return g;
}
static std::size_t brute(const State& initial,Wave w){
    int n=initial.n();std::vector<int> p,q;wave_orders(w,n,p,q);
    std::vector<bool> pushed(n,false);w.events.clear();
    std::size_t best=std::numeric_limits<std::size_t>::max();
    std::function<void(int,int)> dfs=[&](int i,int j){
        if(i==static_cast<int>(p.size())&&j==static_cast<int>(q.size())){
            best=std::min(best,wave_cost(initial,w));return;
        }
        if(i<static_cast<int>(p.size())){
            pushed[p[i]]=true;w.events.push_back(p[i]);dfs(i+1,j);w.events.pop_back();pushed[p[i]]=false;
        }
        if(j<static_cast<int>(q.size())&&pushed[q[j]]){
            w.events.push_back(n+q[j]);dfs(i,j+1);w.events.pop_back();
        }
    };
    dfs(0,0);return best;
}
int main(){
    std::mt19937 rng(987321);int exact=0,large=0,multi=0,windows=0;
    for(int n:{3,5,7,10,30,100,500}){
        int tests=n<=7?80:n<=100?40:15;
        for(int i=0;i<tests;++i){
            auto initial=goal(n);std::shuffle(initial.a.begin(),initial.a.end(),rng);
            auto g=random_genome(initial,rng);auto w=make_wave(initial,g,rng);
            assert(wave_valid(initial,w));
            auto c=wave_cost(initial,w);
            assert(c==genome_cost(initial,g));decode_wave(initial,w);
            auto result=w;auto opt=schedule_dp(initial,result);assert(opt<=c);
            if(n<=7){assert(opt==brute(initial,w));++exact;}else ++large;
            if(result.events.size()>=3){
                auto local=result;
                int from=rng()%(result.events.size()-1);
                int len=std::min(7,static_cast<int>(result.events.size())-from);
                polish_wave_window(initial,local,from,len);
                assert(wave_valid(initial,local)&&wave_cost(initial,local)<=opt);
                if(n<=7){
                    auto candidate=result;
                    auto b=candidate.events.begin()+from,e=b+len-1;
                    std::sort(b,e);
                    std::size_t expected=opt;
                    do{if(wave_valid(initial,candidate))expected=std::min(expected,wave_cost(initial,candidate));}
                    while(std::next_permutation(b,e));
                    assert(wave_cost(initial,local)==expected);++windows;
                }
                decode_wave(initial,local);
            }
            auto ops=decode_wave(initial,result);
            assert(ops.size()==opt&&valid(initial,ops));
            auto recovered=extract_wave(initial,ops);
            assert(recovered&&wave_cost(initial,*recovered)<=opt);
            if(wave_runs(result,n)>2)++multi;
            for(int k=0;k<10;++k){
                auto child=result;
                wave_merge_mutation(child,n,rng);wave_event_mutation(child,n,rng);
                if(wave_valid(initial,child))decode_wave(initial,child);
            }
        }
    }
    assert(multi>0);
    std::cout<<"wave tests passed: "<<exact<<" exhaustive schedule oracles, "<<large<<" larger states, "<<multi<<" multi-phase optima, "<<windows<<" exhaustive window oracles\n";
}
