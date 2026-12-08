#pragma once
#include <string>
#include <vector>
#include <cstddef>

namespace csce_native_ui {
enum class Page { Session, Team, Campaign, Checkpoint, Network, Supplies, Lobby, Combat, Display, Count };
enum class Key { Toggle, Back, Previous, Next, Enter, Ready, Unready, CampaignGuard };
enum class Action { None, Ready, Unready, Fetch, CampaignGuard, TeamSignal, LobbyReady, LobbyUnready, LobbyStart, LobbyReopen };
enum class Hud { Compact, Full, Hidden };
// Consume the matching hold/release as well as a press. SDL key repeat
// cannot turn one Enter press into a checkpoint confirmation.
struct KeyLatch {
    unsigned consumed=0;
    bool held(int key) const {return key>=0&&key<8&&(consumed&(1u<<key));}
    template<class Handler> bool press(int key,Handler handler){
        if(key<0||key>=8)return false;
        if(held(key))return true;
        if(!handler(key))return false;
        consumed|=1u<<key;return true;
    }
    bool release(int key){
        if(!held(key))return false;
        consumed&=~(1u<<key);return true;
    }
    void reset(){consumed=0;}
};
struct Context {
    bool configured=false, connected=false, loaded=false;
    unsigned self=0, host=0;
    unsigned long long epoch=0;
};
struct Panel {
    bool open=false, confirm=false;
    Page page=Page::Session;
    Hud hud=Hud::Compact;
    unsigned signal=0;
    unsigned confirm_self=0,confirm_host=0;
    unsigned long long confirm_epoch=0;
    void cancel(){confirm=false;confirm_self=confirm_host=0;confirm_epoch=0;}
    void close(){open=false;cancel();}
    bool usable(const Context& c) const {
        return c.configured&&c.connected&&c.loaded&&c.self&&c.host;
    }
    void reconcile(const Context& c){
        if(!usable(c)||c.self!=confirm_self||c.host!=confirm_host||c.epoch!=confirm_epoch)cancel();
    }
    bool key(Key k,const Context& c,Action& action){
        action=Action::None;
        reconcile(c);
        if(k==Key::Toggle){if(open)close();else{open=true;page=Page::Session;cancel();}return true;}
        if(!open)return false;
        if(k==Key::Back){if(confirm)cancel();else close();return true;}
        if(k==Key::Previous||k==Key::Next){
            const int n=static_cast<int>(Page::Count);
            page=static_cast<Page>((static_cast<int>(page)+(k==Key::Next?1:n-1))%n);
            cancel();return true;
        }
        if(k==Key::CampaignGuard){
            if(page==Page::Campaign&&usable(c)&&c.self==c.host)action=Action::CampaignGuard;
            else if(page==Page::Lobby&&usable(c)&&c.self==c.host)action=Action::LobbyReopen;
            return true;
        }
        if(k==Key::Ready||k==Key::Unready){
            if(page==Page::Team&&k==Key::Ready&&usable(c))action=Action::TeamSignal;
            else if(page==Page::Campaign&&usable(c))
                action=k==Key::Ready?Action::Ready:Action::Unready;
            else if(page==Page::Lobby&&usable(c))
                action=k==Key::Ready?Action::LobbyReady:Action::LobbyUnready;
            return true;
        }
        if(k==Key::Enter){
            if(page==Page::Team){signal=(signal+1)%5;}
            else if(page==Page::Display){
                hud=static_cast<Hud>((static_cast<int>(hud)+1)%3);cancel();
            }else if(page==Page::Lobby&&usable(c)&&c.self==c.host){
                action=Action::LobbyStart;cancel();
            }else if(page==Page::Checkpoint&&usable(c)){
                if(confirm){action=Action::Fetch;cancel();}
                else{confirm=true;confirm_self=c.self;confirm_host=c.host;confirm_epoch=c.epoch;}
            }
            return true;
        }
        return false;
    }
};
inline const char* page_name(Page p){
    switch(p){
        case Page::Session:return "SESSION";
        case Page::Team:return "TEAM";
        case Page::Campaign:return "CAMPAIGN";
        case Page::Checkpoint:return "CHECKPOINT";
        case Page::Network:return "NETWORK";
        case Page::Supplies:return "SUPPLIES";
        case Page::Lobby:return "LOBBY";
        case Page::Combat:return "COMBAT";
        case Page::Display:return "DISPLAY";
        default:return "";
    }
}
inline const char* hud_name(Hud h){
    switch(h){case Hud::Compact:return "Compact";case Hud::Full:return "Full diagnostics";default:return "Hidden";}
}
inline std::vector<std::string> tokens(const std::string& line){
    std::vector<std::string> out;
    std::size_t pos=0;
    while(pos<line.size()&&out.size()<16){
        const auto end=line.find(' ',pos);
        auto part=line.substr(pos,end==std::string::npos?end:end-pos);
        if(!part.empty())out.push_back(part.substr(0,100));
        if(end==std::string::npos)break;
        pos=end+1;
    }
    return out;
}
inline std::string safe_text(std::string s){
    if(s.size()>160)s.resize(160);
    for(char& c:s)if(static_cast<unsigned char>(c)<32||static_cast<unsigned char>(c)>126)c='?';
    return s;
}
}
