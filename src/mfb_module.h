/* SPDX-License-Identifier: GPL-3.0-only
 * Desktop adapter for the exact MFB1 bytes and actual FM1 restore code.
 * The WebMIDI transport is not part of the plugin; only these logical record
 * validators/commit paths are retained. All writes address in-memory NOR. */
#pragma once
enum { ED_BACKUP_LIST=65,ED_BACKUP_GET,ED_BACKUP_PUT };
static uint8_t clean_layout_normal_writes=1; // only our owned, emulated NOR
static void ed_b(uint32_t v){(void)v;}
static uint32_t ed_unpack7(const uint8_t *a,uint32_t n,uint8_t *out,uint32_t cap)
{(void)a;(void)n;(void)out;(void)cap;return 0;} // unused transport entry
static int ed_flash_stop(void){return transport_busy();}
#include "firmware/src/editor_backup.c"
#include "firmware/src/usb_full_restore.c"

_Static_assert(MASHINA_MFB_MAX==MFB_MAX,"MFB1 size");
static uint8_t mashina_mfb_raw[MFB_MAX];
EXPORT uint8_t *mashina_mfb_buffer(void){return mashina_mfb_raw;}
static int mfb_append(uint32_t i,const uint8_t *raw,uint32_t n,uint32_t *pos)
{
    if(i>=MFB_RECORDS || *pos>MFB_MAX || n>MFB_MAX-*pos)return 0;
    mashina_write32(mashina_mfb_raw+16+8*i,n);
    mashina_write32(mashina_mfb_raw+20+8*i,st_crc32(raw,n));
    if(n)memcpy(mashina_mfb_raw+*pos,raw,n);
    *pos+=n;return 1;
}
EXPORT uint32_t mashina_mfb_capture(void)
{
    if(!web_flat_storage_ready())return 0;
    memset(mashina_mfb_raw,0,MFB_HEADER);
    uint32_t pos=MFB_HEADER;
    for(uint32_t k=0;k<UP_SLOTS;k++){
        uint8_t raw[LIB_ENTRY]={0};uint32_t n=0;
        if(up_used(k)){
            const up_rec_t *src=up_rec(k);
            memcpy(raw,src,sizeof *src);
            if(src->engine==ENGI_FM6){
                // Identical to Web Library CAPTURE_USER: never substitute a
                // factory patch for a missing USER companion.
                if(!upf_valid(&upf) || !(upf.used&(1u<<k)) || upf.e[k].tag!=upf_tag(src))return 0;
                memcpy(raw+sizeof *src,upf.e[k].pk,UPF_PK);
            }
            n=LIB_ENTRY;
        }
        if(ed_flat_user_record(k,raw,n,1) || !mfb_append(k,raw,n,&pos))return 0;
    }
    for(uint32_t k=0;k<FLAT_PROJECT_COUNT;k++){
        uint32_t n=0;
        int rc=fpt_read(k,ED_BK_RAW,sizeof ED_BK_RAW,&n);
        if((rc!=FPT_OK && rc!=FPT_EMPTY) ||
           ed_flat_project_record(k,n,1) || !mfb_append(MFB_USERS+k,ED_BK_RAW,n,&pos))return 0;
    }
    persist_t p=persist_saved;settings_export(&p);
    if(!ed_flat_settings_valid(&p,sizeof p) || !mfb_append(MFB_SETTINGS,(const uint8_t*)&p,sizeof p,&pos))return 0;
    uint32_t n=flat_live_capture_unsaved();
    if(!n || ed_flat_state_commit(0u,n,1) || !mfb_append(MFB_LIVE,ED_BK_RAW,n,&pos))return 0;
    memcpy(mashina_mfb_raw,"MFB1",4);
    mashina_write32(mashina_mfb_raw+4,1);
    mashina_write32(mashina_mfb_raw+8,pos);
    mashina_write32(mashina_mfb_raw+12,MFB_RECORDS);
    mashina_write32(mashina_mfb_raw+MFB_HEADER-4,st_crc32(mashina_mfb_raw,MFB_HEADER-4));
    return mfb_header_valid(mashina_mfb_raw,pos,st_crc32)?pos:0;
}
static int mfb_memory_read(void *source,uint32_t off,uint8_t *dest,uint32_t n)
{
    uint32_t size=*(const uint32_t*)source;
    if(off>size || n>size-off)return -1;
    memcpy(dest,mashina_mfb_raw+off,n);return 0;
}
/* Called only on a newly instantiated module, never on the sounding module.
 * The hardware's two-pass validation and real per-record A/B restore paths
 * are identical, but a failure disposes of the entire desktop candidate. */
EXPORT uint32_t mashina_mfb_restore(uint32_t size,uint32_t master)
{
    if(web_booted || master>1023u || size<MFB_HEADER || size>MFB_MAX ||
       !mfb_header_valid(mashina_mfb_raw,size,st_crc32))return 0;
    web_master_adc=master;
    if(!mashina_init())return 0;
    if(mashina_full_restore(mfb_memory_read,&size,size,0,0)!=MFB_OK)return 0;
    master_boot();
    panic_all_req=1;
    for(uint32_t i=0;i<4u;i++)web_render(1024);
    ring_r=ring_w;ui.force=1;
    return 1;
}
