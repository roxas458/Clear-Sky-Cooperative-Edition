// Real locator integration test. Included from LocatorAPI.cpp after its
// normal implementation; never mutates the singleton FS or production aliases.
#if defined(XR_PLATFORM_WINDOWS)
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include "cst_profile_switch.hpp"

namespace {
namespace labfs=std::filesystem;
using cst_profile::Alias;
using cst_profile::Paths;
constexpr const char* lab_aliases[]={"$cst_lab_root$","$cst_lab_saves$","$cst_lab_logs$","$cst_lab_shots$"};
constexpr const char* index_aliases[]={"$cst_lab_index_root$","$cst_lab_index_saves$","$cst_lab_index_logs$","$cst_lab_index_shots$"};
static std::string lab_path(const std::string& path){
    auto value=labfs::path(path).make_preferred();
    return value.string();
}
struct CstLabTree {
    labfs::path root;
    bool owned=false;
    ~CstLabTree(){
        if(!owned)return;
        // Remove only names we created. Never recursively delete an unknown tree.
        std::error_code ec;
        for(const auto* role:{"a","b"}){
            const auto paths=cst_profile::expected((root/role).generic_string());
            for(auto i=paths.size();i>0;--i){
                const auto dir=labfs::path(paths[i-1]);
                for(const auto* marker:{"a.marker","b.marker","fresh.marker"})
                    labfs::remove(dir/marker,ec);
                labfs::remove(dir,ec);
            }
        }
        labfs::remove(root,ec);
    }
};
struct CstLocatorAdapter {
    CLocatorAPI& locator;
    int fail=-1;
    // This locator is private, not FS. Only this stack owns its aliases and
    // file index, and no engine/UI/network subsystem can access them.
    bool quiescent()const{return true;}
    bool owns_both()const{return true;}
    bool supported()const{return true;}
    Paths snapshot()const{
        Paths paths;
        for(std::size_t i=0;i<paths.size();++i){
            string_path resolved{};
            if(!locator.update_path(resolved,lab_aliases[i],"",false))return {};
            paths[i]=cst_profile::folder(resolved);
        }
        return paths;
    }
    bool assign(Alias alias,const std::string& path){
        const auto i=static_cast<std::size_t>(alias);
        const auto native=lab_path(path);
        if(native.empty()||native.size()>200)return false;
        locator.get_path(lab_aliases[i])->_set_root(native.c_str());
        // Inject a partial mutation to exercise the real rollback path.
        return static_cast<int>(i)!=fail;
    }
    bool refresh(){
        for(const auto* alias:lab_aliases){
            const auto* path=locator.get_path(alias)->m_Path;
            locator.rescan_path(path,false);
            // rescan_path returns void. Verify the private index against the
            // actual test directory before allowing the transaction to commit.
            std::string marker;
            for(const auto& entry:labfs::directory_iterator(labfs::path(path))){
                if(entry.is_directory())continue;
                if(!entry.is_regular_file()||!marker.empty())return false;
                marker=entry.path().filename().string();
            }
            FS_FileSet list;
            if(marker.empty()||locator.file_list(list,alias,FS_ListFiles|FS_RootOnly)!=1||
                list.begin()->name!=marker.c_str()||
                !locator.exist(alias,marker.c_str(),FSType::Virtual))return false;
        }
        return true;
    }
    bool restore(const Paths& source){
        const int previous=fail;fail=-1;
        bool ok=true;
        for(std::size_t i=0;i<source.size();++i)
            ok=assign(static_cast<Alias>(i),source[i])&&ok;
        ok=refresh()&&ok;
        fail=previous;return ok;
    }
    bool files(const char* present,const char* absent)const{
        for(const auto* alias:lab_aliases){
            if(!locator.exist(alias,present,FSType::Virtual)||
                locator.exist(alias,absent,FSType::Virtual))return false;
            FS_FileSet list;
            if(locator.file_list(list,alias,FS_ListFiles|FS_RootOnly)!=1||
                list.begin()->name!=present)return false;
        }
        return true;
    }
};
}
#endif

bool CLocatorAPI::cst_profile_alias_lab(){
#if defined(XR_PLATFORM_WINDOWS)
    try{
        CstLabTree tree;
        tree.root=labfs::temp_directory_path()/
            ("cst_vfs_lab_"+std::to_string(GetCurrentProcessId())+"_"+std::to_string(GetTickCount64()));
        const auto root=tree.root.generic_string();
        // Register() in the pinned engine uses string256. Leave headroom for
        // child directories, names and the trailing separator. No lossy ANSI paths.
        if(root.empty()||root.size()>170||root.find_first_not_of(
            "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 _-.:/")!=std::string::npos){
            Msg("[CST] FS lab refused: unsupported temporary path");return false;
        }
        if(!labfs::create_directory(tree.root))return false;
        tree.owned=true;
        const auto a=cst_profile::expected(cst_profile::folder((tree.root/"a").generic_string()));
        const auto b=cst_profile::expected(cst_profile::folder((tree.root/"b").generic_string()));
        for(const auto* paths:{&a,&b}){
            const char* marker=paths==&a?"a.marker":"b.marker";
            for(const auto& path:*paths){
                if(!labfs::create_directories(labfs::path(path)))return false;
                std::ofstream out(labfs::path(path)/marker,std::ios::binary);
                if(!out||!(out<<marker)||!(out.flush()))return false;
            }
        }
        CLocatorAPI locator;
        // Its ordinary _destroy() closes the process log. Release only this
        // private instance's index and paths, using the same ownership rules.
        const auto cleanup=[](CLocatorAPI* probe){
            for(const auto& entry:probe->m_files){auto p=pstr(entry.name);xr_free(p);}
            probe->m_files.clear();
            for(auto& entry:probe->m_paths){auto p=pstr(entry.first);xr_free(p);xr_delete(entry.second);}
            probe->m_paths.clear();
        };
        std::unique_ptr<CLocatorAPI,decltype(cleanup)> guard(&locator,cleanup);
        for(std::size_t i=0;i<a.size();++i){
            locator.append_path(lab_aliases[i],lab_path(a[i]).c_str(),nullptr,false);
            locator.append_path(index_aliases[i],lab_path(b[i]).c_str(),nullptr,false);
        }
        CstLocatorAdapter io{locator};
        if(!cst_profile::valid(io.snapshot(),a)||!io.files("a.marker","b.marker"))return false;
        // The target has already been indexed. Change the physical files so
        // a stale index would expose b.marker instead of fresh.marker.
        for(const auto& path:b)
            labfs::rename(labfs::path(path)/"b.marker",labfs::path(path)/"fresh.marker");
        if(cst_profile::transition(io,a,b)!=cst_profile::Result::Switched||
            !io.files("fresh.marker","b.marker"))return false;
        if(cst_profile::transition(io,b,a)!=cst_profile::Result::Switched||
            !io.files("a.marker","fresh.marker"))return false;
        for(int failure=0;failure<4;++failure){
            io.fail=failure;
            if(cst_profile::transition(io,a,b)!=cst_profile::Result::ApplyFailed||
                !cst_profile::valid(io.snapshot(),a)||!io.files("a.marker","fresh.marker"))return false;
        }
        return true;
    }catch(const std::exception& e){Msg("[CST] FS lab exception: %s",e.what());return false;}
    catch(...){return false;}
#else
    return false;
#endif
}
