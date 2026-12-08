#pragma once
#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace csce_engine_opt {
// Game-thread-only scratch memory. A valid read supplies a terminated
// snapshot; failed reads must be ignored, not interpreted as prior data.
struct Scratch {
    std::vector<char> bytes;
    std::vector<char>& get(std::size_t n){
        if(bytes.size()!=n)bytes.resize(n);
        if(n)bytes[0]=0;
        return bytes;
    }
    void release(){std::vector<char>().swap(bytes);}
};
struct Timings {
    uint64_t calls=0,total_us=0,peak_us=0,last_us=0;
    void record(uint64_t us){
        ++calls;total_us+=us;last_us=us;peak_us=std::max(peak_us,us);
    }
    uint64_t mean()const{return calls?total_us/calls:0;}
};
struct Measure {
    using Clock=std::chrono::steady_clock;
    Timings& target;
    Clock::time_point start=Clock::now();
    explicit Measure(Timings& t):target(t){}
    ~Measure(){target.record(static_cast<uint64_t>(
        std::chrono::duration_cast<std::chrono::microseconds>(Clock::now()-start).count()));}
    Measure(const Measure&)=delete;
    Measure& operator=(const Measure&)=delete;
};
// Preserve insertion order below the cap. On overflow, retain exactly
// the best N rows by the original comparator using O(N) row storage.
template<class T,class Less>
struct BoundedBest {
    std::vector<T>& rows;
    std::size_t limit;
    Less less;
    bool overflow=false;
    BoundedBest(std::vector<T>& r,std::size_t n,Less cmp):rows(r),limit(n),less(cmp){}
    void add(T row){
        if(rows.size()<limit){rows.push_back(std::move(row));return;}
        if(!overflow){overflow=true;std::make_heap(rows.begin(),rows.end(),less);}
        if(!limit||!less(row,rows.front()))return;
        std::pop_heap(rows.begin(),rows.end(),less);
        rows.back()=std::move(row);
        std::push_heap(rows.begin(),rows.end(),less);
    }
    bool finish(){
        if(overflow)std::sort_heap(rows.begin(),rows.end(),less);
        return overflow;
    }
};
// Extract offsets only after the network worker has validated the full
// DYN snapshot. The game-thread reader then needs no second full parse.
struct DynamicAge {
    unsigned host=0,age=0;
    std::size_t prefix=0,suffix=0;
    bool valid=false;
    bool set(const std::string& wire,unsigned h,unsigned a){
        *this={};
        const auto first=wire.find(' ');
        if(first==std::string::npos)return false;
        const auto rev_end=wire.find(' ',first+1);
        if(rev_end==std::string::npos)return false;
        const auto host_end=wire.find(' ',rev_end+1);
        if(host_end==std::string::npos)return false;
        const auto age_end=wire.find(' ',host_end+1);
        if(age_end==std::string::npos)return false;
        if(wire.compare(host_end+1,age_end-host_end-1,std::to_string(a))!=0)return false;
        host=h;age=a;prefix=host_end+1;suffix=age_end;valid=true;return true;
    }
    // Return 0 for an expired/unusable snapshot. Hostless reports retain
    // the original wire bytes, matching the old read implementation.
    bool fresh(const std::string& wire,int64_t elapsed,std::string& out)const{
        if(!valid||elapsed<0||elapsed>1500||suffix>wire.size()||prefix>suffix)return false;
        if(!host){out=wire;return true;}
        if(elapsed+int64_t(age)>4000)return false;
        out.clear();out.reserve(wire.size()+8);
        out.append(wire,0,prefix);out+=std::to_string(age+elapsed);
        out.append(wire,suffix,std::string::npos);return true;
    }
};
}
