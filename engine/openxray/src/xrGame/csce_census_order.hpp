#pragma once
#include <algorithm>
#include <cstddef>
#include <string>
#include <utility>
#include <vector>
namespace csce_census_order {
// Decorate each row once. The comparator never rebuilds an identity string
// or copies the full native profile. Preserve all rows for reconciliation.
template<class Row,class Key>
void sort(std::vector<Row>& rows,Key key){
    if(rows.size()<2)return;
    struct Entry {std::size_t index;unsigned rank;std::string identity;};
    std::vector<Entry> order;order.reserve(rows.size());
    for(std::size_t i=0;i<rows.size();++i){
        const auto& r=rows[i];
        order.push_back({i,r.kind=="squad"?0u:r.free_movement?1u:2u,key(r)});
    }
    std::sort(order.begin(),order.end(),[](const Entry& a,const Entry& b){
        if(a.rank!=b.rank)return a.rank<b.rank;
        if(a.identity!=b.identity)return a.identity<b.identity;
        return a.index<b.index;
    });
    std::vector<Row> sorted;sorted.reserve(rows.size());
    for(const auto& entry:order)sorted.push_back(std::move(rows[entry.index]));
    rows.swap(sorted);
}
}
