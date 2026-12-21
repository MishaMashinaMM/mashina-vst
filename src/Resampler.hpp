/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

// First milestone: streaming linear interpolation, native-rate bit-exact bypass.
// A bandlimited converter and measured/reported latency are later validation gates.
class Resampler {
    double ratio=1.0, phase=0.0;
    float prevL=0, prevR=0, nextL=0, nextR=0;
    bool primed=false;
public:
    void setRate(double sr) {
        ratio=std::isfinite(sr) && sr>=8000 && sr<=384000 ? 44100.0/sr : 1.0;
        reset();
    }
    void reset() { phase=0; primed=false; prevL=prevR=nextL=nextR=0; }
    template<class Pull>
    bool render(float* l,float* r,uint32_t n,Pull pull) {
        if(ratio==1) {
            while(n) {
                const uint32_t k=std::min(n,1024u);
                if(!pull(l,r,k)) return false;
                l+=k; r+=k; n-=k;
            }
            return true;
        }
        while(n) {
            const uint32_t k=std::min(n,128u);
            // Count exact source advances; never read a speculative extra block.
            uint32_t take=primed?0u:2u;
            double t=phase;
            for(uint32_t i=0;i<k;++i) {
                t+=ratio;
                const unsigned step=static_cast<unsigned>(t);
                take+=step; t-=step;
            }
            float a[1024], b[1024];
            if(take>1024 || (take && !pull(a,b,take))) return false;
            uint32_t pos=0;
            if(!primed) {
                prevL=a[0];prevR=b[0];nextL=a[1];nextR=b[1];pos=2;primed=true;
            }
            for(uint32_t i=0;i<k;++i) {
                const float f=static_cast<float>(phase);
                l[i]=prevL+(nextL-prevL)*f;
                r[i]=prevR+(nextR-prevR)*f;
                phase+=ratio;
                const unsigned step=static_cast<unsigned>(phase);
                phase-=step;
                for(unsigned j=0;j<step;++j) {
                    prevL=nextL;prevR=nextR;
                    nextL=a[pos];nextR=b[pos];++pos;
                }
            }
            l+=k;r+=k;n-=k;
        }
        return true;
    }
};
