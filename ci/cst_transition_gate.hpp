#pragma once
#ifdef _WIN32
#include <windows.h>
#include <string>

namespace cst_transition {
struct Event {
    HANDLE value=nullptr;
    ~Event(){if(value)CloseHandle(value);}
    Event()=default;
    Event(const Event&)=delete;
    Event& operator=(const Event&)=delete;
    bool create(const std::wstring& name){
        value=CreateEventW(nullptr,TRUE,FALSE,name.c_str());
        if(!value)return false;
        if(GetLastError()==ERROR_ALREADY_EXISTS){CloseHandle(value);value=nullptr;return false;}
        return true;
    }
    bool open(const std::wstring& name,DWORD access){
        value=OpenEventW(access,FALSE,name.c_str());return value!=nullptr;
    }
};
inline bool valid_name(const std::wstring& name){
    const std::wstring prefix=L"Local\\CST.Stage.";
    if(name.rfind(prefix,0)!=0||name.size()>96)return false;
    const auto suffix=name.substr(prefix.size());
    const auto dot=suffix.find(L'.');
    return dot!=std::wstring::npos&&dot>0&&dot+1<suffix.size()&&
        suffix.find_first_not_of(L"0123456789.")==std::wstring::npos&&
        suffix.find(L'.',dot+1)==std::wstring::npos;
}
struct Gate {
    std::wstring name;
    Event ready,start,cancel;
    bool released=false;
    bool create(){
        name=L"Local\\CST.Stage."+std::to_wstring(GetCurrentProcessId())+L"."+std::to_wstring(GetTickCount64());
        return ready.create(name+L".ready")&&start.create(name+L".start")&&cancel.create(name+L".cancel");
    }
    bool prepared(HANDLE child,HANDLE parent,DWORD timeout=4000){
        HANDLE handles[]={parent,child,ready.value};
        return WaitForMultipleObjects(3,handles,FALSE,timeout)==WAIT_OBJECT_0+2;
    }
    bool release(){
        if(!SetEvent(start.value))return false;
        released=true;return true;
    }
    ~Gate(){if(!released&&cancel.value)SetEvent(cancel.value);}
};
struct WorkerGate {
    Event ready,start,cancel;
    bool active=false;
    bool open(){
        wchar_t raw[128]={};
        SetLastError(ERROR_SUCCESS);
        const DWORD size=GetEnvironmentVariableW(L"CST_NATIVE_STAGE",raw,128);
        if(!size)return GetLastError()==ERROR_ENVVAR_NOT_FOUND;
        if(size>=128)return false;
        const std::wstring name(raw,size);
        if(!SetEnvironmentVariableW(L"CST_NATIVE_STAGE",nullptr))return false;
        if(!valid_name(name))return false;
        active=ready.open(name+L".ready",EVENT_MODIFY_STATE)&&
            start.open(name+L".start",SYNCHRONIZE)&&cancel.open(name+L".cancel",SYNCHRONIZE);
        return active;
    }
    bool wait(){
        if(!active)return true;
        if(!SetEvent(ready.value))return false;
        HANDLE handles[]={cancel.value,start.value};
        return WaitForMultipleObjects(2,handles,FALSE,45000)==WAIT_OBJECT_0+1;
    }
};
}
#endif
