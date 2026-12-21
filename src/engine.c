/* SPDX-License-Identifier: GPL-3.0-only
 * Native AOT module adapter. Every instance has its own linear memory and state.
 * No Wasm interpreter, JIT, DLL sidecar or physical FM1 is required at runtime.
 */
#include "engine.h"
#include "mashina.h"
#include "wasm-rt-exceptions.h"
#include "wasm-rt-impl.h"
#include <stdlib.h>
#include <string.h>
struct MashinaEngine {
    w2c_mashina module;
    int ready;
};
static uint8_t* state_data(MashinaEngine* e,uint32_t len)
{
    uint32_t addr=w2c_mashina_mashina_state_buffer(&e->module);
    wasm_rt_memory_t* mem=w2c_mashina_memory(&e->module);
    if(len>MASHINA_STATE_MAX || addr>mem->size || len>mem->size-addr)return NULL;
    return mem->data+addr;
}
static uint8_t* mfb_data(MashinaEngine* e,uint32_t len)
{
    uint32_t addr=w2c_mashina_mashina_mfb_buffer(&e->module);
    wasm_rt_memory_t* mem=w2c_mashina_memory(&e->module);
    if(len>MASHINA_MFB_MAX || addr>mem->size || len>mem->size-addr)return NULL;
    return mem->data+addr;
}
static MashinaEngine* create_engine(const uint8_t* state,uint32_t len,int mfb,uint32_t master)
{
    MashinaEngine *e=calloc(1,sizeof *e);
    if(!e)return NULL;
    wasm_rt_init();
    if(wasm_rt_impl_try()) {
        if(e->ready)wasm2c_mashina_free(&e->module);
        free(e);return NULL;
    }
    wasm2c_mashina_instantiate(&e->module);
    e->ready=1;
    int ok;
    if(state) {
        uint8_t* dest=mfb?mfb_data(e,len):state_data(e,len);
        if(dest)memcpy(dest,state,len);
        ok=dest && (mfb?w2c_mashina_mashina_mfb_restore(&e->module,len,master):w2c_mashina_mashina_state_restore(&e->module,len));
    }else ok=w2c_mashina_mashina_init(&e->module);
    if(!ok){wasm2c_mashina_free(&e->module);free(e);return NULL;}
    return e;
}
MashinaEngine* mashina_engine_create(void){return create_engine(NULL,0,0,700);}
MashinaEngine* mashina_engine_restore(const uint8_t* data,uint32_t len)
{return data && len && len<=MASHINA_STATE_MAX ? create_engine(data,len,0,700) : NULL;}
MashinaEngine* mashina_engine_import_mfb(const uint8_t* data,uint32_t len,uint32_t master)
{return data && len && len<=MASHINA_MFB_MAX && master<=1023 ? create_engine(data,len,1,master) : NULL;}
uint32_t mashina_engine_export_mfb(MashinaEngine* e,uint8_t* dest,uint32_t cap)
{
    if(!e || !e->ready || !dest)return 0;
    if(wasm_rt_impl_try()){e->ready=0;return 0;}
    uint32_t n=w2c_mashina_mashina_mfb_capture(&e->module);
    uint8_t* src=mfb_data(e,n);
    if(!src || !n || n>cap)return 0;
    memcpy(dest,src,n);return n;
}
uint32_t mashina_engine_capture(MashinaEngine* e,uint8_t* dest,uint32_t cap)
{
    if(!e || !e->ready || !dest)return 0;
    if(wasm_rt_impl_try()){e->ready=0;return 0;}
    uint32_t n=w2c_mashina_mashina_state_capture(&e->module);
    uint8_t* src=state_data(e,n);
    if(!src || !n || n>cap)return 0;
    memcpy(dest,src,n);return n;
}
uint32_t mashina_engine_master(MashinaEngine* e)
{
    if(!e || !e->ready)return 700;
    if(wasm_rt_impl_try()){e->ready=0;return 700;}
    return w2c_mashina_mashina_master_value(&e->module);
}
void mashina_engine_destroy(MashinaEngine* e)
{
    if (e) { wasm2c_mashina_free(&e->module); free(e); }
}
int mashina_engine_render(MashinaEngine* e,float* l,float* r,uint32_t n)
{
    if (!e || !e->ready || n>1024) return 0;
    if (!n) return 1;
    if (wasm_rt_impl_try()) { e->ready=0; return 0; }
    w2c_mashina_web_render(&e->module,n);
    uint32_t a=w2c_mashina_web_out_l(&e->module);
    uint32_t b=w2c_mashina_web_out_r(&e->module);
    wasm_rt_memory_t* mem=w2c_mashina_memory(&e->module);
    size_t bytes=n*sizeof(float);
    if (a>mem->size || bytes>mem->size-a || b>mem->size || bytes>mem->size-b) {
        e->ready=0;return 0;
    }
    memcpy(l,mem->data+a,bytes);
    memcpy(r,mem->data+b,bytes);
    return 1;
}
int mashina_engine_midi(MashinaEngine* e,uint32_t st,uint32_t a,uint32_t b)
{
    if (!e || !e->ready) return 0;
    if (wasm_rt_impl_try()) { e->ready=0; return 0; }
    return w2c_mashina_web_midi(&e->module,st,a,b)!=0;
}
int mashina_engine_preset(MashinaEngine* e,uint32_t slot)
{
    if (!e || !e->ready) return 0;
    if (wasm_rt_impl_try()) { e->ready=0; return 0; }
    return w2c_mashina_mashina_preset(&e->module,slot)!=0;
}
int mashina_engine_rate(MashinaEngine* e,uint32_t rate)
{
    if (!e || !e->ready) return 0;
    if (wasm_rt_impl_try()) { e->ready=0; return 0; }
    return w2c_mashina_mashina_rate(&e->module,rate)!=0;
}
void mashina_engine_panic(MashinaEngine* e)
{
    if (!e || !e->ready) return;
    if (wasm_rt_impl_try()) { e->ready=0; return; }
    w2c_mashina_mashina_panic(&e->module);
}

