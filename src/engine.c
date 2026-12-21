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
MashinaEngine* mashina_engine_create(void)
{
    MashinaEngine *e=calloc(1,sizeof *e);
    if (!e) return NULL;
    wasm_rt_init();
    if (wasm_rt_impl_try()) { free(e); return NULL; }
    wasm2c_mashina_instantiate(&e->module);
    if (!w2c_mashina_mashina_init(&e->module)) {
        wasm2c_mashina_free(&e->module); free(e); return NULL;
    }
    e->ready=1;
    return e;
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
