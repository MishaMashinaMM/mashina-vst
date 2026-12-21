/* SPDX-License-Identifier: GPL-3.0-only
 * Bounded binary VST2 chunk: RLE of the firmware record with checksum.
 * Repeat packets encode 3..128 identical bytes; literal packets 1..128.
 * No platform-dependent structs, pointers, or library dependencies. */
#pragma once
#include "state_format.h"
#include <vector>
#include <cstddef>
#include <cstring>

namespace MashinaState {
constexpr uint32_t Magic=0x5453564du; // MVST
constexpr uint32_t Version=1, Header=36;
constexpr uint32_t MaxPacket=MASHINA_STATE_MAX+(MASHINA_STATE_MAX+127u)/128u+Header;
struct Params {uint32_t slot=33,rate=0,loadedSlot=33,loadedRate=0;};
inline bool valid(const Params& p) {
    return p.slot>=33 && p.slot<=128 && p.rate<=2 &&
           p.loadedSlot>=33 && p.loadedSlot<=128 && p.loadedRate<=2;
}
inline uint32_t crc(uint32_t c,const uint8_t* p,size_t n) {
    for(size_t i=0;i<n;i++) {
        c^=p[i];
        for(unsigned bit=0;bit<8;bit++)c=(c>>1)^((0u-(c&1u))&0xedb88320u);
    }
    return c;
}
inline uint32_t checksum(const uint8_t* p,size_t n) {
    return ~crc(crc(0xffffffffu,p,32),p+Header,n-Header);
}
inline unsigned run(const uint8_t* p,size_t n) {
    unsigned k=1;while(k<n && k<128 && p[k]==p[0])++k;return k;
}
inline bool pack(const uint8_t* raw,size_t n,const Params& p,std::vector<uint8_t>& out) {
    if(!raw || n<MASHINA_INNER_HEADER || n>MASHINA_STATE_MAX || !valid(p))return false;
    out.assign(Header,0);out.reserve(n+(n+127)/128+Header);
    size_t i=0;
    while(i<n) {
        unsigned r=run(raw+i,n-i);
        if(r>=3) {out.push_back(uint8_t(0x80u|(r-1)));out.push_back(raw[i]);i+=r;}
        else {
            size_t begin=i;++i;
            while(i<n && i-begin<128 && run(raw+i,n-i)<3)++i;
            out.push_back(uint8_t(i-begin-1));out.insert(out.end(),raw+begin,raw+i);
        }
    }
    mashina_write32(out.data(),Magic);mashina_write32(out.data()+4,Version);
    mashina_write32(out.data()+8,uint32_t(n));mashina_write32(out.data()+12,uint32_t(out.size()-Header));
    mashina_write32(out.data()+16,p.slot);mashina_write32(out.data()+20,p.rate);
    mashina_write32(out.data()+24,p.loadedSlot);mashina_write32(out.data()+28,p.loadedRate);
    mashina_write32(out.data()+32,checksum(out.data(),out.size()));
    return out.size()<=MaxPacket;
}
inline bool unpack(const void* data,size_t n,std::vector<uint8_t>& raw,Params& p) {
    if(!data || n<Header || n>MaxPacket)return false;
    const auto* b=static_cast<const uint8_t*>(data);
    uint32_t size=mashina_read32(b+8);
    if(mashina_read32(b)!=Magic || mashina_read32(b+4)!=Version ||
       size<MASHINA_INNER_HEADER || size>MASHINA_STATE_MAX ||
       mashina_read32(b+12)!=n-Header || mashina_read32(b+32)!=checksum(b,n))return false;
    Params tmp;tmp.slot=mashina_read32(b+16);tmp.rate=mashina_read32(b+20);
    tmp.loadedSlot=mashina_read32(b+24);tmp.loadedRate=mashina_read32(b+28);
    if(!valid(tmp))return false;
    raw.resize(size);
    size_t i=Header,j=0;
    while(i<n) {
        uint8_t tag=b[i++];size_t k=(tag&127u)+1;
        if(k>size-j)return false;
        if(tag&128u) {
            if(i>=n || k<3)return false;
            std::memset(raw.data()+j,b[i++],k);
        }else {
            if(k>n-i)return false;
            std::memcpy(raw.data()+j,b+i,k);i+=k;
        }
        j+=k;
    }
    if(j!=size)return false;
    p=tmp;return true;
}
}
