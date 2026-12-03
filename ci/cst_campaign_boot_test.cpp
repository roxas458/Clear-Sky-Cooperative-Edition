#include "../src/cst_campaign_boot.hpp"
#include <cassert>
#include <iostream>

using namespace cst_boot;
int main(){
    const std::string bytes="synthetic_save_payload";
    Plan p{"story_a",7,bytes.size(),checksum(bytes)},decoded;
    assert(decode(encode(p),decoded)&&decoded.campaign=="story_a"&&decoded.revision==7);
    assert(matches(decoded,bytes));
    auto other=bytes;other[0]='X';
    assert(!matches(decoded,other));
    assert(!matches(decoded,bytes+"x"));
    assert(decode("BOOT1 story_b 0 0 0",decoded)&&!matches(decoded,bytes));
    for(auto line:{"BOOT1 ../story 0 0 0","BOOT1 story_a 0 1 1",
                   "BOOT1 story_a 1 12 1","BOOT1 story_a 1 16777217 1",
                   "BOOT1 story_a 18446744073709551616 30 1",
                   "BOOT1 story_a -1 30 1","BOOT1 story_a 01 30 1",
                   "BOOT1 story_a 1 30 1 extra","BOOT1 story_a 1 30 1\n",
                   "BOOT1  story_a 0 0 0"})
        assert(!decode(line,decoded));
    assert(imported_name("cst_team_17345678"));
    for(auto name:{"cst_team_","cst_team_1.sav","cst_team_../1",
                   "cst_team_1/single/alife/new","CST_Start","quicksave"})
        assert(!imported_name(name));
    std::cout<<"PASS campaign boot descriptor and content matching\n";
}
