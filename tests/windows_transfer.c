/* SPDX-License-Identifier: GPL-3.0-only */
#include "engine.h"
#include <assert.h>
#include <stdio.h>
#include <math.h>
#include <string.h>
static uint8_t fixture[MASHINA_MSB_MAX],before[MASHINA_MSB_MAX],after[MASHINA_MSB_MAX];
static uint8_t state[MASHINA_STATE_MAX];
int main(int argc,char** argv){
    assert(argc==2 && sizeof(void*)==4);
    FILE* f=fopen(argv[1],"rb");assert(f);
    size_t size=fread(fixture,1,sizeof fixture,f);assert(fgetc(f)==EOF);fclose(f);
    assert(size==MASHINA_MSB_MAX);
    MashinaEngine* a=mashina_engine_create();assert(a);
    uint32_t aLen=mashina_engine_export_msb(a,before,sizeof before);assert(aLen>MASHINA_MSB_MIN);
    MashinaEngine* b=mashina_engine_import_msb(fixture,(uint32_t)size,777);assert(b);
    assert(mashina_engine_master(b)==777);
    uint32_t bLen=mashina_engine_export_msb(b,after,sizeof after);
    assert(bLen==size && !memcmp(fixture,after,size));
    uint32_t stateLen=mashina_engine_capture(b,state,sizeof state);assert(stateLen>size);
    MashinaEngine* c=mashina_engine_restore(state,stateLen);assert(c);
    assert(mashina_engine_master(c)==777);
    assert(mashina_engine_export_msb(c,after,sizeof after)==size && !memcmp(fixture,after,size));
    after[bLen-1]^=1;
    assert(!mashina_engine_import_msb(after,bLen,700));
    assert(!mashina_engine_import_msb(after,1,700));
    uint32_t aAfter=mashina_engine_export_msb(a,after,sizeof after);
    assert(aAfter==aLen && !memcmp(before,after,aLen));
    assert(mashina_engine_midi(b,0x98,36,90));
    float l[256],r[256];double energy=0,idle=0;
    for(unsigned block=0;block<100;block++){
        assert(mashina_engine_render(b,l,r,256));
        for(unsigned j=0;j<256;j++){assert(isfinite(l[j])&&isfinite(r[j]));energy+=(double)l[j]*l[j]+(double)r[j]*r[j];}
        assert(mashina_engine_render(a,l,r,256));
        for(unsigned j=0;j<256;j++)idle+=(double)l[j]*l[j]+(double)r[j]*r[j];
    }
    assert(energy>0.001 && idle<0.001);
    mashina_engine_destroy(a);mashina_engine_destroy(b);mashina_engine_destroy(c);
    puts("PASS: native Windows MSB1 transfer, exact maximum bank and all kits, DAW restore, isolated audio");
}
