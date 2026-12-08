#pragma once
// Explicit endpoint queries only; no subnet sweep, public registry or automatic JOIN.
// Include Winsock2 before Windows.h in the caller.
#include "csce_server_browser.hpp"
#include <winsock2.h>
#include <ws2tcpip.h>
#include <chrono>
#include <vector>
namespace csce_browser {
struct Result {
    std::string ip;
    Info info;
    bool reachable=false,connected=false;
    JoinState state()const{return assess(csce_coop_menu::ipv4(ip),connected,reachable,info);}
    unsigned ms=0;
    std::chrono::steady_clock::time_point checked{};
};
struct Socket {
    SOCKET value=INVALID_SOCKET;
    ~Socket(){if(value!=INVALID_SOCKET)closesocket(value);}
};
inline bool ready(SOCKET s,bool write,int ms){
    fd_set set;FD_ZERO(&set);FD_SET(s,&set);
    timeval tv{ms/1000,(ms%1000)*1000};
    return select(0,write?nullptr:&set,write?&set:nullptr,nullptr,&tv)==1;
}
inline Result query(const std::string& ip){
    Result r;r.ip=ip;
    if(!csce_coop_menu::ipv4(ip))return r;
    WSADATA data{};if(WSAStartup(MAKEWORD(2,2),&data))return r;
    struct Cleanup{~Cleanup(){WSACleanup();}} cleanup;
    Socket sock;sock.value=socket(AF_INET,SOCK_STREAM,IPPROTO_TCP);
    if(sock.value==INVALID_SOCKET)return r;
    sockaddr_in dest{};dest.sin_family=AF_INET;dest.sin_port=htons(27040);
    if(InetPtonA(AF_INET,ip.c_str(),&dest.sin_addr)!=1)return r;
    u_long nonblocking=1;
    if(ioctlsocket(sock.value,FIONBIO,&nonblocking))return r;
    const auto start=std::chrono::steady_clock::now(),deadline=start+std::chrono::milliseconds(850);
    auto remaining=[&](){auto ms=std::chrono::duration_cast<std::chrono::milliseconds>(deadline-std::chrono::steady_clock::now()).count();return ms>0?static_cast<int>(ms):0;};
    if(connect(sock.value,reinterpret_cast<sockaddr*>(&dest),sizeof(dest))==SOCKET_ERROR){
        if(WSAGetLastError()!=WSAEWOULDBLOCK||!ready(sock.value,true,remaining()))return r;
        int error=0,len=sizeof(error);
        if(getsockopt(sock.value,SOL_SOCKET,SO_ERROR,reinterpret_cast<char*>(&error),&len)||error)return r;
    }
    r.connected=true;
    const std::string request="SERVERINFO 1\n";
    size_t sent=0;
    while(sent<request.size()){
        if(!remaining()||!ready(sock.value,true,remaining()))return r;
        const int n=send(sock.value,request.data()+sent,static_cast<int>(request.size()-sent),0);
        if(n<=0)return r;sent+=n;
    }
    std::string reply;
    while(remaining()&&ready(sock.value,false,remaining())){
        char bytes[128];const int n=recv(sock.value,bytes,sizeof(bytes),0);
        if(n<=0)return r;
        for(int i=0;i<n;++i){
            if(bytes[i]=='\n'){
                if(i!=n-1)return r;
                if(!reply.empty()&&reply.back()=='\r')reply.pop_back();
                r.reachable=decode(reply,r.info);
                if(r.reachable){
                    r.checked=std::chrono::steady_clock::now();
                    r.ms=static_cast<unsigned>(std::chrono::duration_cast<std::chrono::milliseconds>(r.checked-start).count());
                }
                return r;
            }
            if(reply.size()>=max_reply)return r;
            reply+=bytes[i];
        }
    }
    return r;
}
}
