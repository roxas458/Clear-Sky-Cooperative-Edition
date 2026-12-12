#pragma once
#include <chrono>
#include <cstdint>
#include <limits>
#include <sstream>
#include <string>
#include <map>

namespace csce_dialogue {
using Clock=std::chrono::steady_clock;
constexpr auto lease=std::chrono::seconds(5);
constexpr std::size_t wire_limit=512;
inline bool token(const std::string& s,std::size_t limit=96){
    return !s.empty()&&s.size()<=limit&&s.find_first_not_of(
        "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-.:")==std::string::npos;
}
inline bool number(const std::string& s,std::uint64_t& v){
    v=0;if(s.empty()||s.size()>20)return false;
    for(char c:s){
        if(c<'0'||c>'9')return false;
        unsigned d=unsigned(c-'0');
        if(v>((std::numeric_limits<std::uint64_t>::max)()-d)/10)return false;
        v=v*10+d;
    }
    return true;
}
struct Sample {
    std::uint64_t revision=0;
    bool active=false;
    unsigned npc=0,speaker=0; // 0 none, 1 host actor, 2 NPC
    std::string map="-",dialog="-",phrase="-",choice_dialog="-",choice="-";
    std::string target_name="-",target_section="-"; // only guest interaction requests
    bool valid()const{
        if(!active)return !npc&&!speaker&&map=="-"&&dialog=="-"&&phrase=="-"&&choice_dialog=="-"&&choice=="-"&&target_name=="-"&&target_section=="-";
        if((target_name=="-")!=(target_section=="-")||!token(target_name)||!token(target_section))return false;
        if(target_name!="-"&&(speaker||dialog!="-"||phrase!="-"||choice_dialog!="-"||choice!="-"))return false;
        return revision&&npc<=65535&&speaker<=2&&token(map,64)&&map!="-"&&
            token(dialog)&&token(phrase)&&((speaker==0)==(phrase=="-"))&&
            token(choice_dialog,64)&&token(choice,48)&&((choice_dialog=="-")== (choice=="-"));
    }
};
// Independent visual notification: actual clicked localization key, not
// a remote action or a command to advance the native dialogue graph.
constexpr auto choice_lease=std::chrono::seconds(8);
// Preserve existing localization keys; encode rendered captions containing
// spaces or non-ASCII bytes as bounded literal text. Never interpret a
// literal as a localization key, script, command or printf format.
inline constexpr std::size_t literal_limit=192;
inline bool literal_safe(const std::string& value){
    if(value.empty()||value.size()>literal_limit)return false;
    bool visible=false;
    for(unsigned char c:value){
        if(c<32||c==127)return false;
        if(c!=32)visible=true;
    }
    return visible;
}
inline std::string choice_text_encode(const std::string& value){
    if(value!="-"&&token(value,96))return value;
    if(!literal_safe(value))return {};
    static constexpr char hex[]="0123456789abcdef";
    std::string result="~";result.reserve(1+value.size()*2);
    for(unsigned char c:value){result+=hex[c>>4];result+=hex[c&15];}
    return result;
}
inline bool choice_literal_decode(const std::string& encoded,std::string& output){
    if(encoded.size()<3||encoded.front()!='~'||encoded.size()>1+2*literal_limit||
       (encoded.size()-1)%2)return false;
    const auto digit=[](char c)->int{
        if(c>='0'&&c<='9')return c-'0';
        if(c>='a'&&c<='f')return c-'a'+10;
        return -1;
    };
    std::string value;value.reserve((encoded.size()-1)/2);
    for(std::size_t i=1;i<encoded.size();i+=2){
        const int hi=digit(encoded[i]),lo=digit(encoded[i+1]);
        if(hi<0||lo<0)return false;
        value+=static_cast<char>((hi<<4)|lo);
    }
    if(!literal_safe(value))return false;
    output=std::move(value);return true;
}
inline bool choice_text_valid(const std::string& value){
    if(value!="-"&&token(value,96))return true;
    std::string literal;return choice_literal_decode(value,literal);
}
struct Choice {
    uint64_t serial=0;
    std::string map="-",text="-";
    bool valid()const{
        return serial?token(map,64)&&map!="-"&&choice_text_valid(text):map=="-"&&text=="-";
    }
};
inline std::string choice_fields(const Choice& c){
    return std::to_string(c.serial)+" "+c.map+" "+c.text;
}
inline bool choice_parse(std::istream& in,Choice& out){
    Choice c;std::string serial;
    if(!(in>>serial>>c.map>>c.text)||!number(serial,c.serial)||!(in>>std::ws).eof()||!c.valid())return false;
    out=std::move(c);return true;
}
struct ChoiceView {unsigned sender=0;Choice choice;};
inline std::string choice_encode(const ChoiceView& v){
    return "DIALOGCHOICE1 "+std::to_string(v.sender)+" "+choice_fields(v.choice);
}
inline bool choice_decode(const std::string& line,ChoiceView& out){
    if(line.size()>wire_limit)return false;
    std::istringstream in(line);std::string op,id;uint64_t sender=0;ChoiceView v;
    if(!(in>>op>>id)||op!="DIALOGCHOICE1"||!number(id,sender)||sender>(std::numeric_limits<unsigned>::max)()||
       !choice_parse(in,v.choice)||bool(sender)!=bool(v.choice.serial))return false;
    v.sender=static_cast<unsigned>(sender);out=std::move(v);return true;
}
class ChoiceFeed {
    struct Row{Choice choice;Clock::time_point at;};
    std::map<unsigned,Row> rows_;
    std::map<unsigned,uint64_t> watermarks_;
    unsigned host_=0;
public:
    // Keep per-connection watermarks when an actor unloads and immediately
    // returns to the same map. Only a new click may become visible again.
    void unload(unsigned id,bool host){
        if(host)rows_.clear();else rows_.erase(id);
    }
    void scope(unsigned host){
        if(host_!=host){rows_.clear();watermarks_.clear();host_=host;}
    }
    template<class Connected> void prune(Connected connected){
        for(auto it=watermarks_.begin();it!=watermarks_.end();){
            if(!connected(it->first)){rows_.erase(it->first);it=watermarks_.erase(it);}
            else ++it;
        }
    }
    template<class Live> ChoiceView exchange(unsigned self,const std::string& map,const Choice& c,Live live,Clock::time_point now=Clock::now()){
        for(auto it=rows_.begin();it!=rows_.end();){
            if(!live(it->first,it->second.choice.map)||now<it->second.at||
               now-it->second.at>=choice_lease)it=rows_.erase(it);else ++it;
        }
        if(!self||!live(self,map)||!c.valid())return {};
        if(c.serial&&c.map==map){
            // A map change or expiry clears the visible notification,
            // not the sender's sequence watermark. A delayed retransmission
            // cannot resurrect the previous notification.
            auto& seen=watermarks_[self];
            if(c.serial>seen){seen=c.serial;rows_[self]={c,now};}
        }
        ChoiceView result;Clock::time_point newest{};
        for(const auto& row:rows_){
            if(row.first==self||row.second.choice.map!=map||now<row.second.at||now-row.second.at>=choice_lease)continue;
            if(!result.sender||row.second.at>newest){result={row.first,row.second.choice};newest=row.second.at;}
        }
        return result;
    }
};
struct View {unsigned host=0;Sample talk;};
inline std::string fields(const Sample& s){
    return std::to_string(s.revision)+" "+std::to_string(s.active?1:0)+" "+
        std::to_string(s.npc)+" "+std::to_string(s.speaker)+" "+s.map+" "+s.dialog+" "+s.phrase+" "+s.choice_dialog+" "+s.choice+(s.target_name=="-"?"":" "+s.target_name+" "+s.target_section);
}
inline bool parse(std::istream& in,Sample& out){
    std::string r,a,n,w,extra;Sample s;std::uint64_t active=0,npc=0,speaker=0;
    if(!(in>>r>>a>>n>>w>>s.map>>s.dialog>>s.phrase>>s.choice_dialog>>s.choice)||
       !number(r,s.revision)||!number(a,active)||!number(n,npc)||!number(w,speaker)||
       active>1||npc>65535||speaker>2)return false;
    in>>std::ws;
    if(!in.eof()){
        if(!(in>>s.target_name>>s.target_section)||s.target_name=="-"||s.target_section=="-"||(in>>extra))return false;
    }
    s.active=active!=0;s.npc=static_cast<unsigned>(npc);s.speaker=static_cast<unsigned>(speaker);
    if(!s.valid())return false;
    out=s;return true;
}
inline std::string encode(const View& v){return "DIALOG1 "+std::to_string(v.host)+" "+fields(v.talk);}
inline bool decode(const std::string& line,View& out){
    if(line.size()>wire_limit||line.find_first_of("\r\n")!=std::string::npos)return false;
    std::istringstream in(line);std::string op,h;std::uint64_t host=0;View v;
    if(!(in>>op>>h)||op!="DIALOG1"||!number(h,host)||host>(std::numeric_limits<unsigned>::max)()||
       !parse(in,v.talk)||(!host&&v.talk.revision))return false;
    v.host=static_cast<unsigned>(host);out=v;return true;
}
class Capture {
    Sample sample_;
public:
    bool begin(const std::string& map,unsigned npc){
        Sample s;s.revision=sample_.revision+1;s.active=true;s.map=map;s.npc=npc;
        if(!s.valid())return false;
        sample_=s;return true;
    }
    bool line(unsigned speaker,const std::string& dialog,const std::string& phrase){
        if(!sample_.active||speaker<1||speaker>2||phrase=="-")return false;
        auto s=sample_;++s.revision;s.speaker=speaker;s.dialog=dialog;s.phrase=phrase;
        if(!s.valid())return false;
        sample_=s;return true;
    }
    bool choose(const std::string& dialog,const std::string& choice){
        if(!sample_.active||dialog=="-"||choice=="-")return false;
        auto s=sample_;++s.revision;s.choice_dialog=dialog;s.choice=choice;
        if(!s.valid())return false;
        sample_=s;return true;
    }
    void close(){
        if(!sample_.active)return;
        Sample s;s.revision=sample_.revision+1;sample_=s;
    }
    const Sample& sample()const{return sample_;}
};
// Ephemeral snapshot, scoped to current gameplay host and map. Never replay.
class State {
    View value_;Clock::time_point seen_{};
public:
    bool update(unsigned id,unsigned host,const Sample& s,Clock::time_point now=Clock::now()){
        if(!id||id!=host||!s.valid()||s.target_name!="-")return false;
        if(value_.host==host){
            if(s.revision<value_.talk.revision)return false;
            if(s.revision==value_.talk.revision&&fields(s)!=fields(value_.talk))return false;
        }
        value_={host,s};seen_=now;return true;
    }
    View read(unsigned host,const std::string& map,Clock::time_point now=Clock::now())const{
        if(!host||host!=value_.host||now-seen_>=lease||
           (value_.talk.active&&value_.talk.map!=map))return {};
        return value_;
    }
};

// A separate short guest lease; never forwards dialogue choices or scripts.
// One ordinary NPC interaction at a time per host, with explicit owner,
// revision, map and expiry. Host-local dialogue takes precedence.
class GuestHold {
    unsigned host_=0,owner_=0;
    Sample sample_;
    Clock::time_point seen_{};
public:
    unsigned owner()const{return owner_;}
    void clear(){*this={};}
    bool update(unsigned id,unsigned host,const Sample& s,Clock::time_point now=Clock::now()){
        if(!id||!host||id==host||!s.valid()||(s.active&&s.target_name=="-"))return false;
        if(host_!=host||now-seen_>=lease)clear();
        if(owner_&&owner_!=id&&sample_.active)return false;
        if(owner_==id&&(s.revision<sample_.revision||
            (s.revision==sample_.revision&&fields(s)!=fields(sample_))))return false;
        if(!s.active&&owner_!=id)return true;
        host_=host;owner_=id;sample_=s;seen_=now;return true;
    }
    View read(unsigned host,const std::string& map,Clock::time_point now=Clock::now())const{
        if(!owner_||host!=host_||!sample_.active||sample_.map!=map||now-seen_>=lease)return {};
        return {host_,sample_};
    }
};
}
