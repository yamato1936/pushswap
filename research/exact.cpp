#include "state.hpp"
#include <iomanip>
#include <iostream>
int main(int argc,char** argv) {
    try {
        if(argc!=2&&argc!=3) throw std::runtime_error("usage: exact N [--csv]");
        int n=std::stoi(argv[1]); auto d=ps::exact_bfs(n);
        if(argc==3) {
            if(std::string(argv[2])!="--csv")throw std::runtime_error("expected --csv");
            for(auto [k,v]:d) std::cout<<k<<','<<v<<'\n';
        } else {
            long long sum=0,count=0;int maximum=0,all_maximum=0;
            for(auto [k,v]:d){
                all_maximum=std::max(all_maximum,v);
                if(static_cast<int>(k&15)==n){++count;sum+=v;maximum=std::max(maximum,v);}
            }
            std::cout<<"n="<<n<<" states="<<d.size()<<" A-only max="<<maximum
                <<" mean="<<std::fixed<<std::setprecision(4)<<static_cast<double>(sum)/count
                <<" all-state max="<<all_maximum<<'\n';
        }
    } catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
