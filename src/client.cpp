#include "net.hpp"
#include <iostream>
int main(int argc,char** argv) {
    if(argc!=4) { std::cerr<<"Usage: cst_client IP PORT NAME\n"; return 1; }
    try {
        Net net; unsigned port=std::stoul(argv[2]); if(!port||port>65535) throw std::runtime_error("Invalid port");
        Socket sock(socket(AF_INET,SOCK_STREAM,IPPROTO_TCP)); if(sock.fd==invalid) throw std::runtime_error("socket");
        auto addr=endpoint(argv[1],port);
        if(connect(sock.fd,reinterpret_cast<sockaddr*>(&addr),sizeof(addr))!=0) throw std::runtime_error("connect");
        std::string response,line;
        if(!send_line(sock.fd,std::string("JOIN ")+argv[3]) || !read_line(sock.fd,response,32768)) throw std::runtime_error("JOIN failed");
        std::cout<<response<<std::endl; if(response.rfind("OK JOIN ",0)!=0) return 1;
        std::cout<<"Commands: POS marsh 1 2 3 | STATE | DIAG | FLAG intro_done 1 | quit\n";
        while(std::getline(std::cin,line) && line!="quit") {
            if(!send_line(sock.fd,line) || !read_line(sock.fd,response,32768)) throw std::runtime_error("Connection closed");
            std::cout<<response<<std::endl;
        }
    } catch(const std::exception& e) { std::cerr<<e.what()<<'\n'; return 1; }
}
