#pragma once
#include "macro.hpp"
#include <fstream>

namespace ps {
// Features are candidate-relative, not a distance estimate for arbitrary
// states. Pairwise training compares siblings from the same PA state.
inline constexpr int ranking_dim=24;
using RankFeatures=std::array<double,ranking_dim>;
struct RankContext {
    const State& s;
    int n,m,k,min_cost;
    std::vector<int> prefix,bpos,next_rank,prev_rank;
    explicit RankContext(const State& state):s(state),n(s.n()),m(s.a.size()),k(s.b.size()),
        min_cost(std::numeric_limits<int>::max()),prefix(n+1,0),bpos(n,-1),next_rank(n),prev_rank(n) {
        for(int x:s.a)prefix[x+1]=1;
        for(int i=0;i<n;++i)prefix[i+1]+=prefix[i];
        int low=n,high=-1;
        for(int i=0;i<k;++i){int x=s.b[i];bpos[x]=i;low=std::min(low,x);high=std::max(high,x);}
        int p=low;
        for(int x=n-1;x>=0;--x){next_rank[x]=p;if(bpos[x]>=0)p=x;}
        p=high;
        for(int x=0;x<n;++x){prev_rank[x]=p;if(bpos[x]>=0)p=x;}
        auto t=targets(s);
        for(int j=0;j<k;++j)min_cost=std::min(min_cost,move_at(s,t,j).cost);
    }
    int next_cost(int j,int q) const {
        int x=s.b[j];
        if(k<=1)return std::min(x,n-x);
        if(q==j)return std::numeric_limits<int>::max()/4;
        int y=s.b[q];
        int a=(prefix[y]-prefix[x]+(y<x?m:0)+1)%(m+1);
        int b=(q-j-1+k)%k;
        return rotation_cost(a,b,m+1,k-1)+1;
    }
    RankFeatures get(const Move& move) const {
        int j=move.j,x=s.b[j],a=std::abs(move.a),b=std::abs(move.b);
        int successor=(j+1)%k,predecessor=(j+k-1)%k;
        double fraction=static_cast<double>(k)/n;
        int best=k==1?std::min(x,n-x):std::numeric_limits<int>::max()/4;
        double sum=0,cheap=0;int count=0;
        // Exact one-step costs for a bounded neighborhood in circular B.
        // Duplicates in tiny B are avoided, and rank-nearest neighbors help
        // in addition to stack-position-nearest ones.
        std::array<int,10> samples{};int used=0;
        auto observe=[&](int q){
            if(q<0||q==j||std::find(samples.begin(),samples.begin()+used,q)!=samples.begin()+used)return;
            samples[used++]=q;int c=next_cost(j,q);
            best=std::min(best,c);sum+=c;cheap+=c<=3;++count;
        };
        for(int off=1;off<=4;++off){observe((j+off)%k);observe((j+k-off%k)%k);}
        if(k>1){observe(bpos[next_rank[x]]);observe(bpos[prev_rank[x]]);}
        double avg=count?sum/count:best;
        double cheap_fraction=count?cheap/count:0;
        int nc=next_cost(j,successor),pc=next_cost(j,predecessor);
        int target_gap=n;
        // The supplied target is in circular A; get its rank by the signed offset.
        int ai=(move.a+m)%m;int target=s.a[ai];
        target_gap=(target-x+n)%n;
        return {static_cast<double>(move.cost),static_cast<double>(move.cost-min_cost),
            static_cast<double>(a),static_cast<double>(b),
            static_cast<double>(a+b-(move.cost-1)),fraction,
            static_cast<double>(x)/n,static_cast<double>(std::min(j,k-j))/k,
            static_cast<double>((x-s.a.front()+n)%n)/n,
            static_cast<double>((s.b[successor]-x+n)%n)/n,
            static_cast<double>((x-s.b[predecessor]+n)%n)/n,
            static_cast<double>(target_gap)/n,
            static_cast<double>(nc),static_cast<double>(pc),static_cast<double>(best),
            avg,cheap_fraction,static_cast<double>(move.cost+best),
            fraction*move.cost,fraction*best,
            static_cast<double>(move.a<0),static_cast<double>(move.b<0),
            static_cast<double>(std::min(x,n-x))/n,
            static_cast<double>((move.a>0&&move.b>0)||(move.a<0&&move.b<0))};
    }
};

class RankModel {
    RankFeatures mean{},scale{},weights{};
public:
    explicit RankModel(const std::string& path){
        std::ifstream f(path);std::string magic;int size=0;
        if(!(f>>magic>>size)||magic!="PSRANK1"||size!=ranking_dim)
            throw std::runtime_error("invalid rank model header");
        for(double& x:mean)f>>x;
        for(double& x:scale)f>>x;
        for(double& x:weights)f>>x;
        if(!f)throw std::runtime_error("invalid rank model weights");
        for(int i=0;i<ranking_dim;++i)
            if(!std::isfinite(mean[i])||!std::isfinite(scale[i])||scale[i]<=0||!std::isfinite(weights[i]))
                throw std::runtime_error("invalid rank model coefficient");
    }
    double score(const RankFeatures& x) const {
        double sum=0;
        for(int i=0;i<ranking_dim;++i)sum+=weights[i]*(x[i]-mean[i])/scale[i];
        return sum;
    }
};

// Keep an immediate-cost core and use the learned rank for the remaining
// slots. Global beam comparisons still use accumulated cost + actual rollout,
// since the learned pairwise score is not calibrated across parent states.
inline std::vector<Move> ranked_moves(const State& s,int branch,const RankModel* ranker){
    auto t=targets(s);std::vector<Move> moves;
    for(int j=0;j<static_cast<int>(s.b.size());++j)moves.push_back(move_at(s,t,j));
    auto cmp=[](const Move& a,const Move& b){return a.cost==b.cost?a.j<b.j:a.cost<b.cost;};
    auto count=std::min<std::size_t>(branch,moves.size());
    auto pool=std::min(moves.size(),count*(ranker?3:1));
    std::partial_sort(moves.begin(),moves.begin()+pool,moves.end(),cmp);
    if(!ranker||count<=1){moves.resize(count);return moves;}
    std::size_t core=(count+1)/2;
    RankContext context(s);
    std::vector<std::pair<double,std::size_t>> scores;
    for(std::size_t i=core;i<pool;++i)scores.emplace_back(ranker->score(context.get(moves[i])),i);
    std::stable_sort(scores.begin(),scores.end());
    std::vector<Move> selected(moves.begin(),moves.begin()+core);
    for(std::size_t i=0;selected.size()<count;++i)selected.push_back(moves[scores[i].second]);
    return selected;
}
} // namespace ps
