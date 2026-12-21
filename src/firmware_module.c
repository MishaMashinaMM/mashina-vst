/* SPDX-License-Identifier: GPL-3.0-only
 * Host adapter for the pinned MASHINA firmware. No engine implementation is copied.
 * Compiled either as native C for the baseline probe or to wasm for per-instance AOT.
 */
#define MASHINA_EMU_REFS 1
#define MASHINA_EMU_LIB96 1
#define MASHINA_SYNTH_ONLY 1
#define MASHINA_FLAT_PROJECTS 1
#ifndef FELUCCA_NO_SEQUENCER
#define FELUCCA_NO_SEQUENCER 1
#endif
#include "web/emu/felucca_web.c"

/* Native GCC retains disabled legacy GEN references (as upstream melodic_factory_rate_test). */
#ifndef __EMSCRIPTEN__
project_store_t proj_slot[4];
#endif

EXPORT uint32_t mashina_init(void)
{
    web_nor_erase();
    web_boot();
    /* Finish the splash outside the DAW's audio callback. */
    for (uint32_t i=0; i<180; ++i) web_render(1024);
    if (!web_flat_storage_ready()) return 0;
    /* Prototype intentionally exposes only T1; preserves real preset loading
       and all engine/rate implementations, not the full six-track editor yet. */
    for (uint32_t k=1; k<NTRK; ++k) trk[k].p[P_MUTE]=1;
    trk[0].p[P_MUTE]=0;
    return web_mpr_assign(0,32)==0;
}
EXPORT uint32_t mashina_preset(uint32_t slot)
{
    if (slot<33 || slot>128) return 0;
    return web_mpr_assign(0,slot-1)==0;
}
EXPORT uint32_t mashina_rate(uint32_t mode)
{
    if (mode>RATE_11K) return 0;
    return render_half_set(0,mode)!=0;
}
EXPORT void mashina_panic(void) { panic_all_req=1; }

/* Versioned logical live record plus the instance's emulated NOR, not an
 * entire memory dump. This keeps saved slots and USER/FM6 banks, but never
 * retains voices, pointers, MIDI buffers or DSP history across DAW sessions. */
#include "state_format.h"
_Static_assert(sizeof nor==MASHINA_NOR_BYTES,"snapshot NOR geometry");
_Static_assert(MASHINA_INNER_HEADER+sizeof nor+sizeof(persist_t)+FPC_MAX+1u<=MASHINA_STATE_MAX,"snapshot capacity");
static uint8_t mashina_state_raw[MASHINA_STATE_MAX];
EXPORT uint8_t *mashina_state_buffer(void){return mashina_state_raw;}
EXPORT uint32_t mashina_master_value(void){return web_master_adc;}
EXPORT uint32_t mashina_state_capture(void)
{
    if(!web_flat_storage_ready())return 0;
    const uint32_t n=flat_live_capture_unsaved();
    if(!n || n>FPC_MAX+1u)return 0;
    persist_t p=persist_saved;
    settings_export(&p);
    uint8_t *b=mashina_state_raw;
    mashina_write32(b,MASHINA_INNER_MAGIC);
    mashina_write32(b+4,sizeof nor);
    mashina_write32(b+8,sizeof p);
    mashina_write32(b+12,n);
    mashina_write32(b+16,web_master_adc);
    memcpy(b+MASHINA_INNER_HEADER,&p,sizeof p);
    memcpy(b+MASHINA_INNER_HEADER+sizeof p,proj_wire_u.raw,n);
    memcpy(b+MASHINA_INNER_HEADER+sizeof p+n,nor,sizeof nor);
    return MASHINA_INNER_HEADER+sizeof p+n+sizeof nor;
}
EXPORT uint32_t mashina_state_restore(uint32_t size)
{
    const uint8_t *b=mashina_state_raw;
    if(web_booted || size<MASHINA_INNER_HEADER || size>MASHINA_STATE_MAX ||
       mashina_read32(b)!=MASHINA_INNER_MAGIC ||
       mashina_read32(b+4)!=sizeof nor || mashina_read32(b+8)!=sizeof(persist_t))return 0;
    const uint32_t n=mashina_read32(b+12),master=mashina_read32(b+16);
    if(n>FPC_MAX+1u || master>1023u ||
       size!=MASHINA_INNER_HEADER+sizeof(persist_t)+n+sizeof nor)return 0;
    persist_t p;
    memcpy(&p,b+MASHINA_INNER_HEADER,sizeof p);
    if(p.magic!=PERSIST_MAGIC || p.lowcut>2u)return 0;
    const uint8_t *live=b+MASHINA_INNER_HEADER+sizeof p;
    uint32_t body;
    if(!flat_live_wire_size(live,n,&body))return 0;
    memcpy(nor,live+n,sizeof nor);
    web_master_adc=master;
    web_boot();
    /* Finish the startup screen and initialize DSP before publishing the
     * separately captured unsaved live performance. */
    for(uint32_t i=0;i<180u;i++)web_render(1024);
    if(!web_flat_storage_ready())return 0;
    if(!settings_import(&p,sizeof p))return 0;
    panel_init();
    prefs_update();
    persist_saved=p;persist_pending=0;
    /* Keep every saved slot on the same validated codec path as FM1. */
    for(uint32_t k=0;k<FLAT_PROJECT_COUNT;k++){
        uint32_t len=0;
        int rc=fpt_read(k,proj_wire_u.raw,sizeof proj_wire_u.raw,&len);
        if(rc==FPT_EMPTY)continue;
        fpc_meta_t m;
        if(rc || fpt_decode(k,proj_wire_u.raw,len,&proj_scratch,&m))return 0;
    }
    if(flat_live_restore_unsaved(live,n))return 0;
    master_boot();
    as.saved=as.seen=autosave_sig();as.t=fm1_ms;
    as.err=0;as.restore_enabled=!!(ui_prefs&PREF_RESTORE_ON);
    /* No startup audio, stale note-on messages, or old editor input. */
    panic_all_req=1;
    for(uint32_t i=0;i<4u;i++)web_render(1024);
    ring_r=ring_w;
    ui.force=1;
    return 1;
}

#include "mfb_module.h"
