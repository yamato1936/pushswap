#include "rank.hpp"
#include <iostream>
#include <iomanip>

using namespace ps;
int main(int argc,char** argv){
    try{
        if(argc<4)throw std::runtime_error("usage: rank_data STRIDE CANDIDATES INT... < teacher.ops");
        int stride=std::stoi(argv[1]),limit=std::stoi(argv[2]);
        if(stride<1||limit<2||limit>512)throw std::runtime_error("invalid sampling settings");
        std::vector<int> values;
        for(int i=3;i<argc;++i){
            std::size_t used=0;int x=std::stoi(argv[i],&used);
            if(used!=std::string(argv[i]).size())throw std::runtime_error("bad integer");
            values.push_back(x);
        }
        auto initial=ranks(values);std::vector<Op> ops;std::string line;
        while(std::getline(std::cin,line))ops.push_back(parse_op(line));
        if(!valid(initial,ops))throw std::runtime_error("invalid teacher");
        auto start=extract_start(initial,ops);
        if(!start)return 0;
        State state=start->state;auto& order=start->order;
        std::cout<<std::setprecision(10);
        for(std::size_t layer=0;layer<order.size();++layer){
            auto t=targets(state);
            int chosen=static_cast<int>(std::find(state.b.begin(),state.b.end(),order[layer])-state.b.begin());
            if(layer%stride==0 && state.b.size()>=2){
                auto candidates=ranked_moves(state,limit,nullptr);
                if(std::none_of(candidates.begin(),candidates.end(),[&](const Move& m){return m.j==chosen;}))
                    candidates.push_back(move_at(state,t,chosen));
                RankContext context(state);
                for(const auto& move:candidates){
                    int rank=state.b[move.j];
                    // Force candidate first and preserve the optimized teacher
                    // suffix's relative order. Also obtain an independent
                    // greedy completion. Both labels are achieved upper bounds.
                    std::vector<int> forced{rank};
                    for(std::size_t i=layer;i<order.size();++i)if(order[i]!=rank)forced.push_back(order[i]);
                    Start local{state,{},forced,0};
                    auto label=evaluate_fast(local,forced);
                    State child=state;apply_move(child,move);
                    auto greedy=static_cast<std::size_t>(move.cost+rollout_cost(child,static_cast<int>(child.b.size())));
                    label=std::min(label,greedy);
                    auto lookahead=move.cost+rollout_cost(child,2);
                    std::cout<<layer<<','<<rank<<','<<label<<','<<move.cost<<','<<lookahead<<','<<(move.j==chosen);
                    for(double x:context.get(move))std::cout<<','<<x;
                    std::cout<<'\n';
                }
            }
            apply_move(state,move_at(state,t,chosen));
        }
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
