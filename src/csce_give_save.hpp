#pragma once
#include "csce_give_delivery.hpp"
#include <array>

namespace csce_delivery {
// This optional footer belongs to the actor's client_data. Native and Lua
// loaders receive exactly the prefix written by their own serializers.
using Footer=std::array<unsigned char,36>;
inline void put_word(Footer& out,unsigned offset,std::uint32_t value){
    for(unsigned i=0;i<4;++i)out[offset+i]=static_cast<unsigned char>(value>>(8*i));
}
inline std::uint32_t get_word(const unsigned char* bytes){
    std::uint32_t value=0;
    for(unsigned i=0;i<4;++i)value|=std::uint32_t(bytes[i])<<(8*i);
    return value;
}
inline std::uint32_t footer_checksum(const unsigned char* data){
    std::uint32_t sum=2166136261u;
    for(unsigned i=0;i<28;++i)sum=(sum^data[i])*16777619u;
    return sum;
}
inline Footer encode_footer(const Cursor& cursor){
    Footer bytes{};
    put_word(bytes,0,0x31564743u);
    put_word(bytes,4,static_cast<std::uint32_t>(cursor.scope));
    put_word(bytes,8,static_cast<std::uint32_t>(cursor.scope>>32));
    put_word(bytes,12,cursor.slot);put_word(bytes,16,cursor.last);
    put_word(bytes,20,cursor.pending);put_word(bytes,24,cursor.object|(cursor.observed?0x80000000u:0u));
    put_word(bytes,28,footer_checksum(bytes.data()));put_word(bytes,32,0x46475343u);
    return bytes;
}
inline std::size_t load_footer(const void* data,std::size_t size,Cursor& cursor){
    cursor={};
    if(!data||size<Footer{}.size())return size;
    const auto offset=size-Footer{}.size();
    const auto* p=static_cast<const unsigned char*>(data)+offset;
    if(get_word(p)!=0x31564743u||get_word(p+32)!=0x46475343u)return size;
    Cursor saved{get_word(p+4)|(Id(get_word(p+8))<<32),get_word(p+12),get_word(p+16),
        get_word(p+20),get_word(p+24)&0x7fffffffu,(get_word(p+24)&0x80000000u)!=0};
    if(get_word(p+28)!=footer_checksum(p)||!saved.scope||!saved.valid()){
        cursor.scope=max_scope+1; // Preserve a damaged receipt across subsequent saves.
    }else cursor=saved;
    return offset;
}
}
