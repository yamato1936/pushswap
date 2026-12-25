#pragma once
#include "bridge.hpp"
#include <unordered_set>

namespace ps {
struct CollisionMatch {
    int from=0,to=0;
    std::vector<Op> path;
    int saving() const{return to-from-static_cast<int>(path.size());}
};
struct CollisionResult {
    std::optional<CollisionMatch> best;
    std::size_t nodes=0;
};
struct CollisionEntry {int source;BridgeWord word;};
// Index local balls around multiple ordered trajectory states. A shared
// state gives a bridge. Keep the earliest (index + distance) arrival,
// which maximizes the saving of any later source reaching the same node.
inline CollisionResult collision_search(const std::vector<State>& states,int first,int last,int radius,
        const BridgeKeys& keys,std::size_t cap,BridgeClock::time_point deadline,
        const std::array<Op,11>& order){
    if(first<0||last>=static_cast<int>(states.size())||first>last||radius<0||radius>4||cap<2)
        throw std::runtime_error("invalid collision settings");
    CollisionResult result;
    std::unordered_map<BridgeHash,CollisionEntry,BridgeHasher> index;
    for(int j=first;j<=last&&BridgeClock::now()<deadline&&index.size()<cap;++j){
        BridgeRing ring(states[j],states[j],keys);
        std::unordered_set<BridgeHash,BridgeHasher> local;
        std::vector<BridgeWord> layer{{}};
        auto visit=[&](BridgeHash id,BridgeWord word){
            if(!local.insert(id).second)return false;
            ++result.nodes;
            auto [it,inserted]=index.emplace(id,CollisionEntry{j,word});
            if(!inserted){
                const auto old=it->second;
                int saving=j-old.source-word.length-old.word.length;
                if(saving>0&&(!result.best||saving>result.best->saving())){
                    auto path=old.word.unpack();
                    for(int k=word.length-1;k>=0;--k)path.push_back(inverse(word.at(k)));
                    State check=states[old.source];for(Op o:path)apply(check,o);
                    if(check==states[j])result.best=CollisionMatch{old.source,j,std::move(path)};
                }
                if(j+word.length<old.source+old.word.length)it->second={j,word};
            }
            return true;
        };
        visit(ring.id(),{});
        for(int depth=0;depth<radius&&!layer.empty()&&index.size()<cap;++depth){
            std::vector<BridgeWord> children;
            bool stop=false;
            for(const auto& parent:layer){
                if(index.size()>=cap||BridgeClock::now()>=deadline){stop=true;break;}
                for(int k=0;k<parent.length;++k)ring.step(parent.at(k));
                for(Op o:order){
                    if(!ring.step(o))continue;
                    auto child=parent.append(o);
                    if(visit(ring.id(),child))children.push_back(child);
                    ring.step(inverse(o));
                    if(index.size()>=cap){stop=true;break;}
                }
                for(int k=parent.length-1;k>=0;--k)ring.step(inverse(parent.at(k)));
                if(stop)break;
            }
            layer=std::move(children);
            if(stop)break;
        }
    }
    return result;
}
} // namespace ps
