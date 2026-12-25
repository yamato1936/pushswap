#pragma once
#include "genome.hpp"

namespace ps {
// Original A slots 0..n-1; returned slots n..2n-1.
// Every moved rank has exactly one PB (x) and one later PA (n+x).
// A circle is a merge of the original and final circular orders.
struct Wave {
    std::vector<int> events, a_circle, b_circle;
};
inline bool cyclic_equal(std::vector<int> a,std::vector<int> b){
    if(a.size()!=b.size())return false;
    canonical_cycle(a);canonical_cycle(b);return a==b;
}
inline bool wave_valid(const State& initial,const Wave& w){
    int n=initial.n(),r=static_cast<int>(w.b_circle.size());
    if(!initial.b.empty()||r<1||r>=n||w.events.size()!=2u*r||w.a_circle.size()!=static_cast<std::size_t>(n+r))return false;
    std::vector<int> moved(n,0),seen(2*n,0);
    for(int x:w.b_circle){if(x<0||x>=n||moved[x])return false;moved[x]=1;}
    for(int x:w.events){
        if(x<0||x>=2*n||!moved[x%n]||seen[x]||(x>=n&&!seen[x-n]))return false;
        seen[x]=1;
    }
    std::fill(seen.begin(),seen.end(),0);
    std::vector<int> original,final;
    for(int x:w.a_circle){
        if(x<0||x>=2*n||seen[x]||(x>=n&&!moved[x-n]))return false;
        seen[x]=1;
        if(x<n)original.push_back(x);
        if(x>=n||!moved[x])final.push_back(x%n);
    }
    return cyclic_equal(original,initial.a)&&final.size()==initial.a.size()&&descents(final,true)==0;
}
inline void wave_orders(const Wave& w,int n,std::vector<int>& p,std::vector<int>& q){
    p.clear();q.clear();
    for(int x:w.events)(x<n?p:q).push_back(x%n);
}
inline Wave make_wave(const State& initial,const Genome& g,std::mt19937& rng){
    if(!genome_valid(initial,g))throw std::runtime_error("invalid seed genome");
    int n=initial.n();std::vector<bool> removed(n,false);
    for(int x:g.push)removed[x]=true;
    Wave w;w.b_circle=g.cycle;w.events=g.push;
    for(int x:g.query)w.events.push_back(n+x);
    int start=0;while(removed[initial.a[start]])++start;
    int i=start;
    do{
        int x=initial.a[i];w.a_circle.push_back(x);
        std::vector<int> out,in;
        i=(i+1)%n;
        while(removed[initial.a[i]]){out.push_back(initial.a[i]);i=(i+1)%n;}
        int next=initial.a[i];
        for(int z=(x+1)%n;z!=next;z=(z+1)%n)in.push_back(n+z);
        std::size_t a=0,b=0;
        while(a<out.size()||b<in.size()){
            if(b==in.size()||(a<out.size()&&rng()%((out.size()-a)+(in.size()-b))<out.size()-a))w.a_circle.push_back(out[a++]);
            else w.a_circle.push_back(in[b++]);
        }
    }while(i!=start);
    if(!wave_valid(initial,w))throw std::runtime_error("wave construction failed");
    return w;
}
struct WaveLayout {
    std::vector<int> ap,bp;
    int n,r,l;
    WaveLayout(const State& initial,const Wave& w):ap(2*initial.n(),-1),bp(initial.n(),-1),
      n(initial.n()),r(static_cast<int>(w.b_circle.size())),l(static_cast<int>(w.a_circle.size())){
        for(int i=0;i<l;++i)ap[w.a_circle[i]]=i;
        for(int i=0;i<r;++i)bp[w.b_circle[i]]=i;
    }
    int a_slot(int x) const{return bp[x]<0?ap[x]:ap[n+x];}
};
inline std::size_t wave_cost(const State& initial,const Wave& w,std::vector<Op>* ops=nullptr){
    if(!wave_valid(initial,w))return std::numeric_limits<std::size_t>::max();
    WaveLayout z(initial,w);Fenwick a(z.l),b(z.r);
    for(int x:initial.a)a.add(z.ap[x],1);
    int atop=z.ap[initial.a.front()],btop=0,m=z.n,k=0;
    std::size_t cost=0;
    if(ops)ops->clear();
    for(int e:w.events){
        bool pb=e<z.n;int x=e%z.n,p=z.ap[e],q=z.bp[x];
        int i=a.circular(atop,p,m)%m,j=k?b.circular(btop,q,k)%k:0;
        cost+=rotation_cost(i,j,m,k)+1;
        if(ops){auto path=rotation_path(i,j,m,k);ops->insert(ops->end(),path.begin(),path.end());ops->push_back(pb?PB:PA);}
        if(pb){a.add(p,-1);b.add(q,1);atop=(p+1)%z.l;btop=q;--m;++k;}
        else{a.add(p,1);b.add(q,-1);atop=p;btop=(q+1)%z.r;++m;--k;}
    }
    int i=a.circular(atop,z.a_slot(0),m)%m;
    cost+=std::min(i,m-i);
    if(ops){auto path=rotation_path(i,0,m,0);ops->insert(ops->end(),path.begin(),path.end());}
    return cost;
}
inline std::vector<Op> decode_wave(const State& initial,const Wave& w){
    std::vector<Op> ops;auto c=wave_cost(initial,w,&ops);
    if(c!=ops.size()||!valid(initial,ops))throw std::runtime_error("wave reconstruction mismatch");
    return ops;
}
// Recover static circles by inserting each new slot before its currently
// active successor. Inactive slots remain in the reference circle.
inline std::optional<Wave> extract_wave(const State& initial,const std::vector<Op>& ops){
    int n=initial.n();State s=initial;
    Wave w{{},initial.a,{}};std::vector<bool> moved(n,false);
    auto insert_before=[](std::vector<int>& v,int before,int x){
        auto it=std::find(v.begin(),v.end(),before);
        if(it==v.end())return false;
        v.insert(it,x);return true;
    };
    for(Op o:ops){
        if(((o==SA||o==SS)&&s.a.size()>2)||((o==SB||o==SS)&&s.b.size()>2))return std::nullopt;
        if(o==PB&&!s.a.empty()){
            int x=s.a.front();
            if(x>=n||moved[x])return std::nullopt;
            moved[x]=true;w.events.push_back(x);
            if(s.b.empty())w.b_circle.push_back(x);
            else if(!insert_before(w.b_circle,s.b.front(),x))return std::nullopt;
            apply(s,o);
        }else if(o==PA&&!s.b.empty()){
            int x=s.b.front();
            if(s.a.empty()||x>=n||!insert_before(w.a_circle,s.a.front(),n+x))return std::nullopt;
            w.events.push_back(n+x);apply(s,o);s.a.front()=n+x;
        }else apply(s,o);
    }
    canonical_cycle(w.a_circle);canonical_cycle(w.b_circle);
    for(int& x:s.a)x%=n;
    if(!s.goal()||!wave_valid(initial,w))return std::nullopt;
    auto c=wave_cost(initial,w);
    if(c>ops.size())return std::nullopt;
    return w;
}
// Exact interleaving DP for fixed P,Q and both reference circles.
// In grid cell (i,j) the active slots are determined by prefix sets.
// The last event type determines both stack tops, so 2 states suffice.
inline std::size_t schedule_dp(const State& initial,Wave& w){
    if(!wave_valid(initial,w))return std::numeric_limits<std::size_t>::max();
    WaveLayout z(initial,w);std::vector<int> p,q;wave_orders(w,z.n,p,q);
    int r=z.r,side=r+1;std::vector<int> pushed(z.n,-1);
    for(int i=0;i<r;++i)pushed[p[i]]=i;
    const int inf=std::numeric_limits<int>::max()/4;
    const std::size_t cells=static_cast<std::size_t>(side)*side*2;
    std::vector<int> dp(cells,inf);
    std::vector<signed char> parent(cells,-1);
    auto at=[&](int i,int j,int last){return (static_cast<std::size_t>(i)*side+j)*2+last;};
    dp[at(0,0,0)]=0;
    Fenwick base_a(z.l),base_b(r);
    for(int x:initial.a)base_a.add(z.ap[x],1);
    for(int i=0;i<=r;++i){
        if(i){base_a.add(z.ap[p[i-1]],-1);base_b.add(z.bp[p[i-1]],1);}
        auto a=base_a,b=base_b;
        for(int j=0;j<=i;++j){
            if(j){
                if(pushed[q[j-1]]>=i)break;
                a.add(z.ap[z.n+q[j-1]],1);b.add(z.bp[q[j-1]],-1);
            }
            int m=z.n-i+j,k=i-j;
            for(int last=0;last<2;++last){
                int g=dp[at(i,j,last)];if(g==inf)continue;
                int atop=z.ap[initial.a.front()],btop=0;
                if(last){atop=z.ap[z.n+q[j-1]];btop=(z.bp[q[j-1]]+1)%r;}
                else if(i){atop=(z.ap[p[i-1]]+1)%z.l;btop=z.bp[p[i-1]];}
                auto relax=[&](int ni,int nj,int type,int x){
                    int ap=z.ap[type?z.n+x:x],bp=z.bp[x];
                    int ai=a.circular(atop,ap,m)%m,bi=k?b.circular(btop,bp,k)%k:0;
                    int cost=g+rotation_cost(ai,bi,m,k)+1;
                    auto idx=at(ni,nj,type);
                    if(cost<dp[idx]){dp[idx]=cost;parent[idx]=static_cast<signed char>(last);}
                };
                if(i<r)relax(i+1,j,0,p[i]);
                if(j<r&&pushed[q[j]]<i)relax(i,j+1,1,q[j]);
            }
        }
    }
    if(dp[at(r,r,1)]==inf)throw std::runtime_error("schedule DP unreachable");
    int i=r,j=r,last=1;std::vector<int> events;
    events.reserve(2*r);
    while(i||j){
        int prev=parent[at(i,j,last)];if(prev<0)throw std::runtime_error("schedule DP parent missing");
        if(last)events.push_back(z.n+q[--j]);else events.push_back(p[--i]);
        last=prev;
    }
    std::reverse(events.begin(),events.end());w.events=std::move(events);
    auto cost=static_cast<std::size_t>(dp[at(r,r,1)]+std::min(q.back(),z.n-q.back()));
    if(wave_cost(initial,w)!=cost)throw std::runtime_error("schedule DP cost mismatch");
    return cost;
}
// Exact local event-order DP. The active sets depend only on the
// executed subset, and the physical tops depend only on the last event.
// The last event of the window is fixed to preserve the entire suffix.
inline void polish_wave_window(const State& initial,Wave& w,int from,int length){
    int n=initial.n(),limit=static_cast<int>(w.events.size());
    int k=std::min(length,limit-from);
    if(from<0||k<2||k>12)return;
    WaveLayout z(initial,w);Fenwick a(z.l),b(z.r);
    for(int x:initial.a)a.add(z.ap[x],1);
    int atop=z.ap[initial.a.front()],btop=0,m=n,bcount=0;
    for(int i=0;i<from;++i){
        int e=w.events[i],q=z.bp[e%n],p=z.ap[e];
        if(e<n){a.add(p,-1);b.add(q,1);atop=(p+1)%z.l;btop=q;--m;++bcount;}
        else{a.add(p,1);b.add(q,-1);atop=p;btop=(q+1)%z.r;++m;--bcount;}
    }
    std::vector<int> block(w.events.begin()+from,w.events.begin()+from+k);
    unsigned pbmask=0,full=(1u<<k)-1u;
    std::vector<unsigned> deps(k,0);
    for(int i=0;i<k;++i){
        if(block[i]<n)pbmask|=1u<<i;
        else for(int j=0;j<k;++j)if(block[j]==block[i]-n)deps[i]|=1u<<j;
    }
    struct Edge {int ac,bc;unsigned am,bm;};
    std::vector<Edge> edges((k+1)*k);
    auto contains=[](int from,int to,int x){return from<=to?from<=x&&x<to:x>=from||x<to;};
    for(int last=0;last<=k;++last){
        int ap=atop,bp=btop;
        if(last<k){
            int e=block[last],q=z.bp[e%n],p=z.ap[e];
            ap=e<n?(p+1)%z.l:p;bp=e<n?q:(q+1)%z.r;
        }
        for(int j=0;j<k;++j){
            int aq=z.ap[block[j]],bq=z.bp[block[j]%n];
            Edge edge{a.circular(ap,aq,m),b.circular(bp,bq,bcount),0,0};
            for(int h=0;h<k;++h){
                if(contains(ap,aq,z.ap[block[h]]))edge.am|=1u<<h;
                if(contains(bp,bq,z.bp[block[h]%n]))edge.bm|=1u<<h;
            }
            edges[last*k+j]=edge;
        }
    }
    auto cost=[&](unsigned mask,int last,int j){
        const auto& e=edges[last*k+j];
        int pushes=__builtin_popcount(mask&pbmask),returns=__builtin_popcount(mask&~pbmask);
        int mm=m-pushes+returns,bb=bcount+pushes-returns;
        int ai=e.ac+__builtin_popcount(mask&e.am&~pbmask)-__builtin_popcount(mask&e.am&pbmask);
        int bi=e.bc+__builtin_popcount(mask&e.bm&pbmask)-__builtin_popcount(mask&e.bm&~pbmask);
        return rotation_cost(ai%mm,bb?bi%bb:0,mm,bb)+1;
    };
    const int inf=std::numeric_limits<int>::max()/4;
    std::vector<int> dp((full+1)*k,inf),prev((full+1)*k,-1);
    for(int j=0;j<k-1;++j)if(!deps[j])dp[(1u<<j)*k+j]=cost(0,k,j);
    for(unsigned mask=1;mask<full;++mask){
        if(mask&(1u<<(k-1)))continue;
        for(int last=0;last<k-1;++last){
            int v=dp[mask*k+last];if(v==inf)continue;
            for(int j=0;j<k;++j){
                if((mask&(1u<<j))||(deps[j]&~mask))continue;
                unsigned next=mask|(1u<<j);
                if(j==k-1&&next!=full)continue;
                int c=v+cost(mask,last,j);
                if(c<dp[next*k+j]){dp[next*k+j]=c;prev[next*k+j]=last;}
            }
        }
    }
    if(dp[full*k+k-1]==inf)throw std::runtime_error("wave window unreachable");
    std::vector<int> out(k);unsigned mask=full;int last=k-1;
    for(int i=k-1;i>=0;--i){
        out[i]=block[last];int parent=prev[mask*k+last];
        mask^=1u<<last;last=parent;
    }
    std::copy(out.begin(),out.end(),w.events.begin()+from);
}
inline int wave_runs(const Wave& w,int n){
    int runs=0,prev=-1;
    for(int e:w.events){int t=e>=n;if(t!=prev)++runs;prev=t;}
    return runs;
}
inline void wave_merge_mutation(Wave& w,int n,std::mt19937& rng){
    std::vector<bool> removed(n,false);for(int x:w.b_circle)removed[x]=true;
    int l=static_cast<int>(w.a_circle.size());
    for(int trial=0;trial<12;++trial){
        int i=rng()%l,j=(i+1)%l,x=w.a_circle[i],y=w.a_circle[j];
        if((x<n)==(y<n))continue;
        if(!removed[x<n?x:y])continue;
        std::swap(w.a_circle[i],w.a_circle[j]);return;
    }
}
inline void wave_event_mutation(Wave& w,int n,std::mt19937& rng){
    if(rng()%3==0){
        // Explicitly advance a PA or postpone a PB within its lifetime.
        int i=rng()%w.events.size(),e=w.events[i];
        int mate=e<n?e+n:e-n;
        int j=static_cast<int>(std::find(w.events.begin(),w.events.end(),mate)-w.events.begin());
        int lo=std::min(i,j),hi=std::max(i,j);
        if(hi-lo<=1)return;
        int target=e<n?lo+static_cast<int>(rng()%(hi-lo)):lo+1+static_cast<int>(rng()%(hi-lo));
        w.events.erase(w.events.begin()+i);w.events.insert(w.events.begin()+target,e);
    }else shuffle_mutation(w.events,rng);
}
} // namespace ps
