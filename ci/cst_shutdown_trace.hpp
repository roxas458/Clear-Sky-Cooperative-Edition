#pragma once
// Independent late-shutdown trace. Do not use FS, Msg, xr_string, SDL,
// shared strings or the engine allocator: those may already be destroyed.
#if defined(_WIN32)
#include <windows.h>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <exception>
namespace cst_shutdown {
inline void write_impl(const char* phase,const char* detail) noexcept {
    wchar_t base[1024]{},path[1280]{};
    const DWORD n=GetModuleFileNameW(nullptr,base,static_cast<DWORD>(_countof(base)));
    if(!n||n>=_countof(base))return;
    auto* slash=std::wcsrchr(base,L'\\');
    if(!slash)return;
    *slash=0;
    // Supported installation: <game root>\bin\xrEngine.exe.
    slash=std::wcsrchr(base,L'\\');
    if(!slash||_wcsicmp(slash+1,L"bin")!=0)return;
    *slash=0;
    if(swprintf_s(path,_countof(path),L"%ls\\cst_profiles",base)<0)return;
    CreateDirectoryW(path,nullptr);
    if(swprintf_s(path,_countof(path),L"%ls\\cst_profiles\\service_logs",base)<0)return;
    CreateDirectoryW(path,nullptr);
    if(swprintf_s(path,_countof(path),L"%ls\\cst_profiles\\service_logs\\cst_shutdown.%lu.log",
        base,static_cast<unsigned long>(GetCurrentProcessId()))<0)return;
    HANDLE file=CreateFileW(path,FILE_APPEND_DATA,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,
        nullptr,OPEN_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(file==INVALID_HANDLE_VALUE)return;
    char line[4608]{};
    const int count=_snprintf_s(line,sizeof(line),_TRUNCATE,"%llu thread=%lu %s%s%.4096s\r\n",
        static_cast<unsigned long long>(GetTickCount64()),
        static_cast<unsigned long>(GetCurrentThreadId()),phase?phase:"?",
        detail?" | ":"",detail?detail:"");
    DWORD written=0;
    const DWORD bytes=static_cast<DWORD>(count<0?strnlen_s(line,sizeof(line)):count);
    if(bytes)WriteFile(file,line,bytes,&written,nullptr);
    FlushFileBuffers(file);
    CloseHandle(file);
}
inline void write(const char* phase,const char* detail=nullptr) noexcept {
    const DWORD error=GetLastError();
    write_impl(phase,detail);
    SetLastError(error);
}
inline void exception(const char* phase) noexcept {
    const auto current=std::current_exception();
    if(!current){write(phase,"no active C++ exception");return;}
    try{std::rethrow_exception(current);}
    catch(const std::exception& e){write(phase,e.what());}
    catch(...){write(phase,"non-std C++ exception");}
}
inline void structured_exception(unsigned long code) noexcept {
    char text[64]{};
    _snprintf_s(text,sizeof(text),_TRUNCATE,"exception code 0x%08lX",code);
    write("UnhandledFilter",text);
}
}
#else
namespace cst_shutdown {
inline void write(const char*,const char* = nullptr) noexcept {}
inline void exception(const char*) noexcept {}
inline void structured_exception(unsigned long) noexcept {}
}
#endif
