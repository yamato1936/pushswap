#include "macro.hpp"
#include "window_dp.hpp"
#include "rank.hpp"
#include "optimizer.hpp"
#include <iostream>
#include <memory>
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
                                   Deadline deadline,Result& result,const State& initial,const RankModel* ranker) {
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
            const auto& node=beam[p];auto moves=ranked_moves(node.s,branch,ranker);
            for(std::size_t j=0;j<moves.size();++j)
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
static std::vector<int> destroy_repair(const Start& st,const std::vector<int>& order,std::mt19937& rng,const RankModel* ranker=nullptr) {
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
        std::vector<std::pair<Move,int>> candidates;
        auto try_rank=[&](int x,int slot){
            int j=static_cast<int>(std::find(s.b.begin(),s.b.end(),x)-s.b.begin());
            auto m=move_at(s,t,j);
            if(ranker)candidates.emplace_back(m,slot);
            if(m.cost<best.cost||(m.cost==best.cost&&rng()%2)){best=m;pick=slot;}
        };
        if(f<fixed.size())try_rank(fixed[f],-1);
        for(std::size_t i=0;i<free.size();++i)try_rank(free[i],static_cast<int>(i));
        if(ranker&&candidates.size()>1){
            RankContext context(s);double score=std::numeric_limits<double>::infinity();
            int ceiling=best.cost+2;
            for(const auto& [move,slot]:candidates)if(move.cost<=ceiling){
                double pred=ranker->score(context.get(move));
                if(pred<score){score=pred;best=move;pick=slot;}
            }
        }
        rebuilt.push_back(s.b[best.j]);apply_move(s,best);
        if(pick<0)++f;else free.erase(free.begin()+pick);
    }
    return rebuilt;
}
// Regret-2 insertion repairs a small destroyed neighborhood by explicitly
// evaluating alternative insertion positions in the retained query backbone.
// Costs of partial orders are actual prefix macro costs, not lower bounds
// on the original full solution; accept only after evaluating a full order.
static std::vector<int> regret_repair(const Start& st,const std::vector<int>& order,
                                     std::mt19937& rng,Deadline deadline) {
    if(order.size()<4)return order;
    int n=static_cast<int>(order.size()),amount=std::min(n-2,2+static_cast<int>(rng()%4));
    std::vector<int> idx(n);std::iota(idx.begin(),idx.end(),0);
    // Half the time preferentially remove expensive steps, otherwise scatter
    // the destruction uniformly to escape different basins.
    if(rng()%2==0){
        State s=st.state;std::vector<int> costs;
        for(int x:order){
            auto t=targets(s);int j=static_cast<int>(std::find(s.b.begin(),s.b.end(),x)-s.b.begin());
            auto move=move_at(s,t,j);costs.push_back(move.cost);apply_move(s,move);
        }
        std::shuffle(idx.begin(),idx.end(),rng);
        std::stable_sort(idx.begin(),idx.end(),[&](int a,int b){return costs[a]>costs[b];});
        std::shuffle(idx.begin(),idx.begin()+std::min(n,amount*4),rng);
    }else std::shuffle(idx.begin(),idx.end(),rng);
    std::vector<bool> removed(n,false);
    for(int i=0;i<amount;++i)removed[idx[i]]=true;
    std::vector<int> remaining,free;
    for(int i=0;i<n;++i)(removed[i]?free:remaining).push_back(order[i]);
    while(!free.empty()&&!expired(deadline)){
        std::size_t pick=0,where=0,best_cost=std::numeric_limits<std::size_t>::max(),best_regret=0;
        for(std::size_t r=0;r<free.size();++r){
            std::size_t first=std::numeric_limits<std::size_t>::max(),second=first,position=0;
            std::size_t steps=remaining.size()+1;
            // Full placement scan for small inputs; coarse deterministic
            // positions plus a handful of random slots for large inputs.
            std::vector<std::size_t> slots;
            if(steps<=100){for(std::size_t q=0;q<steps;++q)slots.push_back(q);}
            else {
                for(std::size_t q=0;q<steps;q+=std::max<std::size_t>(1,steps/32))slots.push_back(q);
                slots.push_back(steps-1);
                for(int q=0;q<6;++q)slots.push_back(rng()%steps);
                std::sort(slots.begin(),slots.end());slots.erase(std::unique(slots.begin(),slots.end()),slots.end());
            }
            auto query=remaining;
            for(auto q:slots){
                if(expired(deadline))return order;
                query.insert(query.begin()+q,free[r]);
                auto cost=partial_order_cost(st,query);
                query.erase(query.begin()+q);
                if(cost<first){second=first;first=cost;position=q;}
                else if(cost<second)second=cost;
            }
            auto regret=second==std::numeric_limits<std::size_t>::max()?0:second-first;
            if(regret>best_regret||(regret==best_regret&&first<best_cost)){
                best_regret=regret;best_cost=first;pick=r;where=position;
            }
        }
        remaining.insert(remaining.begin()+where,free[pick]);free.erase(free.begin()+pick);
    }
    return free.empty()?remaining:order;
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
// Compare cyclic B adjacency rather than absolute stack tops, so rotated
// copies of essentially the same initial partition are not overrepresented.
static std::vector<int> partition_edges(const State& s){
    std::vector<int> edges(s.n(),-1);
    for(std::size_t i=0;i<s.b.size();++i)edges[s.b[i]]=s.b[(i+1)%s.b.size()];
    return edges;
}
static std::vector<SearchStart> diverse_portfolio(std::vector<SearchStart> candidates,int count){
    if(candidates.size()<=static_cast<std::size_t>(count))return candidates;
    std::vector<std::vector<int>> edges;
    for(const auto& e:candidates)edges.push_back(partition_edges(e.start.state));
    std::vector<SearchStart> chosen;
    std::vector<bool> used(candidates.size(),false);
    std::vector<int> distance(candidates.size(),edges.front().size());
    for(int pick=0;pick<count;++pick){
        std::size_t best=0;double best_score=std::numeric_limits<double>::infinity();
        for(std::size_t i=0;i<candidates.size();++i){
            if(used[i])continue;
            // Best initial completion remains first; diversity has a modest
            // move-count-equivalent weight, not an admissible lower bound.
            double score=static_cast<double>(candidates[i].cost)-(pick?0.12*distance[i]:0);
            if(score<best_score){best_score=score;best=i;}
        }
        used[best]=true;
        for(std::size_t i=0;i<candidates.size();++i)if(!used[i]){
            int d=0;for(std::size_t j=0;j<edges[i].size();++j)d+=edges[i][j]!=edges[best][j];
            distance[i]=std::min(distance[i],d);
        }
        chosen.push_back(std::move(candidates[best]));
    }
    return chosen;
}
struct ArmStats {
    std::size_t batches=0;
    double reward_rate=0;
};
static std::size_t choose_arm(const std::vector<SearchStart>& starts,const std::vector<ArmStats>& stats,
                              std::size_t round,int n){
    // Explicit exploration prevents an initially weak partition from being
    // starved merely because it was sampled late.
    if(round<starts.size())return round;
    if(round%5==0)return (round/5)%starts.size();
    auto best_cost=std::min_element(starts.begin(),starts.end(),
        [](const SearchStart& a,const SearchStart& b){return a.cost<b.cost;})->cost;
    double best=-std::numeric_limits<double>::infinity();std::size_t choice=0;
    for(std::size_t i=0;i<starts.size();++i){
        double gap=static_cast<double>(starts[i].cost-best_cost)/std::max(1.,n*.12);
        double explore=.65*std::sqrt(std::log(1.+round)/(1.+stats[i].batches));
        double score=-gap+std::log1p(10.*stats[i].reward_rate)+explore;
        if(score>best){best=score;choice=i;}
    }
    return choice;
}
static void improve_orders(std::vector<SearchStart>& starts,Deadline deadline,
                           Result& result,const State& initial,unsigned seed,bool adaptive,bool alns,const RankModel* ranker) {
    std::mt19937 rng(seed);
    std::size_t iteration=0,round=0,active=0;
    std::vector<ArmStats> stats(starts.size());
    auto batch_start=Clock::now();
    std::size_t batch_cost=0;
    constexpr std::size_t batch=16;
    while(!starts.empty()&&!expired(deadline)){
        // Round-robin with extra budget for the currently strongest prefix.
        std::size_t i=iteration%starts.size();
        if(iteration%3==0)i=static_cast<std::size_t>(std::min_element(starts.begin(),starts.end(),
            [](const SearchStart& a,const SearchStart& b){return a.cost<b.cost;})-starts.begin());
        if(adaptive){
            if(iteration%batch==0){
                auto now=Clock::now();
                if(iteration){
                    auto& stat=stats[active];
                    double elapsed=std::chrono::duration<double,std::milli>(now-batch_start).count();
                    double reward=static_cast<double>(batch_cost-starts[active].cost)/std::max(.001,elapsed);
                    stat.reward_rate=stat.batches?.75*stat.reward_rate+.25*reward:reward;
                    ++stat.batches;
                }
                active=choose_arm(starts,stats,round++,initial.n());
                batch_start=now;batch_cost=starts[active].cost;
            }
            i=active;
        }
        ++iteration;
        auto& entry=starts[i];auto candidate=entry.current;
        if(entry.stalls>=50){
            if(alns&&iteration%2==0)candidate=regret_repair(entry.start,entry.start.order,rng,deadline);
            else candidate=destroy_repair(entry.start,entry.start.order,rng,alns&&rng()%2?ranker:nullptr);
            entry.current_cost=evaluate(entry.start,candidate);
            entry.current=candidate;entry.stalls=0;
        }else if(alns&&iteration%23==0){
            candidate=regret_repair(entry.start,candidate,rng,deadline);
        }else if(iteration%3==0 && candidate.size()>=3){
            int length=std::min<int>(8+static_cast<int>(rng()%4),candidate.size());
            int from=static_cast<int>(rng()%(candidate.size()-length+1));
            candidate=reorder_window(entry.start,candidate,from,length);
        }else if(iteration%11==0){
            candidate=destroy_repair(entry.start,candidate,rng,alns&&rng()%2?ranker:nullptr);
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
        if(argc<7)throw std::runtime_error("usage: multi MILLISECONDS WIDTH BRANCH STARTS ROLLOUT_DEPTH [--adaptive] [--alns] [--rank-model PATH] [--seed N] INT... < baseline.ops");
        int ms=std::stoi(argv[1]),width=std::stoi(argv[2]),branch=std::stoi(argv[3]),limit=std::stoi(argv[4]),depth=std::stoi(argv[5]);
        if(ms<1||ms>600000||width<1||width>4096||branch<1||branch>512||limit<1||limit>128||depth<0||depth>32)
            throw std::runtime_error("invalid settings");
        bool adaptive=false,alns=false;unsigned seed=42;
        std::unique_ptr<RankModel> ranker;
        int first=6;
        while(first<argc){
            std::string opt=argv[first];
            if(opt=="--adaptive"){adaptive=true;++first;}
            else if(opt=="--alns"){alns=true;++first;}
            else if(opt=="--rank-model"){if(++first==argc)throw std::runtime_error("missing rank model");ranker=std::make_unique<RankModel>(argv[first++]);}
            else if(opt=="--seed"){if(++first==argc)throw std::runtime_error("missing seed");seed=static_cast<unsigned>(std::stoul(argv[first++]));}
            else break;
        }
        if(first==argc)throw std::runtime_error("missing input values");
        std::vector<int> values;
        for(int i=first;i<argc;++i){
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
        auto total=starts.size();
        if(adaptive)starts=diverse_portfolio(std::move(starts),std::min(128,limit*3));
        else if(starts.size()>static_cast<std::size_t>(limit))starts.resize(limit);
        // Give promising partitions an exact-window pass. Adaptive mode races
        // a broader, diverse portfolio before concentrating beam resources.
        for(std::size_t i=0;i<starts.size()&&!expired(sweep_deadline);++i){
            auto& e=starts[i];auto now=Clock::now();
            // Front-load the best initial partitions: do not split the budget
            // into tiny slices when n is large.
            auto slice=now+(sweep_deadline-now)/static_cast<int>(adaptive?starts.size()-i:std::min<std::size_t>(2,starts.size()-i));
            int window=adaptive?(initial.n()>200?9:11):(initial.n()>200?10:12);
            auto order=sweep_windows(e.start,e.start.order,window,slice);
            auto cost=evaluate(e.start,order);
            if(cost<e.cost){e.start.order=order;e.cost=cost;e.current=order;e.current_cost=cost;}
            result.offer(initial,e.start,e.start.order);
        }
        std::stable_sort(starts.begin(),starts.end(),[](const SearchStart& a,const SearchStart& b){return a.cost<b.cost;});
        const auto beam_starts=std::min<std::size_t>(starts.size(),limit);
        for(std::size_t i=0;i<beam_starts&&!expired(beam_deadline);++i){
            const auto now=Clock::now();
            auto slice=now+(beam_deadline-now)/static_cast<int>(beam_starts-i);
            if(adaptive){
                // Prioritize the best post-sweep partitions while still
                // leaving a share for the remaining beam candidates.
                double total_weight=0;
                for(std::size_t j=i;j<beam_starts;++j)
                    total_weight+=.35+std::exp(-static_cast<double>(starts[j].cost-starts[i].cost)/std::max(1.,initial.n()*.12));
                slice=now+std::chrono::duration_cast<Clock::duration>((beam_deadline-now)*(1.35/total_weight));
            }
            auto& e=starts[i];auto order=beam_order(e.start,width,branch,depth,slice,result,initial,ranker.get());
            auto cost=evaluate(e.start,order);
            if(cost<e.cost){e.start.order=order;e.cost=cost;e.current=order;e.current_cost=cost;}
            result.offer(initial,e.start,e.start.order);
        }
        improve_orders(starts,deadline,result,initial,seed,adaptive,alns,ranker.get());
        // Verified incumbent makes the search anytime: timeout cannot produce an invalid answer.
        // Local optimization is bounded to two passes, outside the approximate search budget.
        auto ops=optimize_local(initial,std::move(result.ops));
        if(!valid(initial,ops))throw std::runtime_error("optimizer violated invariant");
        std::cerr<<"starts="<<starts.size()<<"/"<<total<<" beam_starts="<<beam_starts
                 <<" adaptive="<<adaptive<<" alns="<<alns<<" rank="<<(ranker!=nullptr)<<" improvements="<<result.updates
                 <<" moves="<<ops.size()<<" elapsed_ms="
                 <<std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now()-start_time).count()<<"\n";
        for(Op o:ops)std::cout<<names[o]<<'\n';
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
