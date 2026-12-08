#pragma once
// Process lifetime transport measurements. No names, addresses or save contents.
#include <atomic>
#include <chrono>
#include <cstdint>
#include <sstream>
#include <string>
namespace csce_scale {
using Clock=std::chrono::steady_clock;
using Counter=std::atomic<uint64_t>;
inline void peak(Counter& counter,uint64_t value){
    auto old=counter.load(std::memory_order_relaxed);
    while(old<value&&!counter.compare_exchange_weak(old,value,std::memory_order_relaxed)){}
}
struct Metrics {
    Counter active{0},peak_active{0},accepted{0},requests{0},received{0},sent{0},
        cache_hits{0},errors{0},send_failures{0},processing_us{0},peak_processing_us{0};
    void opened(){
        accepted.fetch_add(1,std::memory_order_relaxed);
        peak(peak_active,active.fetch_add(1,std::memory_order_relaxed)+1);
    }
    void closed(){active.fetch_sub(1,std::memory_order_relaxed);}
    void request(size_t input,const std::string& reply,uint64_t us){
        requests.fetch_add(1,std::memory_order_relaxed);
        received.fetch_add(input+1,std::memory_order_relaxed);
        if(reply=="NETSAME")cache_hits.fetch_add(1,std::memory_order_relaxed);
        if(reply.rfind("ERR ",0)==0)errors.fetch_add(1,std::memory_order_relaxed);
        processing_us.fetch_add(us,std::memory_order_relaxed);
        peak(peak_processing_us,us);
    }
    void transmit(size_t size,bool ok){
        if(ok)sent.fetch_add(size+1,std::memory_order_relaxed);
        else send_failures.fetch_add(1,std::memory_order_relaxed);
    }
    std::string read(unsigned joined,unsigned slots)const{
        auto value=[](const Counter& c){return c.load(std::memory_order_relaxed);};
        std::ostringstream s;
        s<<"LOADINFO 1 "<<joined<<' '<<slots<<' '<<value(active)<<' '<<value(peak_active)
         <<' '<<value(accepted)<<' '<<value(requests)<<' '<<value(received)<<' '<<value(sent)
         <<' '<<value(cache_hits)<<' '<<value(errors)<<' '<<value(send_failures)
         <<' '<<value(processing_us)<<' '<<value(peak_processing_us);
        return s.str();
    }
};
struct Connection {
    Metrics& metrics;
    explicit Connection(Metrics& m):metrics(m){metrics.opened();}
    ~Connection(){metrics.closed();}
    Connection(const Connection&)=delete;
    Connection& operator=(const Connection&)=delete;
};
}
