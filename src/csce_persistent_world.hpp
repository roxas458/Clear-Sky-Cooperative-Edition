#pragma once
// Durable, server-local records. These are not a merged X-Ray save.
// A successful native ticket reply is sent only AFTER its disk record commits.
#include "csce_checkpoint.hpp"
#include "csce_native_stash.hpp"
#include <filesystem>
#include <fstream>
#include <limits>
#include <set>
#include <stdexcept>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <fcntl.h>
#include <sys/file.h>
#include <unistd.h>
#include <cerrno>
#include <cstdio>
#endif
namespace csce_persist {
namespace fs=std::filesystem;
constexpr size_t record_limit=csce_checkpoint::limit+65536;
inline uint64_t checksum(const std::string& data){
    uint64_t h=14695981039346656037ULL;
    for(unsigned char c:data){h^=c;h*=1099511628211ULL;}
    return h;
}
inline std::string envelope(const std::string& payload){
    if(payload.size()>record_limit)throw std::runtime_error("persistent record too large");
    return "CSTP1 "+std::to_string(payload.size())+" "+std::to_string(checksum(payload))+"\n"+payload;
}
inline bool unpack(const std::string& bytes,std::string& output){
    const auto p=bytes.find('\n');
    if(p==std::string::npos||p>100)return false;
    std::istringstream in(bytes.substr(0,p));std::string tag,extra;size_t n;uint64_t sum;
    if(!(in>>tag>>n>>sum)||tag!="CSTP1"||(in>>extra)||n>record_limit||bytes.size()-p-1!=n)return false;
    auto payload=bytes.substr(p+1);
    if(checksum(payload)!=sum)return false;
    output=std::move(payload);return true;
}
class Disk {
    fs::path directory;
#ifdef _WIN32
    HANDLE lock=INVALID_HANDLE_VALUE;
#else
    int lock=-1;
#endif
public:
    bool enabled=false,fault=false;
    Disk()=default;
    Disk(const Disk&)=delete;Disk& operator=(const Disk&)=delete;
    ~Disk(){
#ifdef _WIN32
        if(lock!=INVALID_HANDLE_VALUE)CloseHandle(lock);
#else
        if(lock>=0)close(lock);
#endif
    }
    void open(const fs::path& dir){
        fs::create_directories(dir);directory=fs::absolute(dir);
        const auto path=directory/"session.lock";
#ifdef _WIN32
        lock=CreateFileW(path.c_str(),GENERIC_READ|GENERIC_WRITE,0,nullptr,OPEN_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
        if(lock==INVALID_HANDLE_VALUE)throw std::runtime_error("Persistent session already open or inaccessible");
#else
        lock=::open(path.c_str(),O_RDWR|O_CREAT,0600);
        if(lock<0||flock(lock,LOCK_EX|LOCK_NB)!=0)throw std::runtime_error("Persistent session already open or inaccessible");
#endif
        enabled=true;
    }
    bool load(const char* name,std::string& payload){
        if(!enabled)return false;
        const auto path=directory/name;
        if(!fs::exists(path))return false;
        if(!fs::is_regular_file(path)||fs::file_size(path)>record_limit+128)
            throw std::runtime_error("Invalid persistent record size");
        std::ifstream in(path,std::ios::binary|std::ios::ate);
        const auto n=in.tellg();
        if(n<0||n>std::streamoff(record_limit+128))throw std::runtime_error("Persistent read failed");
        std::string bytes(static_cast<size_t>(n),'\0');in.seekg(0);
        if(!in.read(bytes.data(),static_cast<std::streamsize>(bytes.size()))||!unpack(bytes,payload))
            throw std::runtime_error("Persistent checksum or format failed; preserve files for recovery");
        return true;
    }
    bool save(const char* name,const std::string& payload){
        if(!enabled)return true;
        if(fault)return false;
        try{
            const auto bytes=envelope(payload);
            const auto target=directory/name,tmp=directory/(std::string(name)+".tmp");
#ifdef _WIN32
            HANDLE out=CreateFileW(tmp.c_str(),GENERIC_WRITE,0,nullptr,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
            if(out==INVALID_HANDLE_VALUE)throw std::runtime_error("Persistent open failed");
            DWORD written=0;
            const bool ok=WriteFile(out,bytes.data(),static_cast<DWORD>(bytes.size()),&written,nullptr)&&
                written==bytes.size()&&FlushFileBuffers(out);
            CloseHandle(out);
            if(!ok||!MoveFileExW(tmp.c_str(),target.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))
                throw std::runtime_error("Persistent publish failed");
#else
            int fd=::open(tmp.c_str(),O_WRONLY|O_CREAT|O_TRUNC,0600);
            if(fd<0)throw std::runtime_error("Persistent open failed");
            size_t offset=0;
            while(offset<bytes.size()){
                const auto n=::write(fd,bytes.data()+offset,bytes.size()-offset);
                if(n<0&&errno==EINTR)continue;
                if(n<=0)break;
                offset+=static_cast<size_t>(n);
            }
            const bool ok=offset==bytes.size()&&fsync(fd)==0;
            const bool closed=close(fd)==0;
            if(!ok||!closed||::rename(tmp.c_str(),target.c_str())!=0)
                throw std::runtime_error("Persistent publish failed");
            int dir=::open(directory.c_str(),O_RDONLY|O_DIRECTORY);
            if(dir<0)throw std::runtime_error("Persistent directory open failed");
            const bool synced=fsync(dir)==0;close(dir);
            if(!synced)throw std::runtime_error("Persistent directory sync failed");
#endif
            return true;
        }catch(...){fault=true;return false;}
    }
};
inline std::string stash_bytes(const csce_stash::Ledger& s){
    std::ostringstream out;
    out<<"STASH1 "<<s.next<<' '<<s.revision<<' '<<s.touched<<' '<<s.frozen<<' '<<s.reason<<' '<<s.items.size();
    for(const auto& row:s.items)out<<" I "<<row.first<<' '<<row.second.section;
    out<<' '<<s.pending.size()+s.uncertain.size();
    auto ticket=[&](const csce_stash::Ticket& t){
        out<<" T "<<t.id<<' '<<t.player<<' '<<t.deposit<<' '<<t.item.serial<<' '<<t.item.section;
    };
    for(const auto& row:s.pending)ticket(row.second);
    for(const auto& row:s.uncertain)ticket(row.second);
    return out.str();
}
inline bool stash_parse(const std::string& bytes,csce_stash::Ledger& output){
    if(bytes.size()>65536)return false;
    std::istringstream in(bytes);std::string tag;unsigned touched,frozen,n;
    csce_stash::Ledger s;
    if(!(in>>tag)||tag!="STASH1"||!csce_stash::read_id(in,s.next)||
       !csce_stash::read_id(in,s.revision)||s.revision==UINT64_MAX||
       !(in>>touched>>frozen>>s.reason>>n)||touched>1||frozen>1||n>csce_stash::capacity||
       (!touched&&(frozen||n))||(!frozen&&s.reason!="-")||
       (frozen&&(s.reason.empty()||s.reason=="-"||s.reason.size()>64||
         s.reason.find_first_not_of("abcdefghijklmnopqrstuvwxyz_")!=std::string::npos)))return false;
    s.touched=touched!=0;s.frozen=frozen!=0;
    for(unsigned i=0;i<n;++i){
        csce_stash::Item item;
        if(!(in>>tag)||tag!="I"||!csce_stash::read_id(in,item.serial)||item.serial>s.next||
           !(in>>item.section)||!csce_stash::allowed(item.section)||!s.items.emplace(item.serial,item).second)return false;
    }
    if(!(in>>n)||n>4||(!s.touched&&n))return false;
    std::set<unsigned> players;std::set<uint64_t> serials;
    for(unsigned i=0;i<n;++i){
        csce_stash::Ticket t;unsigned deposit;
        if(!(in>>tag)||tag!="T"||!csce_stash::read_id(in,t.id)||t.id>s.next||
           !(in>>t.player>>deposit)||!t.player||deposit>1||
           !csce_stash::read_id(in,t.item.serial)||t.item.serial>t.id||
           !(in>>t.item.section)||!csce_stash::allowed(t.item.section)||
           s.items.count(t.item.serial)||s.items.count(t.id)||
           !players.insert(t.player).second||!serials.insert(t.item.serial).second||
           (deposit&&t.item.serial!=t.id)||(!deposit&&t.item.serial==t.id))return false;
        t.deposit=deposit!=0;
        if(!s.uncertain.emplace(t.id,t).second)return false;
    }
    if(!csce_stash::end(in))return false;
    // Real inventory and independent save files cannot commit atomically.
    // Even an acknowledged transfer may have been rolled back by a player.
    if(s.touched&&!s.frozen){s.frozen=true;s.reason="restart_verify_saves";++s.revision;}
    output=std::move(s);return true;
}
class Stash : public csce_stash::Ledger {
    Disk* disk=nullptr;
    using Base=csce_stash::Ledger;
    bool commit(Base&& candidate){
        if(disk&&!disk->save("stash.cst",stash_bytes(candidate))){
            Base::freeze("disk_failure");frozen=true;reason="disk_failure";return false;
        }
        static_cast<Base&>(*this)=std::move(candidate);return true;
    }
    template<class Change> std::string change(Change apply){
        if(disk&&disk->fault)return "ERR persistence_failed";
        Base candidate=*this;
        auto reply=apply(candidate);
        if(candidate.revision!=revision&&!commit(std::move(candidate)))return "ERR persistence_failed";
        return reply;
    }
public:
    void attach(Disk& d){
        disk=&d;std::string bytes;
        if(d.load("stash.cst",bytes)){
            Base recovered;
            if(!stash_parse(bytes,recovered))throw std::runtime_error("Invalid persistent stash");
            if(!commit(std::move(recovered)))throw std::runtime_error("Cannot quarantine restored stash");
        }
    }
    std::string begin(unsigned player,bool ready,bool deposit,std::istream& in){
        return change([&](Base& s){return s.begin(player,ready,deposit,in);});
    }
    std::string finish(unsigned player,bool ok,std::istream& in){
        return change([&](Base& s){return s.finish(player,ok,in);});
    }
    std::string view(unsigned player){return change([&](Base& s){return s.view(player);});}
    void scope_changed(){change([](Base& s){s.scope_changed();return std::string{};});}
    void leave(unsigned player){change([&](Base& s){s.leave(player);return std::string{};});}
};
class Checkpoint : public csce_checkpoint::Store {
    Disk* disk=nullptr;
    uint64_t published_sum_=0;
public:
    // The persistent path hashes each committed payload once rather than
    // re-reading the entire save on every character inventory observation.
    uint64_t published_checksum()const{return published_sum_;}
    void attach(Disk& d){
        disk=&d;std::string bytes;
        if(!d.load("checkpoint.cst",bytes))return;
        auto line=bytes.find('\n');if(line==std::string::npos)throw std::runtime_error("Invalid persistent checkpoint");
        std::istringstream in(bytes.substr(0,line));std::string tag,extra;
        if(!(in>>tag)||tag!="SAVE1"||!csce_stash::read_id(in,revision)||revision==UINT64_MAX||(in>>extra))
            throw std::runtime_error("Invalid persistent checkpoint revision");
        published=bytes.substr(line+1);
        if(!csce_checkpoint::header_ok(published))throw std::runtime_error("Invalid persistent checkpoint payload");
        published_sum_=checksum(published);
    }
    void reset(){
        if(!disk||!disk->enabled){csce_checkpoint::Store::reset();published_sum_=0;return;}
        expected=0;staged.clear(); // retain last committed disk checkpoint
    }
    std::string process(unsigned id,unsigned host,std::istream& in){
        if(!disk||!disk->enabled){
            const auto reply=csce_checkpoint::Store::process(id,host,in);
            if(reply=="OK COMMIT")published_sum_=checksum(published);
            return reply;
        }
        std::string command;std::getline(in,command);
        std::istringstream probe(command);std::string op,extra;probe>>op;
        if(op=="COMMIT"&&!(probe>>extra)){
            if(!host||id!=host)return "ERR host_only";
            if(disk->fault)return "ERR persistence_failed";
            if(expected!=staged.size()||!csce_checkpoint::header_ok(staged)||revision==UINT64_MAX)
                return "ERR checkpoint";
            const auto next=revision+1;
            if(!disk->save("checkpoint.cst","SAVE1 "+std::to_string(next)+"\n"+staged))
                return "ERR persistence_failed";
            published.swap(staged);staged.clear();expected=0;revision=next;
            published_sum_=checksum(published);
            return "OK COMMIT";
        }
        if(disk->fault&&op!="META"&&op!="GET")return "ERR persistence_failed";
        std::istringstream original(command);
        return csce_checkpoint::Store::process(id,host,original);
    }
};
}
