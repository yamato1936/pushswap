#include "state.hpp"
#include "optimizer.hpp"
#include <fstream>
#include <iostream>
#include <memory>
#include <unordered_set>

using namespace ps;
struct Model {
    std::vector<Features> w1;
    std::vector<double> b1,w2;
    double b2=0;
    explicit Model(const std::string& filename) {
        if(filename=="-")return;
        std::ifstream f(filename);
        std::string version; int input=0,hidden=0;
        if(!(f>>version>>input>>hidden)||version!="PSMLP1"||input!=features_count||hidden<1||hidden>128)
            throw std::runtime_error("bad model header");
        w1.resize(hidden);b1.resize(hidden);w2.resize(hidden);
        for(int h=0;h<hidden;++h)for(double& x:w1[h])f>>x;
        for(double& x:b1)f>>x;
        for(double& x:w2)f>>x;
        if(!(f>>b2))throw std::runtime_error("bad model weights");
        for(const auto& w:w1)for(double x:w)if(!std::isfinite(x))throw std::runtime_error("non-finite weight");
        for(double x:b1)if(!std::isfinite(x))throw std::runtime_error("non-finite weight");
        for(double x:w2)if(!std::isfinite(x))throw std::runtime_error("non-finite weight");
        if(!std::isfinite(b2))throw std::runtime_error("non-finite weight");
    }
    double predict(const State& s) const {
        if(s.goal())return 0;
        if(w1.empty())return s.b.size()*2.0;
        auto x=features(s);double y=b2;
        for(std::size_t h=0;h<w1.size();++h) {
            double z=std::inner_product(x.begin(),x.end(),w1[h].begin(),b1[h]);
            y+=std::max(0.0,z)*w2[h];
        }
        return std::max(0.0,y*s.n());
    }
};
struct Node {
    State s; std::vector<Op> ops; double score=0;
};
static std::string state_key(const State& s){
    std::string str;str.reserve((s.n()+1)*sizeof(int));
    auto append=[&](int v){str.append(reinterpret_cast<const char*>(&v),sizeof(v));};
    append(static_cast<int>(s.a.size()));for(int x:s.a)append(x);for(int x:s.b)append(x);
    return str;
}
static std::vector<Op> solve(const State& initial,std::vector<Op> incumbent,int width,int branch,
                             const Model& model,const PatternDB* pdb){
    if(!valid(initial,incumbent))throw std::runtime_error("invalid baseline input");
    Node prefix{initial,{},0};
    // Reconstruct the splitting phase of the baseline.
    for(Op o:incumbent){if(o==PA)break;apply(prefix.s,o);prefix.ops.push_back(o);}
    if(prefix.s.a.empty()||prefix.s.b.empty()||descents(prefix.s.a,true)!=0)return incumbent;
    std::vector<Node> beam{std::move(prefix)};
    while(!beam.empty()&&!beam.front().s.b.empty()){
        std::vector<Node> pool;
        for(const auto& node:beam){
            auto target=targets(node.s);
            std::vector<std::pair<int,int>> cand;
            for(int j=0;j<static_cast<int>(node.s.b.size());++j){
                int c=rotation_cost(target[node.s.b[j]],j,node.s.a.size(),node.s.b.size());
                cand.emplace_back(c,j);
            }
            std::sort(cand.begin(),cand.end());
            for(int i=0;i<std::min(branch,static_cast<int>(cand.size()));++i){
                Node child=node;
                int j=cand[i].second;
                auto ops=rotation_path(target[node.s.b[j]],j,node.s.a.size(),node.s.b.size());
                ops.push_back(PA);
                for(Op o:ops){apply(child.s,o);child.ops.push_back(o);}
                double lower=child.s.b.size();
                if(pdb)lower=pdb->bound(child.s);
                if(child.ops.size()+lower>=incumbent.size())continue;
                child.score=child.ops.size()+std::max(lower,model.predict(child.s));
                pool.push_back(std::move(child));
            }
        }
        std::stable_sort(pool.begin(),pool.end(),[](const Node& a,const Node& b){return a.score<b.score;});
        beam.clear();std::unordered_set<std::string> seen;
        for(auto& node:pool){
            if(seen.insert(state_key(node.s)).second)beam.push_back(std::move(node));
            if(static_cast<int>(beam.size())==width)break;
        }
    }
    for(auto& node:beam){
        finalize(node.s,node.ops);
        if(node.ops.size()<incumbent.size()&&valid(initial,node.ops))incumbent=std::move(node.ops);
    }
    return incumbent;
}
int main(int argc,char** argv){
    try{
        if(argc<6)throw std::runtime_error("usage: beam WIDTH BRANCH MODEL|- PDB_SIZE(0..8) INT... < baseline.ops");
        int width=std::stoi(argv[1]),branch=std::stoi(argv[2]),k=std::stoi(argv[4]);
        if(width<1||width>512||branch<1||branch>512||k<0||k>8)throw std::runtime_error("bad beam settings");
        Model model(argv[3]);std::unique_ptr<PatternDB> pdb;
        if(k)pdb=std::make_unique<PatternDB>(k);
        std::vector<int> values;
        for(int i=5;i<argc;++i){std::size_t len=0;int x=std::stoi(argv[i],&len);if(len!=std::string(argv[i]).size())throw std::runtime_error("bad integer");values.push_back(x);}
        auto initial=ranks(values);std::vector<Op> baseline;std::string s;
        while(std::getline(std::cin,s))baseline.push_back(parse_op(s));
        auto ops=solve(initial,std::move(baseline),width,branch,model,pdb.get());
        ops=optimize_local(initial,std::move(ops));
        for(Op o:ops)std::cout<<names[o]<<'\n';
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
