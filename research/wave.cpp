#include "wave.hpp"
#include "optimizer.hpp"
#include "symmetry.hpp"
#include <fstream>
#include <iostream>
#include <unordered_set>

using namespace ps;
struct Candidate {Wave w;std::size_t cost;int age=0;};
static std::string fingerprint(const Wave& w){
    std::string s;
    for(auto* v:{&w.events,&w.a_circle,&w.b_circle}){
        int len=static_cast<int>(v->size());
        s.append(reinterpret_cast<const char*>(&len),sizeof(len));
        if(len)s.append(reinterpret_cast<const char*>(v->data()),v->size()*sizeof(int));
    }
    return s;
}
static int push_runs(const std::vector<Op>& ops){
    int runs=0,last=-1;
    for(Op o:ops)if(o==PA||o==PB){if(o!=last)++runs;last=o;}
    return runs;
}
class WaveSearch {
    const State& initial;
    std::mt19937 rng;
    int limit;
    Deadline deadline;
    std::vector<Op> best;
    std::vector<Candidate> pop;
    std::unordered_set<std::string> seen;
    std::size_t trials=0,updates=0,dp_trials=0,dp_savings=0,interleaved=0,invalid=0,seed_count=0,window_trials=0;
    std::size_t model_best=std::numeric_limits<std::size_t>::max(),multi_best=std::numeric_limits<std::size_t>::max();
    std::optional<Wave> model_candidate,multi_candidate;
    void offer(const Wave& w,std::size_t cost){
        if(cost<model_best){model_best=cost;model_candidate=w;}
        if(wave_runs(w,initial.n())>2&&cost<multi_best){multi_best=cost;multi_candidate=w;}
        if(cost>=best.size())return;
        auto ops=decode_wave(initial,w);
        if(ops.size()!=cost)throw std::runtime_error("wrong wave cost");
        best=std::move(ops);++updates;
    }
    void seed_wave(Wave w){
        auto cost=wave_cost(initial,w);if(cost==std::numeric_limits<std::size_t>::max())return;
        if(!seen.insert(fingerprint(w)).second)return;
        ++seed_count;offer(w,cost);pop.push_back({std::move(w),cost,0});
    }
    Wave remerge(const Wave& w){
        Genome g;wave_orders(w,initial.n(),g.push,g.query);g.cycle=w.b_circle;
        auto child=make_wave(initial,g,rng);child.events=w.events;return child;
    }
    std::size_t optimize(Wave& w){
        auto before=wave_cost(initial,w);auto after=schedule_dp(initial,w);
        ++dp_trials;
        if(after<before)dp_savings+=before-after;
        return after;
    }
    void reorder(Wave& w){
        Genome g;wave_orders(w,initial.n(),g.push,g.query);g.cycle=w.b_circle;
        if(rng()%2)shuffle_mutation(g.push,rng);else shuffle_mutation(g.query,rng);
        w.events=g.push;for(int x:g.query)w.events.push_back(initial.n()+x);
    }
public:
    WaveSearch(const State& s,int population,unsigned seed,Deadline end,std::vector<Op> incumbent)
      :initial(s),rng(seed),limit(population),deadline(end),best(std::move(incumbent)) {}
    void add_ops(const std::vector<Op>& ops){
        if(!valid(initial,ops))throw std::runtime_error("invalid seed solution");
        if(ops.size()<best.size()){best=ops;++updates;}
        if(auto w=extract_wave(initial,ops)){
            seed_wave(*w);seed_wave(remerge(*w));
        }else if(auto g=extract_genome(initial,ops))seed_wave(make_wave(initial,*g,rng));
    }
    std::vector<Op> run(Deadline seed_end){
        if(initial.goal()||initial.n()<3)return best;
        auto incumbent=best;add_ops(incumbent);
        auto now=Clock::now();auto split=now+(seed_end-now)*2/3;
        enumerate_c_solutions(initial,split,[&](std::vector<Op> ops){add_ops(ops);});
        auto inverted=inverse_permutation(initial);
        enumerate_c_solutions(inverted,seed_end,[&](std::vector<Op> ops){add_ops(inverse_solution(inverted,ops));});
        if(pop.empty())return best;
        std::stable_sort(pop.begin(),pop.end(),[](const auto& a,const auto& b){return a.cost<b.cost;});
        if(static_cast<int>(pop.size())>limit){
            std::vector<Candidate> diverse;std::unordered_set<std::string> circles;
            for(auto& c:pop){
                Wave key{{},{},c.w.b_circle};
                if(circles.insert(fingerprint(key)).second)diverse.push_back(c);
                if(static_cast<int>(diverse.size())==limit)break;
            }
            for(auto& c:pop){
                if(static_cast<int>(diverse.size())==limit)break;
                if(std::none_of(diverse.begin(),diverse.end(),[&](const auto& x){return fingerprint(x.w)==fingerprint(c.w);}))diverse.push_back(c);
            }
            pop=std::move(diverse);
        }
        Candidate elite=pop.front();
        for(auto& c:pop){
            if(Clock::now()>=deadline)break;
            // First run the exact interleaving pass on every selected seed.
            auto child=c.w;auto cost=optimize(child);
            if(cost<=c.cost){c.w=std::move(child);c.cost=cost;}
            offer(c.w,c.cost);
            if(c.cost<elite.cost)elite=c;
        }
        while(Clock::now()<deadline){
            ++trials;
            auto& current=pop[rng()%pop.size()];
            Wave child=current.w;
            if(current.age>1000){
                child=elite.w;
                for(int i=0;i<3;++i){wave_merge_mutation(child,initial.n(),rng);shuffle_mutation(child.b_circle,rng);}
                canonical_cycle(child.b_circle);
                current.age=0;
                auto c=optimize(child);
                offer(child,c);if(c<elite.cost)elite={child,c,0};
                current={std::move(child),c,0};
                continue;
            }
            int kind=rng()%100;bool dp=false;
            if(kind<42)wave_event_mutation(child,initial.n(),rng);
            else if(kind<61){shuffle_mutation(child.b_circle,rng);canonical_cycle(child.b_circle);}
            else if(kind<73)wave_merge_mutation(child,initial.n(),rng);
            else if(kind<88){
                int size=static_cast<int>(child.events.size());
                if(size>2){polish_wave_window(initial,child,rng()%(size-1),7+static_cast<int>(rng()%4));++window_trials;}
            }
            else if(kind<91){child=remerge(child);}
            else if(kind<93){
                Genome g;wave_orders(child,initial.n(),g.push,g.query);g.cycle=child.b_circle;
                change_keep(initial,g,rng);child=make_wave(initial,g,rng);dp=true;
            }
            else if(kind<97){reorder(child);dp=true;}
            else dp=true;
            if(!wave_valid(initial,child)){++invalid;++current.age;continue;}
            std::size_t c;
            if(dp&&Clock::now()<deadline)c=optimize(child);
            else c=wave_cost(initial,child);
            if(wave_runs(child,initial.n())>2)++interleaved;
            offer(child,c);
            if(c<elite.cost)elite={child,c,0};
            double temp=std::min(2.,.25+current.age/250.);
            bool accept=c<=current.cost;
            if(!accept&&c-current.cost<=7)accept=std::generate_canonical<double,32>(rng)<std::exp(-static_cast<double>(c-current.cost)/temp);
            if(accept){if(c<current.cost)current.age=0;else ++current.age;current.w=std::move(child);current.cost=c;}
            else ++current.age;
            if(trials%512==0){
                auto worst=std::max_element(pop.begin(),pop.end(),[](const auto& a,const auto& b){return a.cost<b.cost;});
                if(worst->cost>elite.cost+initial.n()/5){*worst=elite;worst->w=remerge(worst->w);worst->cost=wave_cost(initial,worst->w);offer(worst->w,worst->cost);}
            }
        }
        return best;
    }
    std::vector<Op> candidate(bool multi) const{
        const auto& w=multi?multi_candidate:model_candidate;
        if(!w)return {};
        return decode_wave(initial,*w);
    }
    void stats() const{
        std::cerr<<"seeds="<<seed_count<<" population="<<pop.size()<<" trials="<<trials
          <<" dp_trials="<<dp_trials<<" dp_savings="<<dp_savings<<" interleaved_trials="<<interleaved
          <<" window_trials="<<window_trials<<" invalid_mutations="<<invalid<<" improvements="<<updates
          <<" model_best="<<(model_best==std::numeric_limits<std::size_t>::max()?0:model_best)
          <<" multi_best="<<(multi_best==std::numeric_limits<std::size_t>::max()?0:multi_best);
    }
};
static std::vector<Op> read_ops(std::istream& input){
    std::vector<Op> ops;std::string line;
    while(std::getline(input,line))ops.push_back(parse_op(line));
    return ops;
}
int main(int argc,char** argv){
    try{
        if(argc<4)throw std::runtime_error("usage: wave MILLISECONDS POPULATION [--seed N] [--seed-file PATH] [--candidate-file PATH] [--multi-file PATH] [--inverse] INT... < incumbent.ops");
        int ms=std::stoi(argv[1]),population=std::stoi(argv[2]),first=3;unsigned seed=42;
        std::vector<std::string> files;std::string candidate_file,multi_file;bool inverse_mode=false;
        while(first<argc){
            std::string opt=argv[first];
            if(opt=="--seed"){if(++first==argc)throw std::runtime_error("missing seed");seed=static_cast<unsigned>(std::stoul(argv[first++]));}
            else if(opt=="--seed-file"){if(++first==argc)throw std::runtime_error("missing seed file");files.emplace_back(argv[first++]);}
            else if(opt=="--candidate-file"){if(++first==argc)throw std::runtime_error("missing candidate file");candidate_file=argv[first++];}
            else if(opt=="--multi-file"){if(++first==argc)throw std::runtime_error("missing multi file");multi_file=argv[first++];}
            else if(opt=="--inverse"){inverse_mode=true;++first;}
            else break;
        }
        if(ms<1||ms>600000||population<1||population>128||first>=argc||argc-first>2000)
            throw std::runtime_error("invalid settings (research input limit 2000)");
        std::vector<int> values;
        for(int i=first;i<argc;++i){std::size_t len=0;int x=std::stoi(argv[i],&len);if(len!=std::string(argv[i]).size())throw std::runtime_error("bad integer");values.push_back(x);}
        if(!candidate_file.empty()&&candidate_file==multi_file)throw std::runtime_error("candidate paths must be distinct");
        for(const auto& file:files)if(file==candidate_file||file==multi_file)throw std::runtime_error("candidate path matches seed file");
        auto original=ranks(values);auto incumbent=read_ops(std::cin);
        if(!valid(original,incumbent))throw std::runtime_error("invalid incumbent");
        auto initial=inverse_mode?inverse_permutation(original):original;
        auto oriented=inverse_mode?inverse_solution(original,incumbent):incumbent;
        auto begin=Clock::now();WaveSearch search(initial,population,seed,begin+std::chrono::milliseconds(ms),oriented);
        for(const auto& path:files){
            std::ifstream input(path);if(!input)throw std::runtime_error("cannot open seed file");
            auto ops=read_ops(input);search.add_ops(inverse_mode?inverse_solution(original,ops):ops);
        }
        auto ops=search.run(begin+std::chrono::milliseconds(ms*15/100));
        if(!valid(initial,ops)||ops.size()>oriented.size())throw std::runtime_error("invalid wave output");
        ops=optimize_local(initial,std::move(ops));if(!valid(initial,ops))throw std::runtime_error("invalid optimized output");
        if(inverse_mode)ops=inverse_solution(initial,ops);
        if(!valid(original,ops)||ops.size()>incumbent.size())throw std::runtime_error("invalid mapped output");
        auto write_candidate=[&](const std::string& path,bool multi){
            if(path.empty())return;
            auto candidate=search.candidate(multi);
            std::ofstream output(path);
            if(!output)throw std::runtime_error("cannot write candidate file");
            if(candidate.empty())return;
            if(inverse_mode)candidate=inverse_solution(initial,candidate);
            if(!valid(original,candidate))throw std::runtime_error("invalid sidecar solution");
            for(Op o:candidate)output<<names[o]<<'\n';
            if(!output)throw std::runtime_error("candidate file write failed");
        };
        write_candidate(candidate_file,false);write_candidate(multi_file,true);
        std::cerr<<"orientation="<<(inverse_mode?"inverse":"forward")<<" ";search.stats();std::cerr<<" push_runs="<<push_runs(incumbent)<<"->"<<push_runs(ops)<<" moves="<<ops.size()<<" elapsed_ms="
                               <<std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now()-begin).count()<<"\n";
        for(Op o:ops)std::cout<<names[o]<<'\n';
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
