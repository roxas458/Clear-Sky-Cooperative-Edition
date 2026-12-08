#pragma once
#include "csce_persistent_world.hpp"
#include <map>
#include <functional>
#include <utility>
namespace csce_save_history {
constexpr unsigned slots=3;
// The old checkpoint.cst is still the authoritative latest save. Archive
// records use the same checksummed disk format. Keep at most three earlier
// complete saves, and never restore one over the latest or a player's file.
class Checkpoint:public csce_persist::Checkpoint {
    csce_persist::Disk* disk=nullptr;
    std::map<uint64_t,std::string,std::greater<uint64_t>> archived;
    static std::string slot(uint64_t revision){
        return "checkpoint_history_"+std::to_string(revision%slots)+".cst";
    }
    static bool decode_record(const std::string& record,uint64_t& rev,std::string& bytes){
        const auto pos=record.find('\n');
        if(pos==std::string::npos||pos>80)return false;
        std::istringstream in(record.substr(0,pos));std::string tag,extra;
        if(!(in>>tag)||tag!="SAVE1"||!csce_stash::read_id(in,rev)||rev==UINT64_MAX||in>>extra)return false;
        bytes=record.substr(pos+1);return csce_checkpoint::header_ok(bytes);
    }
    void prune(){
        // Duplicate latest may remain after a failed commit. Do not list it.
        for(auto it=archived.begin();it!=archived.end();){
            if(it->first>=revision||revision-it->first>slots)it=archived.erase(it);else ++it;
        }
    }
    const std::string* find(uint64_t rev) const{
        if(rev==revision&&!published.empty())return &published;
        auto it=archived.find(rev);return it==archived.end()?nullptr:&it->second;
    }
public:
    void attach(csce_persist::Disk& d){
        disk=&d;csce_persist::Checkpoint::attach(d);archived.clear();
        for(unsigned i=0;i<slots;++i){
            const auto filename="checkpoint_history_"+std::to_string(i)+".cst";
            std::string record,bytes;uint64_t rev=0;
            if(!d.load(filename.c_str(),record))continue;
            if(!decode_record(record,rev,bytes)||rev%slots!=i||published.empty()||rev>revision||
                (rev==revision&&bytes!=published))
                throw std::runtime_error("Invalid checkpoint history record; preserve session for recovery");
            if(rev<revision&&revision-rev<=slots)archived.emplace(rev,std::move(bytes));
        }
    }
    void reset(){
        csce_persist::Checkpoint::reset();
        if(!disk||!disk->enabled)archived.clear();
    }
    std::string process(unsigned id,unsigned host,std::istream& in){
        std::string command,op,extra;std::getline(in,command);
        std::istringstream probe(command);probe>>op;
        if(op=="HISTORY"&&!(probe>>extra)){
            std::ostringstream s;s<<"HISTORY "<<archived.size()+(!published.empty()?1:0);
            if(!published.empty())s<<' '<<revision<<':'<<published.size();
            for(const auto& row:archived)s<<' '<<row.first<<':'<<row.second.size();
            return s.str();
        }
        if(op=="META2"){
            // 0 selects latest; nonzero selects one immutable revision.
            uint64_t rev=0;
            if(!(probe>>rev)||probe>>extra)return "ERR checkpoint_revision";
            if(!rev)rev=revision;
            const auto* bytes=find(rev);
            if(!bytes)return "ERR no_checkpoint";
            return "SAVE2 "+std::to_string(rev)+" "+std::to_string(bytes->size())+" "+
                std::to_string(csce_checkpoint::checksum(*bytes));
        }
        if(op=="GET"){
            uint64_t rev=0;size_t offset=0;
            if(!(probe>>rev>>offset)||probe>>extra)return "ERR checkpoint_changed";
            const auto* bytes=find(rev);
            if(!bytes||offset>=bytes->size())return "ERR checkpoint_changed";
            return "DATA "+csce_checkpoint::encode(*bytes,offset);
        }
        if(op=="COMMIT"&&!(probe>>extra)&&disk&&disk->enabled&&host&&id==host&&
           expected==staged.size()&&csce_checkpoint::header_ok(staged)&&revision!=UINT64_MAX&&!published.empty()){
            if(disk->fault)return "ERR persistence_failed";
            // Archive the last committed save BEFORE replacing the latest.
            // If latest commit fails, it remains readable. At worst the
            // oldest archive slot has been replaced by a duplicate latest.
            const auto name=slot(revision);
            if(!disk->save(name.c_str(),"SAVE1 "+std::to_string(revision)+"\n"+published))
                return "ERR persistence_failed";
            const auto old_rev=revision;
            auto old=published;
            for(auto it=archived.begin();it!=archived.end();){
                if(it->first%slots==old_rev%slots)it=archived.erase(it);else ++it;
            }
            std::istringstream original(command);
            const auto result=csce_persist::Checkpoint::process(id,host,original);
            if(result=="OK COMMIT")archived.emplace(old_rev,std::move(old));
            prune();return result;
        }
        std::istringstream original(command);
        return csce_persist::Checkpoint::process(id,host,original);
    }
};
}
