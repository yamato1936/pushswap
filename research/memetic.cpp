#include "genome.hpp"
#include "optimizer.hpp"
#include <iostream>
#include <unordered_set>

using namespace ps;
struct Individual {
    Genome g;
    std::size_t cost;
    int age=0;
};
static std::string fingerprint(const Genome& g){
    std::string s;
    for(auto* v:{&g.push,&g.cycle,&g.query}){
        int n=static_cast<int>(v->size());s.append(reinterpret_cast<const char*>(&n),sizeof(n));
        if(!v->empty())s.append(reinterpret_cast<const char*>(v->data()),v->size()*sizeof(int));
    }
    return s;
}
// Random circular cuts generate different valid LIS backbones.
static Genome fresh(const State& initial,std::mt19937& rng,int mode) {
    const int n=initial.n(),cut=rng()%n,shift=rng()%n;
    std::vector<int> ends,at,prev(n,-1);
    for(int i=0;i<n;++i){
        int x=initial.a[(cut+i)%n],y=(x+n-shift)%n;
        int j=static_cast<int>(std::lower_bound(ends.begin(),ends.end(),y)-ends.begin());
        if(j)prev[i]=at[j-1];
        if(j==static_cast<int>(ends.size())){ends.push_back(y);at.push_back(i);}
        else{ends[j]=y;at[j]=i;}
    }
    std::vector<bool> keep(n,false);
    for(int i=at.back();i>=0;i=prev[i])keep[initial.a[(cut+i)%n]]=true;
    if(ends.size()==initial.a.size())keep[initial.a[cut]]=false;
    Genome g;
    for(int x:initial.a)if(!keep[x])g.cycle.push_back(x);
    if(mode==0)std::sort(g.cycle.begin(),g.cycle.end());
    else if(mode==1)std::sort(g.cycle.rbegin(),g.cycle.rend());
    else if(mode==2)std::reverse(g.cycle.begin(),g.cycle.end());
    else if(mode==3)std::shuffle(g.cycle.begin(),g.cycle.end(),rng);
    canonical_cycle(g.cycle);
    greedy_push(initial,g,rng,mode==3?8:0);
    greedy_query(initial,g);return g;
}
class Search {
    const State& initial;
    std::mt19937 rng;
    int limit;
    Deadline deadline;
    std::vector<Individual> pop;
    std::vector<Op> best;
    std::unordered_set<std::string> seed_seen;
    std::size_t trials=0,updates=0,initial_genomes=0,crosses=0,keep_changes=0,local_steps=0;
    void offer(const Genome& g,std::size_t cost) {
        if(cost>=best.size())return;
        auto ops=decode_genome(initial,g);
        if(ops.size()<best.size()){best=std::move(ops);++updates;}
    }
    void seed_genome(Genome g) {
        if(!genome_valid(initial,g)||!seed_seen.insert(fingerprint(g)).second)return;
        ++initial_genomes;
        auto cost=genome_cost(initial,g);offer(g,cost);
        pop.push_back({std::move(g),cost,0});
    }
    void polish(Genome& g,int window){
        int r=static_cast<int>(g.push.size());
        if(r<3)return;
        if(rng()%2)polish_push(initial,g,1+rng()%(r-2),window);
        else polish_query(initial,g,rng()%(r-1),window);
        ++local_steps;
    }
    void improve(Genome& g,int kind) {
        if(kind<28)shuffle_mutation(g.push,rng);
        else if(kind<56)shuffle_mutation(g.query,rng);
        else if(kind<80){shuffle_mutation(g.cycle,rng);canonical_cycle(g.cycle);}
        else if(kind<89)polish(g,7+static_cast<int>(rng()%4));
        else if(kind<94){change_keep(initial,g,rng);++keep_changes;}
        else if(kind<97)greedy_query(initial,g);
        else if(kind<99)greedy_push(initial,g,rng,static_cast<int>(rng()%17));
        else {
            // Rebuild the B ring around either removal or insertion order.
            g.cycle=rng()%2?g.query:g.push;
            if(rng()%2)std::reverse(g.cycle.begin(),g.cycle.end());
            canonical_cycle(g.cycle);
            greedy_push(initial,g,rng,8);greedy_query(initial,g);
        }
    }
public:
    Search(const State& s,int population,unsigned seed,Deadline end,std::vector<Op> incumbent)
      :initial(s),rng(seed),limit(population),deadline(end),best(std::move(incumbent)) {}
    void add_ops(const std::vector<Op>& ops){
        if(!valid(initial,ops))return;
        if(ops.size()<best.size()){best=ops;++updates;}
        if(auto g=extract_genome(initial,ops))seed_genome(std::move(*g));
    }
    std::vector<Op> run(Deadline seeds){
        auto incumbent=best;add_ops(incumbent);
        if(initial.goal()||initial.n()<3)return best;
        enumerate_c_solutions(initial,seeds,[&](std::vector<Op> ops){add_ops(ops);});
        for(int i=0;i<limit&&(pop.empty()||Clock::now()<seeds);++i)seed_genome(fresh(initial,rng,i%5));
        if(pop.empty())seed_genome(fresh(initial,rng,0));
        std::stable_sort(pop.begin(),pop.end(),[](const auto& a,const auto& b){return a.cost<b.cost;});
        // Keep some different B rings/backbones, rather than cloning the elite.
        if(static_cast<int>(pop.size())>limit){
            std::vector<Individual> diverse;
            std::unordered_set<std::string> rings;
            for(auto& e:pop){
                Genome key{{},e.g.cycle,{}};
                if(rings.insert(fingerprint(key)).second)diverse.push_back(e);
                if(static_cast<int>(diverse.size())==limit)break;
            }
            for(auto& e:pop){
                if(static_cast<int>(diverse.size())==limit)break;
                if(std::none_of(diverse.begin(),diverse.end(),[&](const auto& p){return fingerprint(p.g)==fingerprint(e.g);}))diverse.push_back(e);
            }
            pop=std::move(diverse);
        }
        Individual elite=*std::min_element(pop.begin(),pop.end(),[](const auto& a,const auto& b){return a.cost<b.cost;});
        while(Clock::now()<deadline){
            ++trials;
            int p=rng()%pop.size();
            auto& current=pop[p];Genome child=current.g;
            if(current.age>800){
                // Reheat stagnating populations, protecting the global elite.
                if(rng()%4==0)child=fresh(initial,rng,rng()%5);
                else{
                    child=elite.g;
                    for(int k=0,kmax=3+rng()%8;k<kmax;++k)improve(child,rng()%94);
                }
                current.age=0;
                current.g=std::move(child);current.cost=genome_cost(initial,current.g);
                if(current.cost<elite.cost)elite=current;
                offer(current.g,current.cost);
                continue;
            }
            bool cross=rng()%35==0&&pop.size()>1;
            if(cross){
                const auto& donor=pop[rng()%pop.size()].g;
                if(rng()%3==0)child=crossover(initial,child,donor,rng);
                else {
                    std::vector<bool> rem(initial.n(),false);for(int x:child.push)rem[x]=true;
                    switch(rng()%3){
                        case 0:child.push=order_cross(child.push,donor.push,rem,rng);break;
                        case 1:child.query=order_cross(child.query,donor.query,rem,rng);break;
                        default:child.cycle=order_cross(child.cycle,donor.cycle,rem,rng);canonical_cycle(child.cycle);break;
                    }
                }
                ++crosses;
            }else improve(child,rng()%100);
            auto cost=genome_cost(initial,child);
            if(cost<elite.cost){elite={child,cost,0};}
            offer(child,cost);
            // Very low-temperature acceptance lets a lineage cross small
            // barriers, but does not sacrifice the separately stored elite.
            double temp=std::min(2.5,.30+current.age/180.0);
            bool accept=cost<=current.cost;
            if(!accept&&cost-current.cost<=8)
                accept=std::generate_canonical<double,32>(rng)<std::exp(-static_cast<double>(cost-current.cost)/temp);
            if(accept){if(cost<current.cost)current.age=0;else ++current.age;current.g=std::move(child);current.cost=cost;}
            else ++current.age;
            if(trials%512==0){
                auto worst=std::max_element(pop.begin(),pop.end(),[](const auto& a,const auto& b){return a.cost<b.cost;});
                if(worst->cost>elite.cost+initial.n()/4){*worst=elite;for(int k=0;k<3;++k)improve(worst->g,rng()%80);worst->cost=genome_cost(initial,worst->g);if(worst->cost<elite.cost)elite=*worst;offer(worst->g,worst->cost);}
            }
        }
        return best;
    }
    void stats() const {
        std::cerr<<"genomes="<<initial_genomes<<" population="<<pop.size()<<" trials="<<trials
          <<" crosses="<<crosses<<" keep_mutations="<<keep_changes<<" local_dp="<<local_steps
          <<" improvements="<<updates;
    }
};
int main(int argc,char** argv){
    try{
        if(argc<4)throw std::runtime_error("usage: memetic MILLISECONDS POPULATION [--seed N] INT... < incumbent.ops");
        int ms=std::stoi(argv[1]),population=std::stoi(argv[2]),first=3;
        unsigned seed=42;
        if(std::string(argv[first])=="--seed"){
            if(argc<6)throw std::runtime_error("missing seed or input");
            seed=static_cast<unsigned>(std::stoul(argv[first+1]));first+=2;
        }
        if(ms<1||ms>600000||population<1||population>128||first>=argc)throw std::runtime_error("invalid settings");
        std::vector<int> values;
        for(int i=first;i<argc;++i){std::size_t len=0;int x=std::stoi(argv[i],&len);if(len!=std::string(argv[i]).size())throw std::runtime_error("bad integer");values.push_back(x);}
        auto initial=ranks(values);std::string line;std::vector<Op> incumbent;
        while(std::getline(std::cin,line))incumbent.push_back(parse_op(line));
        if(!valid(initial,incumbent))throw std::runtime_error("invalid incumbent");
        auto begin=Clock::now();
        Search search(initial,population,seed,begin+std::chrono::milliseconds(ms),std::move(incumbent));
        auto ops=search.run(begin+std::chrono::milliseconds(ms*15/100));
        if(!valid(initial,ops))throw std::runtime_error("invalid output");
        ops=optimize_local(initial,std::move(ops));
        if(!valid(initial,ops))throw std::runtime_error("invalid optimized output");
        search.stats();
        std::cerr<<" moves="<<ops.size()<<" elapsed_ms="<<std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now()-begin).count()<<"\n";
        for(Op o:ops)std::cout<<names[o]<<'\n';
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
