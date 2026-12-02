#pragma once
#include <algorithm>
#include <cstddef>
#include <string>
#include <vector>
namespace cst_native {
enum class Page { Home, Create, Continue, Join, Campaigns, Servers };
enum class Action { Create, Continue, Join, Campaign, Name, Address, Slots, BrowseCampaigns, BrowseServers,
    SaveServer, Check, Start, Entry, Previous, Next, Back };
struct Row { Action action; std::size_t index=0; };
constexpr std::size_t page_size=5;
inline bool name_ok(const std::string& s){
    return !s.empty()&&s.size()<=48&&s.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-")==std::string::npos;
}
inline bool campaign_ok(const std::string& s){
    return name_ok(s)&&s.size()<=32&&s.front()!='-'&&s.front()!='_'&&s.find_first_of("ABCDEFGHIJKLMNOPQRSTUVWXYZ")==std::string::npos;
}
inline bool ipv4(const std::string& s){
    if(s.empty()||s.size()>15||s=="0.0.0.0"||s=="255.255.255.255")return false;
    unsigned parts=0;std::size_t at=0;
    while(at<s.size()){
        const auto end=s.find('.',at),n=(end==std::string::npos?s.size():end)-at;
        if(!n||n>3||(n>1&&s[at]=='0'))return false;
        unsigned v=0;
        for(std::size_t i=at;i<at+n;++i){if(s[i]<'0'||s[i]>'9')return false;v=v*10+unsigned(s[i]-'0');}
        if(v>255)return false;
        ++parts;if(end==std::string::npos)return parts==4;
        at=end+1;
    }
    return false;
}
inline std::size_t last_page(std::size_t count){return count?(count-1)/page_size:0;}
inline std::vector<Row> rows(Page page,std::size_t count=0,std::size_t offset=0){
    using A=Action;using P=Page;
    switch(page){
    case P::Home:return {{A::Create},{A::Continue},{A::Join},{A::BrowseServers},{A::Back}};
    case P::Create:return {{A::Campaign},{A::Name},{A::Address},{A::Slots},{A::Check},{A::Start},{A::Back}};
    case P::Continue:return {{A::BrowseCampaigns},{A::Campaign},{A::Address},{A::Check},{A::Start},{A::Back}};
    case P::Join:return {{A::Address},{A::Name},{A::BrowseServers},{A::SaveServer},{A::Check},{A::Start},{A::Back}};
    default:{
        std::vector<Row> r;offset=(std::min)(offset,last_page(count));
        const auto begin=offset*page_size;
        for(std::size_t i=begin;i<count&&i<begin+page_size;++i)r.push_back({A::Entry,i});
        if(offset)r.push_back({A::Previous});
        if(offset<last_page(count))r.push_back({A::Next});
        r.push_back({A::Back});return r;
    }}
}
struct Editor {
    std::size_t cursor=0;bool all=false;
    void begin(const std::string& s){cursor=s.size();all=true;}
    void clear(std::string& s){s.clear();cursor=0;all=false;}
    bool insert(std::string& s,const std::string& input,Action field){
        if(input.empty())return false;
        std::string add=input;
        for(char& c:add){
            if(field==Action::Campaign&&c>='A'&&c<='Z')c=static_cast<char>(c-'A'+'a');
            if(field==Action::Address){if(c!='.'&&(c<'0'||c>'9'))return false;}
            else if(!name_ok(std::string(1,c)))return false;
        }
        const std::size_t limit=field==Action::Address?15:field==Action::Campaign?32:48;
        if((all?0:s.size())+add.size()>limit)return false;
        if(all)clear(s);
        cursor=(std::min)(cursor,s.size());s.insert(cursor,add);cursor+=add.size();return true;
    }
    void backspace(std::string& s){if(all){clear(s);return;}if(cursor){s.erase(cursor-1,1);--cursor;}}
    void remove(std::string& s){if(all){clear(s);return;}if(cursor<s.size())s.erase(cursor,1);}
    void left(){if(cursor)--cursor;all=false;}
    void right(const std::string& s){if(cursor<s.size())++cursor;all=false;}
};
}
