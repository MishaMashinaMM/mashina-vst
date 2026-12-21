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
