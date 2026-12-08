#pragma once
// Local Windows session control for native-menu managed servers only.
// No network command, no process termination, no PID-based ownership.
#ifdef _WIN32
#include <windows.h>
#include <filesystem>
#include <string>
#include <cstdint>
#include <chrono>
namespace csce_local_service {
// A server must first have hosted gameplay. Never expire a fresh lobby,
// active player, accepted socket, or outstanding handoff reservation.
struct IdleShutdown {
    using Clock=std::chrono::steady_clock;
    static constexpr auto grace=std::chrono::seconds(15);
    bool played=false,waiting=false;
    Clock::time_point since{};
    bool poll(bool playing,bool idle,Clock::time_point now=Clock::now()){
        if(playing)played=true;
        if(!played||playing||!idle){waiting=false;return false;}
        if(!waiting){waiting=true;since=now;return false;}
        return now-since>=grace;
    }
};
struct Handle {
    HANDLE value=nullptr;
    explicit Handle(HANDLE h=nullptr):value(h){}
    ~Handle(){if(value)CloseHandle(value);}
    Handle(const Handle&)=delete;Handle& operator=(const Handle&)=delete;
};
inline std::wstring prefix(const std::filesystem::path& root){
    auto path=std::filesystem::weakly_canonical(root).wstring();
    uint64_t hash=14695981039346656037ull;
    for(auto c:path){
        if(c>=L'A'&&c<=L'Z')c=static_cast<wchar_t>(c-L'A'+L'a');
        if(c==L'/')c=L'\\';
        hash^=static_cast<uint16_t>(c);hash*=1099511628211ull;
    }
    return L"Local\\CST.NativeServer."+std::to_wstring(hash);
}
inline bool managed(){
    wchar_t value[2]={};
    return GetEnvironmentVariableW(L"CST_NATIVE_MANAGED_SERVER",value,2)==1&&value[0]==L'1';
}
struct Control {
    Handle request,accepted,busy;
    bool enabled=false;
    bool start(const std::filesystem::path& root){
        const auto p=prefix(root);
        request.value=CreateEventW(nullptr,FALSE,FALSE,(p+L".request").c_str());
        if(!request.value||GetLastError()==ERROR_ALREADY_EXISTS)return false;
        accepted.value=CreateEventW(nullptr,FALSE,FALSE,(p+L".accepted").c_str());
        if(!accepted.value||GetLastError()==ERROR_ALREADY_EXISTS)return false;
        busy.value=CreateEventW(nullptr,FALSE,FALSE,(p+L".busy").c_str());
        if(!busy.value||GetLastError()==ERROR_ALREADY_EXISTS)return false;
        return enabled=true;
    }
    bool requested()const{return enabled&&WaitForSingleObject(request.value,0)==WAIT_OBJECT_0;}
    void refuse(){SetEvent(busy.value);}
    void approve(){SetEvent(accepted.value);}
};
// Return codes are consumed by the native UI, not sent over TCP.
inline int stop(const std::filesystem::path& root){
    const auto p=prefix(root);
    Handle lock(CreateMutexW(nullptr,FALSE,(p+L".client").c_str()));
    if(!lock.value)return 14;
    const auto got=WaitForSingleObject(lock.value,0);
    if(got!=WAIT_OBJECT_0&&got!=WAIT_ABANDONED)return 12;
    struct Unlock {HANDLE h;~Unlock(){ReleaseMutex(h);}} unlock{lock.value};
    Handle request(OpenEventW(EVENT_MODIFY_STATE,FALSE,(p+L".request").c_str()));
    Handle accepted(OpenEventW(SYNCHRONIZE|EVENT_MODIFY_STATE,FALSE,(p+L".accepted").c_str()));
    Handle busy(OpenEventW(SYNCHRONIZE|EVENT_MODIFY_STATE,FALSE,(p+L".busy").c_str()));
    if(!request.value||!accepted.value||!busy.value)return 13;
    ResetEvent(accepted.value);ResetEvent(busy.value);
    if(!SetEvent(request.value))return 14;
    HANDLE replies[]={accepted.value,busy.value};
    const auto result=WaitForMultipleObjects(2,replies,FALSE,5000);
    if(result==WAIT_OBJECT_0)return 11;
    if(result==WAIT_OBJECT_0+1)return 12;
    ResetEvent(request.value);
    return 14;
}
}
#endif
