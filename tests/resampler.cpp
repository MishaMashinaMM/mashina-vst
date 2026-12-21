/* SPDX-License-Identifier: GPL-3.0-only */
#include "../src/Resampler.hpp"
#include <cassert>
#include <vector>
#include <cmath>
#include <cstdio>
static std::vector<float> render(double rate, bool irregular) {
    Resampler rs;rs.setRate(rate);
    uint32_t source=0;
    std::vector<float> l(8193),r(8193);
    uint32_t idx=0;
    auto pull=[&](float* a,float* b,uint32_t n){
        for(uint32_t j=0;j<n;++j,++source){a[j]=std::sin(source*0.013);b[j]=-a[j];}
        return true;
    };
    while(idx<l.size()) {
        uint32_t count=irregular?(idx%731)+1:1024;
        count=std::min(count,static_cast<uint32_t>(l.size()-idx));
        assert(rs.render(l.data()+idx,r.data()+idx,count,pull));
        idx+=count;
    }
    for(size_t i=0;i<l.size();++i)assert(l[i]==-r[i]&&std::isfinite(l[i]));
    for(size_t i=0;i<l.size();++i)assert(std::abs(l[i]-std::sin(i*44100.0/rate*0.013))<0.0001);
    return l;
}
int main(){
    for(double rate:{8000.,22050.,44100.,48000.,96000.,192000.}) {
        assert(render(rate,false)==render(rate,true));
        std::printf("PASS: %.0f Hz arbitrary host buffers\n",rate);
    }
}
