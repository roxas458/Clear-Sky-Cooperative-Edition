#pragma once
#include <string>
#include <stdexcept>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
using Sock = SOCKET;
constexpr Sock invalid = INVALID_SOCKET;
inline void close_sock(Sock s) { closesocket(s); }
#else
#include <sys/socket.h>
#include <netinet/tcp.h>
#include <arpa/inet.h>
#include <unistd.h>
using Sock = int;
constexpr Sock invalid = -1;
inline void close_sock(Sock s) { close(s); }
#endif
struct Net {
    Net() {
#ifdef _WIN32
        WSADATA d{}; if (WSAStartup(MAKEWORD(2,2), &d)) throw std::runtime_error("WSAStartup");
#endif
    }
    ~Net() {
#ifdef _WIN32
        WSACleanup();
#endif
    }
};
struct Socket {
    Sock fd = invalid;
    explicit Socket(Sock s): fd(s) {}
    ~Socket() { if(fd != invalid) close_sock(fd); }
    Socket(const Socket&) = delete;
    Socket& operator=(const Socket&) = delete;
};
inline void low_latency(Sock fd) {
    int yes=1;
    setsockopt(fd,IPPROTO_TCP,TCP_NODELAY,reinterpret_cast<const char*>(&yes),sizeof(yes));
}
inline sockaddr_in endpoint(const std::string& ip, unsigned port) {
    sockaddr_in a{}; a.sin_family=AF_INET; a.sin_port=htons(static_cast<unsigned short>(port));
    if(inet_pton(AF_INET, ip.c_str(), &a.sin_addr)!=1) throw std::runtime_error("Invalid IPv4 address");
    return a;
}
inline bool send_line(Sock s, const std::string& line) {
    std::string out=line+"\n"; size_t sent=0;
    while(sent<out.size()) {
#ifdef _WIN32
        int n=send(s,out.data()+sent,static_cast<int>(out.size()-sent),0);
#else
        auto n=send(s,out.data()+sent,out.size()-sent,MSG_NOSIGNAL);
#endif
        if(n<=0) return false; sent+=static_cast<size_t>(n);
    }
    return true;
}
inline bool read_line(Sock s, std::string& out, size_t limit=4096) {
    out.clear(); char c;
    while(out.size()<limit) {
        if(recv(s,&c,1,0)!=1) return false;
        if(c=='\n') return true;
        if(c!='\r') out+=c;
    }
    return false;
}

class BufferedLineReader {
    char buffer[16384];
    size_t cursor=0,end=0;
public:
    bool read(Sock fd,std::string& line,size_t limit){
        line.clear();size_t raw=0;
        for(;;){
            if(cursor==end){
                int n=recv(fd,buffer,sizeof(buffer),0);
                if(n<=0)return false;
                cursor=0;end=static_cast<size_t>(n);
            }
            size_t stop=cursor;
            while(stop<end&&buffer[stop]!='\n')++stop;
            const size_t count=stop-cursor;
            if(count>=limit-raw)return false;
            raw+=count;
            for(;cursor<stop;++cursor)if(buffer[cursor]!='\r')line+=buffer[cursor];
            if(cursor<end){++cursor;return true;}
        }
    }
};
