#include "../src/csce_campaign_boot.hpp"
#include <cassert>
#include <iostream>

using namespace csce_boot;
int main(){
    const std::string bytes="synthetic_save_payload";
    Plan p{"story_a",7,bytes.size(),checksum(bytes)},decoded;
    assert(decode(encode(p),decoded)&&decoded.campaign=="story_a"&&decoded.revision==7);
    assert(matches(decoded,bytes));
    auto other=bytes;other[0]='X';
    assert(!matches(decoded,other));
    assert(!matches(decoded,bytes+"x"));
    assert(decode("BOOT1 story_b 0 0 0",decoded)&&!matches(decoded,bytes));
    const Plan empty=decoded;
    assert(request_new(empty,true,true,true));
    for(unsigned flags=0;flags<7;++flags)
        assert(!request_new(empty,(flags&1)!=0,(flags&2)!=0,(flags&4)!=0));
    assert(!request_new(p,true,true,true));
    assert(start_action(empty,"1",true)==StartAction::NewHost);
    assert(start_action(empty,"1",false)==StartAction::Refuse);
    assert(start_action(empty,"",false)==StartAction::Manual);
    assert(start_action(empty,"",true)==StartAction::Manual);
    assert(start_action(p,"",true)==StartAction::LoadCheckpoint);
    assert(start_action(p,"",false)==StartAction::LoadCheckpoint);
    assert(start_action(p,"1",true)==StartAction::Refuse);
    assert(start_action(empty,"invalid",true)==StartAction::Refuse);
    assert(start_action(Plan{},"1",true)==StartAction::Refuse);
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
    std::string payload(transfer_chunk*2+37,'\0');
    for(std::size_t i=0;i<payload.size();++i)payload[i]=static_cast<char>(i%256);
    Plan transfer{"story_a",8,payload.size(),checksum(payload)};
    std::string received;
    assert(!append_chunk(transfer,chunk_reply(payload,transfer_chunk),received));
    auto first=chunk_reply(payload,0);
    auto invalid=first;invalid.back()='g';
    assert(!append_chunk(transfer,invalid,received)&&received.empty());
    assert(!append_chunk(transfer,first+"00",received));
    assert(!append_chunk(transfer,first.substr(0,first.size()-2),received));
    assert(append_chunk(transfer,first,received));
    assert(!append_chunk(transfer,first,received)&&received.size()==transfer_chunk);
    assert(append_chunk(transfer,chunk_reply(payload,transfer_chunk),received));
    assert(append_chunk(transfer,chunk_reply(payload,2*transfer_chunk),received));
    assert(received==payload&&matches(transfer,received));
    assert(!append_chunk(transfer,first,received));
    assert(chunk_reply(payload,1)=="ERR campaign_chunk");
    received.back()^=1;assert(!matches(transfer,received));
    // Exercise the configured maximum, including its final exact-size chunk.
    std::string maximum(static_cast<std::size_t>(max_save),'Z'),assembled;
    Plan full{"story_a",9,maximum.size(),checksum(maximum)};
    assembled.reserve(maximum.size());
    for(std::size_t offset=0;offset<maximum.size();offset+=transfer_chunk)
        assert(append_chunk(full,chunk_reply(maximum,offset),assembled));
    assert(matches(full,assembled)&&assembled==maximum);
    assert(chunk_reply(maximum,maximum.size())=="ERR campaign_chunk");
    ++full.size;assert(!full.valid()&&!matches(full,assembled));
    std::cout<<"PASS campaign boot descriptor, chunk assembly and content matching\n";
}
