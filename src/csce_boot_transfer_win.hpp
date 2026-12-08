#pragma once
#include "csce_campaign_boot.hpp"
#include "csce_checkpoint.hpp"
#include <filesystem>
#include <fstream>
#ifdef _WIN32
#include <windows.h>
namespace csce_boot {
namespace fs=std::filesystem;
struct Temporary {
    fs::path path;
    ~Temporary(){if(!path.empty())DeleteFileW(path.c_str());}
    bool create(const fs::path& directory,const std::string& bytes){
        for(unsigned attempt=0;attempt<8;++attempt){
            auto candidate=directory/("cst_transfer_"+std::to_string(GetCurrentProcessId())+"_"+std::to_string(GetTickCount64())+"_"+std::to_string(attempt)+".tmp");
            HANDLE file=CreateFileW(candidate.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
            if(file==INVALID_HANDLE_VALUE)continue;
            path=candidate;
            DWORD written=0;
            const bool ok=WriteFile(file,bytes.data(),static_cast<DWORD>(bytes.size()),&written,nullptr)&&
                written==bytes.size()&&FlushFileBuffers(file);
            CloseHandle(file);return ok;
        }
        return false;
    }
};
inline bool load_verified(const fs::path& path,const Plan& plan,std::string& bytes){
    const DWORD attr=GetFileAttributesW(path.c_str());
    if(attr==INVALID_FILE_ATTRIBUTES||(attr&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT)))return false;
    std::error_code ec;
    if(fs::file_size(path,ec)!=plan.size||ec||!plan.valid()||!plan.revision)return false;
    std::ifstream in(path,std::ios::binary);
    bytes.resize(static_cast<std::size_t>(plan.size));
    return bool(in.read(bytes.data(),static_cast<std::streamsize>(bytes.size())))&&
        in.peek()==std::char_traits<char>::eof()&&csce_checkpoint::header_ok(bytes)&&matches(plan,bytes);
}
inline bool install(const fs::path& directory,const Plan& plan,const fs::path& source,std::string& name){
    std::string bytes;
    if(!load_verified(source,plan,bytes))return false;
    Temporary temp;
    if(!temp.create(directory,bytes))return false;
    for(unsigned i=0;i<8;++i){
        name="cst_team_"+std::to_string(GetTickCount64())+std::to_string(GetCurrentProcessId())+std::to_string(i);
        if(!imported_name(name))return false;
        if(MoveFileW(temp.path.c_str(),(directory/(name+".sav")).c_str())){
            temp.path.clear();return true;
        }
        if(GetLastError()!=ERROR_ALREADY_EXISTS&&GetLastError()!=ERROR_FILE_EXISTS)return false;
    }
    return false;
}
}
#endif
