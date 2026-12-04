#pragma once
#include <string>
#include <cmath>
namespace cst_rest_animation {
inline bool allowed(const std::string& name){
    if(name.empty()||name.size()>64)return false;
    for(char c:name)if(!((c>='a'&&c<='z')||(c>='0'&&c<='9')||c=='_'))return false;
    const auto part=[&](const std::string& token){
        std::size_t i=0;
        while((i=name.find(token,i))!=std::string::npos){
            const auto end=i+token.size();
            if((i==0||name[i-1]=='_')&&(end==name.size()||name[end]=='_'||(name[end]>='0'&&name[end]<='9')))return true;
            ++i;
        }
        return false;
    };
    if(part("attack")||part("reload")||part("fire")||part("death")||part("dead")||
       part("walk")||part("run")||part("jump")||part("damage")||part("turn")||
       part("begin")||part("end")||part("start")||part("stop"))return false;
    return part("sit")||part("sitting")||part("sleep")||part("sleeping")||part("rest")||
           part("campfire")||part("idle");
}
inline bool stationary(float speed){return std::isfinite(speed)&&speed>=0&&speed<.1f;}
inline bool confirmed(const std::string& previous,const std::string& current){
    return previous==current&&allowed(current);
}
}
