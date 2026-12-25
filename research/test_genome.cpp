#include "genome.hpp"
#include <cassert>
#include <iostream>

using namespace ps;
int main(){
    std::mt19937 rng(314159);
    int count=0;
    for(int n:{3,5,10,30,100,500}){
        for(int t=0;t<120;++t){
            auto initial=goal(n);std::shuffle(initial.a.begin(),initial.a.end(),rng);
            int anchor=rng()%n;
            std::vector<bool> keep(n,false);
            // At least one kept rank; randomly extend a circular ordered set.
            keep[anchor]=true;
            for(int i=0;i<n;++i){
                int x=rng()%n;
                keep[x]=true;
                std::vector<int> subset;for(int a:initial.a)if(keep[a])subset.push_back(a);
                if(subset.size()==initial.a.size()||descents(subset,true)>0)keep[x]=false;
                keep[anchor]=true;
            }
            Genome g;
            for(int x:initial.a)if(!keep[x])g.push.push_back(x);
            g.cycle=g.query=g.push;
            for(auto* v:{&g.push,&g.cycle,&g.query})std::shuffle(v->begin(),v->end(),rng);
            canonical_cycle(g.cycle);
            assert(genome_valid(initial,g));
            assert(genome_phase_state(initial,g)==genome_start(initial,g).state);
            auto c=genome_cost(initial,g);auto ops=decode_genome(initial,g);
            assert(c==ops.size()&&valid(initial,ops));
            auto recovered=extract_genome(initial,ops);
            assert(recovered&&genome_cost(initial,*recovered)==c);
            int r=static_cast<int>(g.push.size());
            if(r>=3){
                auto p=g;polish_push(initial,p,1+rng()%(r-2),8);
                assert(genome_cost(initial,p)<=c);
                decode_genome(initial,p);
                auto q=g;polish_query(initial,q,rng()%(r-1),8);
                assert(genome_cost(initial,q)<=c);
                decode_genome(initial,q);
            }
            auto other=g;change_keep(initial,other,rng);
            assert(genome_valid(initial,other));
            auto child=crossover(initial,g,other,rng);
            decode_genome(initial,child);
            greedy_push(initial,child,rng,8);greedy_query(initial,child);
            decode_genome(initial,child);
            ++count;
        }
    }
    std::cout<<"genome tests passed: "<<count<<" random states\n";
}
