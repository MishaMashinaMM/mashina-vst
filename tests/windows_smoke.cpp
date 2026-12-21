/* SPDX-License-Identifier: GPL-3.0-only
 * Minimal real 32-bit Windows host. No Steinberg SDK.
 * Loads the exact distributed DLL and checks its public entry points and MIDI/audio behavior.
 */
#include <windows.h>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <cmath>
#include <cstdio>
#include <vector>
#include "xaymar-vst2/vst.h"
static_assert(sizeof(void*)==4,"Smoke host must be x86");
static_assert(offsetof(vst_effect,process_float)==80,"VST2 x86 layout");
static_assert(sizeof(vst_effect)==144,"VST2 x86 layout");

static intptr_t __cdecl host(vst_effect*,VST_HOST_OPCODE opcode,int32_t,intptr_t,void*,float)
{
    switch(static_cast<int>(opcode)){
    case 1:return 2400; // version
    case 16:return 44100; // sample rate
    case 17:return 1024; // maximum block size
    default:return 0;
    }
}
using Entry=const vst_effect* (__cdecl *)(vst_host_callback);
static intptr_t dispatch(vst_effect* e,int op,intptr_t value=0,void* p=nullptr,float opt=0)
{return e->control(e,static_cast<VST_EFFECT_OPCODE>(op),0,value,p,opt);}
struct Midi {
    int32_t type=1,bytes=32,delta=0,flags=0,noteLength=0,noteOffset=0;
    uint8_t data[4]={0,0,0,0},other[4]={0,0,0,0};
};
struct Events {int32_t count=1;intptr_t reserved=0;const Midi* events[2]={nullptr,nullptr};};
static void send(vst_effect* e,uint8_t st,uint8_t d1,uint8_t d2,int offset=0)
{
    Midi m;m.delta=offset;m.data[0]=st;m.data[1]=d1;m.data[2]=d2;
    Events events;events.events[0]=&m;
    dispatch(e,25,0,&events);
    // DPF copies the event during dispatch.
}
static vst_effect* open(Entry entry,float rate)
{
    auto* e=const_cast<vst_effect*>(entry(host));
    assert(e && e->magic_number==0x56737450 && e->num_inputs==0 && e->num_outputs==2);
    assert((e->flags&(1<<8)) && (e->flags&(1<<4)) && e->process_float && e->num_params==2);
    dispatch(e,0);dispatch(e,10,0,nullptr,rate);dispatch(e,11,1024);dispatch(e,12,1);
    return e;
}
static double render(vst_effect* e,unsigned blocks)
{
    double sum=0;
    const int sizes[]={17,127,256,511,1024};
    float l[1024],r[1024];float* out[]={l,r};
    for(unsigned j=0;j<blocks;++j){
        int n=sizes[j%5];
        for(int i=0;i<n;++i)l[i]=r[i]=NAN;
        e->process_float(e,nullptr,out,n);
        for(int i=0;i<n;++i){
            assert(std::isfinite(l[i]) && std::isfinite(r[i]));
            assert(std::fabs(l[i])<=1.01f && std::fabs(r[i])<=1.01f);
            sum+=(double)l[i]*l[i]+(double)r[i]*r[i];
        }
    }
    return sum;
}
static void close(vst_effect* e){dispatch(e,12,0);dispatch(e,1);}
int main(int argc,char** argv)
{
    assert(argc==2);
    HMODULE dll=LoadLibraryA(argv[1]);
    if(!dll){std::fprintf(stderr,"LoadLibrary error %lu\n",GetLastError());return 1;}
    auto entry=reinterpret_cast<Entry>(GetProcAddress(dll,"VSTPluginMain"));
    assert(entry && GetProcAddress(dll,"main"));
    auto* a=open(entry,44100),*b=open(entry,48000);
    render(a,12);render(b,12);
    send(a,0x90,60,100,4);
    double aEnergy=render(a,60),bIdle=render(b,60);
    std::printf("A %.6f B idle %.6f\n",aEnergy,bIdle);
    assert(aEnergy>0.001 && bIdle<0.001);
    send(a,0x80,60,0);
    send(b,0x90,67,100,8);
    assert(render(b,60)>0.001);
    send(b,0x80,67,0);
    render(a,200);render(b,200);
    // Generic host parameters: preset 34 and 22K on instance B only.
    b->set_parameter(b,0,1.f/95.f);
    b->set_parameter(b,1,0.5f);
    render(b,20);
    assert(std::fabs(b->get_parameter(b,0)-1.f/95.f)<0.001f);
    assert(std::fabs(a->get_parameter(a,0))<0.001f);
    send(b,0x90,60,100);assert(render(b,60)>0.001);
    send(b,0x80,60,0);
    close(a);close(b);FreeLibrary(dll);
    puts("PASS: real x86 DLL, both entry points, two isolated instances, 44.1/48 kHz MIDI and audio");
}
