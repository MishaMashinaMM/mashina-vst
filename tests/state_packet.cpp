/* SPDX-License-Identifier: GPL-3.0-only */
#include "../src/StatePacket.hpp"
#include <cassert>
#include <cstdio>
#include <fstream>
#include <iterator>

int main(int argc,char** argv){
    assert(argc==2);
    std::ifstream f(argv[1],std::ios::binary);
    const std::vector<uint8_t> input((std::istreambuf_iterator<char>(f)),std::istreambuf_iterator<char>());
    MashinaState::Params p;p.slot=68;p.rate=2;p.loadedSlot=65;p.loadedRate=1;
    std::vector<uint8_t> packed,decoded;
    assert(MashinaState::pack(input.data(),input.size(),p,packed));
    MashinaState::Params q;
    assert(MashinaState::unpack(packed.data(),packed.size(),decoded,q));
    assert(input==decoded && q.slot==68 && q.rate==2 && q.loadedSlot==65 && q.loadedRate==1);
    printf("PASS: actual full store compressed from %zu to %zu bytes\n",input.size(),packed.size());
    assert(!MashinaState::unpack(packed.data(),packed.size()-1,decoded,q));
    packed.back()^=1;assert(!MashinaState::unpack(packed.data(),packed.size(),decoded,q));packed.back()^=1;
    // A valid external checksum is not enough to excuse malformed packets.
    packed[MashinaState::Header]=0xff;
    mashina_write32(packed.data()+8,20);
    mashina_write32(packed.data()+32,MashinaState::checksum(packed.data(),packed.size()));
    assert(!MashinaState::unpack(packed.data(),packed.size(),decoded,q));
    // Worst-case incompressible and repeated inputs, including small tails.
    std::vector<uint8_t> max(MASHINA_STATE_MAX);
    uint32_t rng=1;
    for(auto& byte:max){rng^=rng<<13;rng^=rng>>17;rng^=rng<<5;byte=uint8_t(rng);}
    assert(MashinaState::pack(max.data(),max.size(),p,packed));
    assert(MashinaState::unpack(packed.data(),packed.size(),decoded,q) && max==decoded);
    max.assign(MASHINA_STATE_MAX,0xff);
    assert(MashinaState::pack(max.data(),max.size(),p,packed));
    assert(MashinaState::unpack(packed.data(),packed.size(),decoded,q) && max==decoded);
    puts("PASS: bounded format, checksum, length and malformed packet rejection");
}
