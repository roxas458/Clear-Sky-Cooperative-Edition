#include "../src/csce_lobby_table.hpp"
#include <iostream>
int main(){
    using namespace csce_lobby_table;
    csce_pre::View v;v.self=2;v.host=1;v.slots=4;
    v.members={{1,"Host",true,false},{2,"Guest",false,false}};
    if(member(v,0)!=Cells{"Host","Host","Ready",""}||
       member(v,1)!=Cells{"Guest","You","Waiting",""}||
       member(v,2)[0]!="Empty slot"||room_summary(v)!="2/4 | 1/2")return 1;
    v.members[1].ready=true;v.members[1].entered=true;
    if(member(v,1)[2]!="Entering"||ready(v)!=2)return 2;
    csce_native::ServerRow s;s.ip="127.0.0.1";s.campaign="story_01";s.code=0;s.players=2;s.slots=4;s.ms=42;
    if(server(s.ip,&s,false)!=Cells{s.ip,"story_01","2/4","42 ms"})return 3;
    if(server(s.ip,&s,true)[3]!="Checking"||server("1.1.1.1",&s,false)[3]!="Not checked")return 4;
    s.code=8;s.players=4;if(server(s.ip,&s,false)[3]!="Full")return 5;
    s.code=5;s.slots=0;if(server(s.ip,&s,false)[2]!="-"||server(s.ip,&s,false)[3]!="Offline")return 6;
    for(bool servers:{false,true})for(float w:{160.f,320.f,560.f,900.f}){
        const auto l=layout(servers,w,24);
        if(l.count!=(servers?4u:3u)||l.height<24)return 7;
        for(unsigned i=0;i<l.count;++i){
            const auto a=l.cells[i];
            if(a.x<0||a.y<0||a.w<=0||a.x+a.w>w||a.y+a.h>l.height)return 8;
            for(unsigned j=0;j<i;++j){
                const auto b=l.cells[j];
                if(a.x<b.x+b.w&&b.x<a.x+a.w&&a.y<b.y+b.h&&b.y<a.y+a.h)return 9;
            }
        }
    }
    if(layout(true,80,24).count||layout(false,300,0).count)return 10;
    for(std::size_t count=0;count<=8;++count)for(bool flip:{false,true}){
        for(std::size_t visual=0;visual<count;++visual){
            const auto physical=flip?count-1-visual:visual;
            if(insertion_index(physical,count,flip)!=visual)return 11;
        }
        if(insertion_index(count,count,flip)!=count)return 12;
    }
    std::cout<<"PASS lobby table data, adaptive column geometry and native visual row order\n";
}
