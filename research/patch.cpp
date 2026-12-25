#include "collision.hpp"
#include <iostream>
#include <unordered_set>

using namespace ps;
struct WindowKey {
    BridgeHash a,b;int limit;
    bool operator==(const WindowKey& x) const{return a==x.a&&b==x.b&&limit==x.limit;}
};
struct WindowHasher {
    std::size_t operator()(const WindowKey& k) const{
        BridgeHasher h;auto a=h(k.a),b=h(k.b);
        return a^(b+(a<<6)+(a>>2))^static_cast<unsigned>(k.limit);
    }
};
struct Trajectory {
    std::vector<State> states;
    std::vector<BridgeHash> hashes;
    Trajectory(const State& initial,const std::vector<Op>& ops,const BridgeKeys& keys){
        states.reserve(ops.size()+1);hashes.reserve(ops.size()+1);
        BridgeRing ring(initial,initial,keys);
        states.push_back(initial);hashes.push_back(ring.id());
        for(Op o:ops){ring.step(o);states.push_back(ring.state());hashes.push_back(ring.id());}
        if(!states.back().goal())throw std::runtime_error("invalid trajectory");
    }
};
struct PatchStats {
    std::size_t attempts=0,nodes=0,complete=0,shortcuts=0,equal=0,saved=0,cache_hits=0,extra_push_bridges=0,collision_nodes=0,collision_shortcuts=0;
};
static std::string op_key(const std::vector<Op>& ops){
    std::string out;out.reserve(ops.size());
    for(Op o:ops)out.push_back(static_cast<char>(o+1));
    return out;
}
static int push_runs(const std::vector<Op>& ops){
    int runs=0;std::optional<Op> previous;
    for(Op o:ops)if(o==PA||o==PB){if(!previous||o!=*previous)++runs;previous=o;}
    return runs;
}
static bool mixed_push(const std::vector<Op>& ops){
    return std::find(ops.begin(),ops.end(),PA)!=ops.end()&&std::find(ops.begin(),ops.end(),PB)!=ops.end();
}
static std::vector<Op> patch(const State& initial,std::vector<Op> ops,int max_window,std::size_t cap,
        bool plateau,int collision_radius,unsigned seed,BridgeClock::time_point deadline,PatchStats& stats){
    BridgeKeys keys(initial.n());std::mt19937 rng(seed);
    std::unordered_set<WindowKey,WindowHasher> failed;
    std::unordered_set<std::string> paths;
    paths.insert(op_key(ops));
    auto current=Trajectory(initial,ops,keys);
    // Multi-source collision search covers many overlapping endpoint pairs
    // with one index. No bound on segment length inside a block.
    if(collision_radius>0){
        auto now=BridgeClock::now();auto end=now+(deadline-now)/4;
        int radius=collision_radius;
        int block=radius>=4?32:radius==3?96:160;
        std::size_t collision_cap=std::max<std::size_t>(cap,120000);
        int first=0;
        while(first<static_cast<int>(ops.size())&&BridgeClock::now()<end){
            int last=std::min(first+block,static_cast<int>(ops.size()));
            auto order=bridge_order();std::shuffle(order.begin(),order.end(),rng);
            auto result=collision_search(current.states,first,last,radius,keys,collision_cap,end,order);
            stats.collision_nodes+=result.nodes;
            if(result.best){
                const auto& m=*result.best;
                auto candidate=ops;
                candidate.erase(candidate.begin()+m.from,candidate.begin()+m.to);
                candidate.insert(candidate.begin()+m.from,m.path.begin(),m.path.end());
                if(candidate.size()>=ops.size()||!valid(initial,candidate))
                    throw std::runtime_error("collision replay failed");
                stats.saved+=ops.size()-candidate.size();++stats.shortcuts;++stats.collision_shortcuts;
                if(mixed_push(m.path))++stats.extra_push_bridges;
                ops=std::move(candidate);paths.insert(op_key(ops));
                current=Trajectory(initial,ops,keys);
                first=std::max(0,m.from-block/3);
            }else first+=std::max(1,block/2);
        }
    }
    int width=4;int passes=0;auto last_improvement=BridgeClock::now();
    while(BridgeClock::now()<deadline&&ops.size()>=2){
        int maxw=std::min(max_window,static_cast<int>(ops.size()));
        width=std::min(width,maxw);
        std::vector<int> starts(ops.size()-width+1);std::iota(starts.begin(),starts.end(),0);
        std::shuffle(starts.begin(),starts.end(),rng);
        bool improved=false,altered=false;
        std::size_t before=stats.attempts;
        for(int from:starts){
            auto now=BridgeClock::now();if(now>=deadline)break;
            int to=from+width;
            // Strict shortening first. On later sweeps, occasionally permit
            // a different equal-length path, to cross a local plateau.
            bool allow_equal=plateau&&width>=5&&(passes>=1||now-last_improvement>=std::chrono::milliseconds(350))&&rng()%12==0;
            int limit=width-(allow_equal?0:1);
            WindowKey key{current.hashes[from],current.hashes[to],limit};
            if(!allow_equal&&failed.count(key)){++stats.cache_hits;continue;}
            auto order=bridge_order();std::shuffle(order.begin(),order.end(),rng);
            auto budget=std::min(deadline,now+std::chrono::milliseconds(width>=11?35:20));
            auto result=bridge_path(current.states[from],current.states[to],keys,limit,cap,budget,order);
            ++stats.attempts;stats.nodes+=result.nodes;stats.complete+=result.complete;
            if(!result.path){
                if(!allow_equal)failed.insert(key);
                continue;
            }
            auto& path=*result.path;
            if(path.size()==static_cast<std::size_t>(width)&&
               std::equal(path.begin(),path.end(),ops.begin()+from))continue;
            std::vector<Op> candidate;
            candidate.reserve(ops.size()-width+path.size());
            candidate.insert(candidate.end(),ops.begin(),ops.begin()+from);
            candidate.insert(candidate.end(),path.begin(),path.end());
            candidate.insert(candidate.end(),ops.begin()+to,ops.end());
            if(candidate.size()>ops.size()||!valid(initial,candidate))
                throw std::runtime_error("bridge replay failed");
            auto code=op_key(candidate);
            if(!paths.insert(std::move(code)).second)continue;
            if(candidate.size()<ops.size()){
                ++stats.shortcuts;stats.saved+=ops.size()-candidate.size();improved=true;last_improvement=BridgeClock::now();
            }else{++stats.equal;}
            if(mixed_push(path))++stats.extra_push_bridges;
            ops=std::move(candidate);
            current=Trajectory(initial,ops,keys);
            altered=true;
            break;
        }
        if(improved){width=std::max(4,width-1);continue;}
        if(altered){
            // Continue nearby after a neutral move instead of restarting
            // all smaller-window passes on every plateau transition.
            if(width<maxw)++width;
            else {width=std::max(4,maxw-2);++passes;}
            continue;
        }
        if(width<maxw)++width;
        else {
            ++passes;
            if(!plateau||maxw<5||stats.attempts==before)break;
            width=std::max(5,maxw-3);
        }
    }
    return ops;
}
int main(int argc,char** argv){
    try{
        if(argc<4)throw std::runtime_error("usage: patch MILLISECONDS MAX_WINDOW [--nodes N] [--collision-depth N] [--plateau] [--seed N] INT... < incumbent.ops");
        int ms=std::stoi(argv[1]),window=std::stoi(argv[2]),first=3;
        std::size_t cap=80000;unsigned seed=42;bool plateau=false;int collision_radius=3;
        while(first<argc){
            std::string opt=argv[first];
            if(opt=="--nodes"){if(++first==argc)throw std::runtime_error("missing node cap");cap=std::stoull(argv[first++]);}
            else if(opt=="--seed"){if(++first==argc)throw std::runtime_error("missing seed");seed=static_cast<unsigned>(std::stoul(argv[first++]));}
            else if(opt=="--collision-depth"){if(++first==argc)throw std::runtime_error("missing collision depth");collision_radius=std::stoi(argv[first++]);}
            else if(opt=="--plateau"){plateau=true;++first;}
            else break;
        }
        if(ms<1||ms>600000||window<4||window>14||cap<2||cap>2000000||collision_radius<0||collision_radius>4||first>=argc)
            throw std::runtime_error("invalid settings");
        std::vector<int> values;
        for(int i=first;i<argc;++i){
            std::size_t len=0;int x=std::stoi(argv[i],&len);
            if(len!=std::string(argv[i]).size())throw std::runtime_error("bad integer");
            values.push_back(x);
        }
        auto initial=ranks(values);std::string line;std::vector<Op> ops;
        while(std::getline(std::cin,line))ops.push_back(parse_op(line));
        if(!valid(initial,ops))throw std::runtime_error("invalid incumbent");
        std::size_t original=ops.size();int original_runs=push_runs(ops);auto begin=BridgeClock::now();PatchStats stats;
        if(ops.size()>=2)ops=patch(initial,std::move(ops),window,cap,plateau,collision_radius,seed,begin+std::chrono::milliseconds(ms),stats);
        if(!valid(initial,ops)||ops.size()>original)throw std::runtime_error("invalid patch output");
        std::cerr<<"attempts="<<stats.attempts<<" nodes="<<stats.nodes<<" complete="<<stats.complete
                 <<" shortcuts="<<stats.shortcuts<<" equal="<<stats.equal<<" saved="<<stats.saved
                 <<" collision_nodes="<<stats.collision_nodes<<" collision_shortcuts="<<stats.collision_shortcuts
                 <<" mixed_push_bridges="<<stats.extra_push_bridges<<" cache_hits="<<stats.cache_hits
                 <<" push_runs="<<original_runs<<"->"<<push_runs(ops)<<" moves="<<ops.size()<<" elapsed_ms="
                 <<std::chrono::duration_cast<std::chrono::milliseconds>(BridgeClock::now()-begin).count()<<"\n";
        for(Op o:ops)std::cout<<names[o]<<'\n';
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
