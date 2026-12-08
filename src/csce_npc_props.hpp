#ifndef CST_NPC_PROPS_HPP_INCLUDED
#define CST_NPC_PROPS_HPP_INCLUDED
#include <string>
#include <vector>
#include <set>
namespace csce_npc_props {
// Unknown is empty; "-" explicitly means no supported attached props.
// Canonical sorted list, bounded to three locally configured section names.
using Sections=std::vector<std::string>;
inline constexpr unsigned limit=3;
inline bool section_ok(const std::string& s){
    return !s.empty()&&s!="-"&&s.size()<=40&&s.find_first_not_of(
        "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-")==std::string::npos;
}
inline bool decode(const std::string& wire,Sections& out){
    Sections next;
    if(wire=="-"){out.clear();return true;}
    if(wire.empty()||wire.size()>122)return false;
    std::size_t pos=0;
    for(;;){
        const auto end=wire.find(',',pos);
        const auto s=wire.substr(pos,end-pos);
        if(!section_ok(s)||next.size()>=limit||(!next.empty()&&next.back()>=s))return false;
        next.push_back(s);
        if(end==std::string::npos)break;
        pos=end+1;
    }
    out=std::move(next);return true;
}
inline std::string encode(const std::set<std::string>& sections){
    std::string out;unsigned count=0;
    for(const auto& section:sections){
        if(!section_ok(section))continue;
        if(count>=limit)break;
        if(count++)out+=',';
        out+=section;
    }
    return out.empty()?"-":out;
}
inline bool confirmed(const std::string& previous,const std::string& current){
    Sections parsed;
    return previous==current&&decode(current,parsed);
}
}
#endif // CST_NPC_PROPS_HPP_INCLUDED
