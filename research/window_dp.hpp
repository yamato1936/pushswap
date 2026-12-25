#pragma once
#include "macro.hpp"

namespace ps {
// Exact insertion-order DP for a fixed subset and fixed final insertion.
// A remains circularly sorted. B retains its initial circular relative order.
// Once (inserted mask, last rank) is fixed, both tops and all positions are fixed.
inline int circle_distance(int from,int to,int size){
    return to>=from?to-from:size-from+to;
}
struct WindowEdge {
    int a_base=0,b_base=0;
    unsigned a_mask=0,b_mask=0;
};
inline std::vector<int> optimize_window(const State& initial,const std::vector<int>& block){
    const int k=static_cast<int>(block.size());
    if(k<2||k>12)return block;
    const int n=initial.n(),m=static_cast<int>(initial.a.size()),b=static_cast<int>(initial.b.size());
    const unsigned full=(1u<<k)-1u;
    std::vector<int> ap(n+1,0),bp(n,-1);
    for(int x:initial.a)ap[x+1]=1;
    for(int i=0;i<n;++i)ap[i+1]+=ap[i];
    for(int i=0;i<b;++i)bp[initial.b[i]]=i;
    std::vector<WindowEdge> edges((k+1)*k);
    for(int last=0;last<=k;++last){
        int atop=last==k?initial.a.front():block[last];
        int btop=last==k?0:(bp[block[last]]+1)%b;
        for(int j=0;j<k;++j){
            int x=block[j];auto& e=edges[last*k+j];
            int span=circle_distance(atop,x,n);
            e.a_base=ap[x]-ap[atop]+(x<atop?m:0);
            int bs=circle_distance(btop,bp[x],b);e.b_base=bs;
            for(int h=0;h<k;++h){
                if(circle_distance(atop,block[h],n)<span)e.a_mask|=1u<<h;
                if(circle_distance(btop,bp[block[h]],b)<bs)e.b_mask|=1u<<h;
            }
        }
    }
    auto cost=[&](unsigned mask,int last,int j){
        int count=__builtin_popcount(mask);
        const auto& e=edges[last*k+j];
        int i=(e.a_base+__builtin_popcount(mask&e.a_mask))%(m+count);
        int p=e.b_base-__builtin_popcount(mask&e.b_mask);
        return rotation_cost(i,p,m+count,b-count)+1;
    };
    const int inf=std::numeric_limits<int>::max()/4;
    std::vector<int> dp((full+1)*k,inf),prev((full+1)*k,-1);
    // Keep block.back() fixed as the last inserted rank, so the state
    // after this window is identical for all candidate permutations.
    for(int j=0;j<k-1;++j)dp[(1u<<j)*k+j]=cost(0,k,j);
    for(unsigned mask=1;mask<full;++mask){
        if(mask&(1u<<(k-1)))continue;
        for(int last=0;last<k-1;++last){
            int g=dp[mask*k+last];if(g==inf)continue;
            for(int j=0;j<k;++j){
                if(mask&(1u<<j))continue;
                unsigned next=mask|(1u<<j);
                if(j==k-1&&next!=full)continue;
                int cand=g+cost(mask,last,j);
                if(cand<dp[next*k+j]){dp[next*k+j]=cand;prev[next*k+j]=last;}
            }
        }
    }
    std::vector<int> out(k);unsigned mask=full;int last=k-1;
    for(int i=k-1;i>=0;--i){
        if(last<0)return block;
        out[i]=block[last];int parent=prev[mask*k+last];
        mask^=1u<<last;last=parent;
    }
    return out;
}

inline std::vector<int> reorder_window(const Start& start,const std::vector<int>& order,
                                        int from,int length) {
    State s=after_prefix(start,order,from);
    std::vector<int> block(order.begin()+from,order.begin()+from+length);
    auto optimized=optimize_window(s,block);
    auto result=order;
    std::copy(optimized.begin(),optimized.end(),result.begin()+from);
    return result;
}
// Sweep overlapping windows while maintaining the already-fixed prefix.
// The fixed-last invariant means replacing a block never invalidates the
// remaining query sequence or increases its rotation/push cost.
inline std::vector<int> sweep_windows(const Start& start,std::vector<int> order,int length,
                                      Deadline deadline) {
    State s=start.state;
    int from=0,n=static_cast<int>(order.size());
    while(from<n-1&&Clock::now()<deadline){
        int k=std::min(length,n-from);
        std::vector<int> block(order.begin()+from,order.begin()+from+k);
        auto optimized=optimize_window(s,block);
        std::copy(optimized.begin(),optimized.end(),order.begin()+from);
        int stride=std::min(k,std::max(1,length/2));
        for(int i=0;i<stride;++i){
            auto t=targets(s);
            int j=static_cast<int>(std::find(s.b.begin(),s.b.end(),order[from+i])-s.b.begin());
            apply_move(s,move_at(s,t,j));
        }
        from+=stride;
    }
    return order;
}
} // namespace ps
