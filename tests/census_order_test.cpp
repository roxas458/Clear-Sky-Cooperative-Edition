#include "csce_census_order.hpp"
#include <iostream>
#include <set>
#define CHECK(x) do{if(!(x)){std::cerr<<"FAIL "<<__LINE__<<": "<<#x<<'\n';return 1;}}while(0)
struct Row {std::string kind,name;unsigned free_movement,id;};
int main(){
    std::vector<Row> rows;
    auto key=[](const Row& r){return r.kind+":"+r.name;};
    auto rank=[](const Row& r){return r.kind=="squad"?0u:r.free_movement?1u:2u;};
    unsigned calls=0;
    auto counted=[&](const Row& r){++calls;return key(r);};
    csce_census_order::sort(rows,counted);CHECK(calls==0&&rows.empty());
    rows.push_back({"npc","one",0,0});
    csce_census_order::sort(rows,counted);CHECK(calls==0&&rows[0].id==0);
    rows.clear();
    for(unsigned i=0;i<4096;++i){
        rows.push_back({i%11==0?"squad":i%3==0?"mutant":"npc",
            "native_identity_"+std::to_string((i*37)%509),i%11!=0&&i%3==0?1u:0u,i});
    }
    auto expected=rows;unsigned baseline=0;
    std::stable_sort(expected.begin(),expected.end(),[&](const Row& a,const Row& b){
        if(rank(a)!=rank(b))return rank(a)<rank(b);
        baseline+=2;return key(a)<key(b);
    });
    csce_census_order::sort(rows,counted);
    CHECK(calls==rows.size());CHECK(rows.size()==expected.size());
    CHECK(baseline>calls);
    std::set<unsigned> ids;
    for(std::size_t i=0;i<rows.size();++i){
        CHECK(rows[i].id==expected[i].id);
        CHECK(ids.insert(rows[i].id).second);
        CHECK(rows[i].name==expected[i].name);
    }
    CHECK(ids.size()==4096);
    // Duplicate keys remain present; stable ordering does not authorize identity.
    std::vector<Row> duplicate={{"npc","same",0,5},{"npc","same",0,2},{"squad","group",0,7}};
    csce_census_order::sort(duplicate,key);
    CHECK(duplicate[0].id==7&&duplicate[1].id==5&&duplicate[2].id==2);
    std::cout<<"PASS census ordering; key calls old="<<baseline<<" new="<<calls<<'\n';
}
