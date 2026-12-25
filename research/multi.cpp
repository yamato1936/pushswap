#include "macro.hpp"
#include "window_dp.hpp"
#include "optimizer.hpp"
#include <iostream>
#include <random>
#include <unordered_set>

using namespace ps;
struct Result {
    std::vector<Op> ops;
    std::size_t updates=0;
    void offer(const State& initial,const Start& st,const std::vector<int>& order) {
        auto c=evaluate(st,order);
        if(c>=ops.size())return;
        std::vector<Op> candidate;
        auto reconstructed=evaluate(st,order,&candidate);
        if(reconstructed!=c||candidate.size()!=c)throw std::runtime_error("reconstruction cost mismatch");
        if(candidate.size()<ops.size()&&valid(initial,candidate)){
            ops=std::move(candidate);++updates;
        }
    }
};
struct Node {
    State s;
    std::vector<int> order;
    std::size_t g;
    double score;
};
struct Candidate {
    std::size_t parent;
    Move move;
    std::size_t g;
};
static bool expired(Deadline deadline){return Clock::now()>=deadline;}
static std::vector<int> beam_order(const Start& start,int width,int branch,int depth,
                                   Deadline deadline,Result& result,const State& initial) {
    std::vector<Node> beam{{start.state,{},start.prefix.size(),0}};
    std::vector<int> best=start.order;
    auto best_cost=evaluate(start,best);
    // Every few layers, complete the strongest partial path by greedy rollout.
    auto try_finish=[&](const Node& n){
        State s=n.s;auto order=n.order;greedy_finish(s,order);
        auto c=evaluate(start,order);
        if(c<best_cost){best_cost=c;best=order;result.offer(initial,start,order);}
    };
    for(int layer=0;!beam.empty()&&!beam.front().s.b.empty()&&!expired(deadline);++layer){
        std::vector<Candidate> pool;
        for(std::size_t p=0;p<beam.size();++p){
            const auto& node=beam[p];auto t=targets(node.s);std::vector<Move> moves;
            for(int j=0;j<static_cast<int>(node.s.b.size());++j)moves.push_back(move_at(node.s,t,j));
            auto cmp=[](const Move& a,const Move& b){return a.cost==b.cost?a.j<b.j:a.cost<b.cost;};
            auto count=std::min<std::size_t>(branch,moves.size());
            std::partial_sort(moves.begin(),moves.begin()+count,moves.end(),cmp);
            for(std::size_t j=0;j<count;++j)
                pool.push_back({p,moves[j],node.g+static_cast<std::size_t>(moves[j].cost)});
        }
        // Immediate-cost preselection controls rollout cost. With depth zero,
        // the same engine acts as a faster ordinary macro beam.
        auto cmp=[](const Candidate& a,const Candidate& b){
            if(a.g!=b.g)return a.g<b.g;
            if(a.parent!=b.parent)return a.parent<b.parent;
            return a.move.j<b.move.j;
        };
        std::sort(pool.begin(),pool.end(),cmp);
        std::vector<Node> next;std::unordered_set<std::string> seen;
        const auto shortlist=static_cast<std::size_t>(width)*(depth?3:1);
        for(const auto& c:pool){
            if(expired(deadline))break;
            const auto& parent=beam[c.parent];
            Node child{parent.s,parent.order,c.g,static_cast<double>(c.g)};
            child.order.push_back(child.s.b[c.move.j]);
            apply_move(child.s,c.move);
            if(!seen.insert(signature(child.s)).second)continue;
            // B size is a common offset at each beam layer; finite-depth
            // greedy completion adds concrete future rotation costs.
            child.score+=rollout_cost(child.s,depth);
            next.push_back(std::move(child));
            if(next.size()>=shortlist)break;
        }
        if(next.empty())break;
        std::stable_sort(next.begin(),next.end(),[](const Node& a,const Node& b){return a.score<b.score;});
        if(next.size()>static_cast<std::size_t>(width))next.resize(width);
        beam=std::move(next);
        if(layer%12==0||beam.front().s.b.size()<2)try_finish(beam.front());
    }
    for(const auto& node:beam){
        if(expired(deadline))break;
        try_finish(node);
    }
    return best;
}
// Remove a random subset, then reconstruct its order together with the
// retained backbone, choosing among the removed ranks and next backbone rank.
static std::vector<int> destroy_repair(const Start& st,const std::vector<int>& order,std::mt19937& rng) {
    if(order.size()<3)return order;
    const int n=static_cast<int>(order.size()),amount=std::max(2,std::min(n/3,3+static_cast<int>(rng()%std::max(1,n/5))));
    std::vector<int> index(n);std::iota(index.begin(),index.end(),0);
    std::shuffle(index.begin(),index.end(),rng);
    std::vector<bool> removed(n,false);
    for(int i=0;i<amount;++i)removed[index[i]]=true;
    std::vector<int> fixed,free;
    for(int i=0;i<n;++i)(removed[i]?free:fixed).push_back(order[i]);
    State s=st.state;std::vector<int> rebuilt;std::size_t f=0;
    while(!s.b.empty()){
        auto t=targets(s);Move best{0,0,0,std::numeric_limits<int>::max()};
        int pick=-1;
        auto try_rank=[&](int x,int slot){
            int j=static_cast<int>(std::find(s.b.begin(),s.b.end(),x)-s.b.begin());
            auto m=move_at(s,t,j);
            if(m.cost<best.cost||(m.cost==best.cost&&rng()%2)){best=m;pick=slot;}
        };
        if(f<fixed.size())try_rank(fixed[f],-1);
        for(std::size_t i=0;i<free.size();++i)try_rank(free[i],static_cast<int>(i));
        rebuilt.push_back(s.b[best.j]);apply_move(s,best);
        if(pick<0)++f;else free.erase(free.begin()+pick);
    }
    return rebuilt;
}
static void mutate(std::vector<int>& order,std::mt19937& rng) {
    if(order.size()<2)return;
    std::uniform_int_distribution<int> index(0,static_cast<int>(order.size())-1);
    int i=index(rng),j=index(rng);
    // Local moves retain most of a good insertion sequence. Occasionally
    // attempt a long relocation to escape a local optimum.
    if(rng()%4!=0){
        int delta=1+static_cast<int>(rng()%std::min<std::size_t>(20,order.size()-1));
        j=std::clamp(i+(rng()%2?delta:-delta),0,static_cast<int>(order.size())-1);
    }
    if(i==j)return;
    if(rng()%3==0)std::swap(order[i],order[j]);
    else {
        int x=order[i];order.erase(order.begin()+i);order.insert(order.begin()+j,x);
    }
}
struct SearchStart {
    Start start;
    std::size_t cost;
    std::size_t stalls=0;
    std::vector<int> current;
    std::size_t current_cost;
};
static void improve_orders(std::vector<SearchStart>& starts,Deadline deadline,
                           Result& result,const State& initial,unsigned seed) {
    std::mt19937 rng(seed);
    std::size_t iteration=0;
    while(!starts.empty()&&!expired(deadline)){
        // Round-robin with extra budget for the currently strongest prefix.
        std::size_t i=iteration%starts.size();
        if(iteration%3==0)i=static_cast<std::size_t>(std::min_element(starts.begin(),starts.end(),
            [](const SearchStart& a,const SearchStart& b){return a.cost<b.cost;})-starts.begin());
        ++iteration;
        auto& entry=starts[i];auto candidate=entry.current;
        if(entry.stalls>=50){
            candidate=destroy_repair(entry.start,entry.start.order,rng);
            entry.current_cost=evaluate(entry.start,candidate);
            entry.current=candidate;entry.stalls=0;
        }else if(iteration%3==0 && candidate.size()>=3){
            int length=std::min<int>(8+static_cast<int>(rng()%4),candidate.size());
            int from=static_cast<int>(rng()%(candidate.size()-length+1));
            candidate=reorder_window(entry.start,candidate,from,length);
        }else if(iteration%11==0){
            candidate=destroy_repair(entry.start,candidate,rng);
        }else mutate(candidate,rng);
        auto cost=evaluate(entry.start,candidate);
        if(cost<entry.cost){
            entry.start.order=candidate;entry.cost=cost;
            result.offer(initial,entry.start,candidate);
        }
        if(cost<=entry.current_cost){
            entry.current=std::move(candidate);
            if(cost<entry.current_cost)entry.stalls=0;else ++entry.stalls;
            entry.current_cost=cost;
        }else ++entry.stalls;
    }
    std::cerr<<"order_trials="<<iteration<<" ";
}
int main(int argc,char** argv){
    try{
        if(argc<7)throw std::runtime_error("usage: multi MILLISECONDS WIDTH BRANCH STARTS ROLLOUT_DEPTH INT... < baseline.ops");
        int ms=std::stoi(argv[1]),width=std::stoi(argv[2]),branch=std::stoi(argv[3]),limit=std::stoi(argv[4]),depth=std::stoi(argv[5]);
        if(ms<1||ms>600000||width<1||width>4096||branch<1||branch>512||limit<1||limit>128||depth<0||depth>32)
            throw std::runtime_error("invalid settings");
        std::vector<int> values;
        for(int i=6;i<argc;++i){
            std::size_t len=0;int x=std::stoi(argv[i],&len);
            if(len!=std::string(argv[i]).size())throw std::runtime_error("bad integer");
            values.push_back(x);
        }
        auto initial=ranks(values);Result result;std::string line;
        while(std::getline(std::cin,line))result.ops.push_back(parse_op(line));
        if(!valid(initial,result.ops))throw std::runtime_error("invalid incumbent");
        const auto start_time=Clock::now();
        const auto deadline=start_time+std::chrono::milliseconds(ms);
        const auto partition_deadline=start_time+std::chrono::milliseconds(ms*20/100);
        const auto sweep_deadline=start_time+std::chrono::milliseconds(ms*47/100);
        const auto beam_deadline=start_time+std::chrono::milliseconds(ms*70/100);
        std::vector<SearchStart> starts;
        std::unordered_map<std::string,std::size_t> seen;
        auto accept=[&](std::vector<Op> ops){
            if(!valid(initial,ops))return;
            auto start=extract_start(initial,ops);
            if(ops.size()<result.ops.size())result.ops=std::move(ops);
            if(!start)return;
            auto cost=evaluate(*start,start->order);
            result.offer(initial,*start,start->order);
            auto k=signature(start->state);auto it=seen.find(k);
            if(it!=seen.end()){
                if(cost>=starts[it->second].cost)return;
                auto order=start->order;
                starts[it->second]={std::move(*start),cost,0,std::move(order),cost};
            }else{
                seen.emplace(std::move(k),starts.size());
                auto order=start->order;
                starts.push_back({std::move(*start),cost,0,std::move(order),cost});
            }
        };
        accept(result.ops);
        enumerate_c_solutions(initial,partition_deadline,accept);
        std::stable_sort(starts.begin(),starts.end(),[](const SearchStart& a,const SearchStart& b){return a.cost<b.cost;});
        auto total=starts.size();if(starts.size()>static_cast<std::size_t>(limit))starts.resize(limit);
        // Give the most promising partitions a deterministic exact-window pass.
        for(std::size_t i=0;i<starts.size()&&!expired(sweep_deadline);++i){
            auto& e=starts[i];auto now=Clock::now();
            // Front-load the best initial partitions: do not split the budget
            // into tiny slices when n is large.
            auto slice=now+(sweep_deadline-now)/static_cast<int>(std::min<std::size_t>(2,starts.size()-i));
            auto order=sweep_windows(e.start,e.start.order,initial.n()>200?10:12,slice);
            auto cost=evaluate(e.start,order);
            if(cost<e.cost){e.start.order=order;e.cost=cost;e.current=order;e.current_cost=cost;}
            result.offer(initial,e.start,e.start.order);
        }
        std::stable_sort(starts.begin(),starts.end(),[](const SearchStart& a,const SearchStart& b){return a.cost<b.cost;});
        for(std::size_t i=0;i<starts.size()&&!expired(beam_deadline);++i){
            const auto now=Clock::now();
            auto slice=now+(beam_deadline-now)/static_cast<int>(starts.size()-i);
            auto& e=starts[i];auto order=beam_order(e.start,width,branch,depth,slice,result,initial);
            auto cost=evaluate(e.start,order);
            if(cost<e.cost){e.start.order=order;e.cost=cost;e.current=order;e.current_cost=cost;}
            result.offer(initial,e.start,e.start.order);
        }
        improve_orders(starts,deadline,result,initial,42);
        // Verified incumbent makes the search anytime: timeout cannot produce an invalid answer.
        // Local optimization is bounded to two passes, outside the approximate search budget.
        auto ops=optimize_local(initial,std::move(result.ops));
        if(!valid(initial,ops))throw std::runtime_error("optimizer violated invariant");
        std::cerr<<"starts="<<starts.size()<<"/"<<total<<" improvements="<<result.updates
                 <<" moves="<<ops.size()<<" elapsed_ms="
                 <<std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now()-start_time).count()<<"\n";
        for(Op o:ops)std::cout<<names[o]<<'\n';
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
