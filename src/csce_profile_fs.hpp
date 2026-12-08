#pragma once
#include "csce_profile_switch.hpp"
#include <filesystem>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
namespace csce_profile {
namespace fs=std::filesystem;
using NativePaths=std::array<fs::path,count>;
inline bool ordinary_directory(const fs::path& path){
    const DWORD attr=GetFileAttributesW(path.c_str());
    return attr!=INVALID_FILE_ATTRIBUTES&&(attr&FILE_ATTRIBUTE_DIRECTORY)&&
        !(attr&FILE_ATTRIBUTE_REPARSE_POINT);
}
inline bool ordinary_or_missing(const fs::path& path,bool directory){
    const DWORD attr=GetFileAttributesW(path.c_str());
    if(attr==INVALID_FILE_ATTRIBUTES){
        const DWORD error=GetLastError();
        return error==ERROR_FILE_NOT_FOUND||error==ERROR_PATH_NOT_FOUND;
    }
    return !(attr&FILE_ATTRIBUTE_REPARSE_POINT)&&
        bool(attr&FILE_ATTRIBUTE_DIRECTORY)==directory;
}
inline bool preflight_layout(const fs::path& installation,Role r){
    if(r!=Role::LanHost&&r!=Role::LanGuest)return false;
    std::error_code ec;
    const auto root=fs::canonical(installation,ec);
    if(ec||root.empty())return false;
    const auto profiles=root/L"cst_profiles";
    const auto base=profiles/name(r);
    for(const auto& path:{profiles,base,base/L"savedgames",base/L"logs",base/L"screenshots"})
        if(!ordinary_or_missing(path,true))return false;
    for(const auto& path:{base/L"user.ltx",base/L"launch.lock",root/(std::string("cst_")+name(r)+".ltx")})
        if(!ordinary_or_missing(path,false))return false;
    return true;
}
inline bool isolated_directories(const fs::path& installation,Role r,NativePaths& out){
    if(r!=Role::LanHost&&r!=Role::LanGuest)return false;
    std::error_code ec;
    const auto root=fs::canonical(installation,ec);
    if(ec||root.empty())return false;
    const auto profiles=root/L"cst_profiles";
    const auto base=profiles/name(r);
    out={base,base/L"savedgames",base/L"logs",base/L"screenshots"};
    if(!ordinary_directory(profiles))return false;
    for(const auto& path:out)if(!ordinary_directory(path))return false;
    return true;
}
inline bool mounted_matches(const NativePaths& actual,const NativePaths& wanted){
    for(std::size_t i=0;i<count;++i){
        std::error_code ec;
        if(actual[i].empty()||!fs::equivalent(actual[i],wanted[i],ec)||ec)return false;
    }
    return true;
}
}
#endif
