#include "symmetry.hpp"
#include <cassert>
#include <iostream>
#include <random>

using namespace ps;
static void check(const State& p,const std::vector<Op>& ops){
    auto inv=inverse_permutation(p);
    assert(inverse_permutation(inv)==p);
    auto q=inverse_solution(p,ops);
    assert(q.size()<=ops.size()&&valid(inv,q));
    auto roundtrip=inverse_solution(inv,q);
    assert(valid(p,roundtrip)&&roundtrip.size()==q.size());
    // Reversal should be an involution after removing empty-source pushes.
    assert(inverse_solution(p,roundtrip)==q);
}
int main(){
    int count=0;
    for(int n=1;n<=6;++n){
        auto dist=exact_bfs(n);auto p=goal(n);
        do{
            State s=p;std::vector<Op> ops;
            while(!s.goal()){
                int d=dist.at(key(s));bool found=false;
                for(int o=0;o<11;++o){
                    auto t=s;apply(t,static_cast<Op>(o));
                    if(dist.at(key(t))==d-1){ops.push_back(static_cast<Op>(o));s=std::move(t);found=true;break;}
                }
                assert(found);
            }
            check(p,ops);
            auto inv=inverse_permutation(p);
            assert(dist.at(key(p))==dist.at(key(inv)));
            // Add empty-source pa and pb at opposite boundaries.
            std::vector<Op> noisy{PA};
            for(int i=0;i<=n;++i)noisy.push_back(PB);
            for(int i=0;i<=n;++i)noisy.push_back(PA);
            noisy.insert(noisy.end(),ops.begin(),ops.end());
            check(p,noisy);
            assert(inverse_solution(p,noisy).size()==ops.size()+2*n);
            ++count;
        }while(std::next_permutation(p.a.begin(),p.a.end()));
    }
    std::mt19937 rng(1234);
    for(int n:{100,500}){
        for(int k=0;k<50;++k){
            State s=goal(n);std::vector<Op> reverse;
            for(int j=0;j<8*n;++j){
                auto o=static_cast<Op>(rng()%11);
                if((o==PA&&s.b.empty())||(o==PB&&s.a.empty()))continue;
                apply(s,o);reverse.push_back(inverse(o));
            }
            while(!s.b.empty()){apply(s,PA);reverse.push_back(PB);}
            std::reverse(reverse.begin(),reverse.end());
            check(s,reverse);++count;
        }
    }
    std::cout<<"symmetry tests passed: "<<count<<" permutations\n";
}
