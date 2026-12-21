/* SPDX-License-Identifier: GPL-3.0-only
 * Exercise the exact Windows x86 AOT/host adapter on a real Web Library
 * MFB fixture. No GUI automation or physical FM1 needed. */
#include "engine.h"
#include <assert.h>
#include <stdio.h>
#include <math.h>
#include <string.h>

static uint8_t fixture[MASHINA_MFB_MAX], before[MASHINA_MFB_MAX], after[MASHINA_MFB_MAX];
int main(int argc,char** argv){
    assert(argc==2 && sizeof(void*)==4);
    FILE* f=fopen(argv[1],"rb");assert(f);
    size_t size=fread(fixture,1,sizeof fixture,f);assert(feof(f));fclose(f);
    MashinaEngine* a=mashina_engine_create();assert(a);
    uint32_t aLen=mashina_engine_export_mfb(a,before,sizeof before);assert(aLen>508);
    MashinaEngine* b=mashina_engine_import_mfb(fixture,(uint32_t)size,777);assert(b);
    assert(mashina_engine_master(b)==777);
    uint32_t bLen=mashina_engine_export_mfb(b,after,sizeof after);assert(bLen>508);
    assert(bLen>508 && !memcmp(after,"MFB1",4));
    // Each of the 32 USER records and 27 project records must be exactly
    // the original Web Library bytes. Settings/live may normalize on recall.
    uint32_t apos=508,bpos=508;
    for(unsigned i=0;i<59;i++){
        uint32_t an=mashina_read32(fixture+16+i*8),bn=mashina_read32(after+16+i*8);
        assert(an==bn && apos<=size && an<=size-apos && bpos<=bLen && bn<=bLen-bpos && !memcmp(fixture+apos,after+bpos,an));
        apos+=an;bpos+=bn;
    }
    MashinaEngine* c=mashina_engine_import_mfb(after,bLen,500);assert(c);
    after[bLen-1]^=1;
    assert(!mashina_engine_import_mfb(after,bLen,700));
    assert(!mashina_engine_import_mfb(after,1,700));
    uint32_t aAfter=mashina_engine_export_mfb(a,after,sizeof after);
    assert(aAfter==aLen && !memcmp(before,after,aLen));
    assert(mashina_engine_midi(b,0x91,60,90));
    float l[256],r[256];double energy=0,idle=0;
    for(unsigned block=0;block<100;block++){
        assert(mashina_engine_render(b,l,r,256));
        for(unsigned j=0;j<256;j++){assert(isfinite(l[j])&&isfinite(r[j]));energy+=(double)l[j]*l[j]+(double)r[j]*r[j];}
        assert(mashina_engine_render(a,l,r,256));
        for(unsigned j=0;j<256;j++)idle+=(double)l[j]*l[j]+(double)r[j]*r[j];
    }
    assert(energy>0.001 && idle<0.001);
    mashina_engine_destroy(a);mashina_engine_destroy(b);mashina_engine_destroy(c);
    puts("PASS: Windows x86 native MFB transfer, exact USER/project records, corruption rejection and isolated playable audio");
}