int mashina_engine_panel_event(MashinaEngine* e,uint32_t action,uint32_t role,int32_t value)
{
    if(!e || !e->ready)return 0;
    if(wasm_rt_impl_try()){e->ready=0;return 0;}
    switch(action) {
    case 0: w2c_mashina_web_buttons(&e->module,(uint32_t)value);break;
    case 1: w2c_mashina_web_keys(&e->module,(uint32_t)value);break;
    case 2: w2c_mashina_web_enc(&e->module,role,(uint32_t)value);break;
    case 3: w2c_mashina_web_master(&e->module,(uint32_t)value);break;
    default:return 0;
    }
    return 1;
}
int mashina_engine_panel_frame(MashinaEngine* e,uint16_t* pixels,uint32_t* draws,
                               uint32_t* buttons,uint32_t* dimButtons,uint32_t* keys,uint32_t* dimKeys)
{
    if(!e || !e->ready)return 0;
    if(wasm_rt_impl_try()){e->ready=0;return 0;}
    uint32_t addr=w2c_mashina_web_screen(&e->module);
    wasm_rt_memory_t* mem=w2c_mashina_memory(&e->module);
    const size_t bytes=240u*240u*sizeof(uint16_t);
    if(addr>mem->size || bytes>mem->size-addr){e->ready=0;return 0;}
    // AOT memory is little endian on x86; firmware LCD words are byte swapped.
    uint32_t n=w2c_mashina_web_screen_draws(&e->module);
    if(*draws!=n || !*draws) {memcpy(pixels,mem->data+addr,bytes);*draws=n;}
    *buttons=w2c_mashina_web_lit_buttons(&e->module);
    *dimButtons=w2c_mashina_web_dim_buttons(&e->module);
    *keys=w2c_mashina_web_lit_keys(&e->module);
    *dimKeys=w2c_mashina_web_dim_keys(&e->module);
    return 1;
}
