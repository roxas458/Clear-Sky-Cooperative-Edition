#pragma once
#include <string>

namespace csce_consumers {
// Callers provide resolved absolute alias paths. OpenXRay already folds case
// and uses native separators on Windows; normalize trailing separators too.
inline std::string key(std::string path){
    for(auto& c:path){
        if(c=='\\')c='/';
        else if(c>='A'&&c<='Z')c=static_cast<char>(c-'A'+'a');
    }
    while(path.size()>3&&path.back()=='/')path.pop_back();
    return path;
}
class SaveOwner {
    std::string directory_;
public:
    // A cached name (not a full path) belongs to one save directory.
    // On missing/changed alias, invalidate it even if the new profile
    // contains a save with exactly the same name.
    bool reconcile(const std::string& path,std::string& last){
        const auto next=key(path);
        if(next.empty()||(!last.empty()&&directory_!=next))last.clear();
        directory_=next;
        return !next.empty();
    }
    bool remember(const std::string& path){
        directory_=key(path);
        return !directory_.empty();
    }
    bool matches(const std::string& path)const{
        return !directory_.empty()&&directory_==key(path);
    }
};
class SettingsOwner {
    std::string directory_;
    bool captured_=false;
public:
    // Record the mount that supplied startup settings, once. A later call
    // must not bless a different mount while old settings remain in memory.
    bool capture(const std::string& path){
        if(!captured_){
            directory_=key(path);captured_=true;
        }
        return matches(path);
    }
    bool matches(const std::string& path)const{
        return captured_&&!directory_.empty()&&directory_==key(path);
    }
    bool captured()const{return captured_;}
};
inline bool log_matches(const std::string& directory,const std::string& filename){
    const auto root=key(directory),file=key(filename);
    if(root.empty()||file.size()<=root.size()+1||file.rfind(root+"/",0)!=0)return false;
    return file.find('/',root.size()+1)==std::string::npos;
}
}
