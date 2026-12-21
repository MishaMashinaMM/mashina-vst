/* SPDX-License-Identifier: GPL-3.0-only
 * Actual MASHINA DRUM SAMPLER emulator core, compiled to isolated AOT C.
 * Only the desktop boot, file transfer and host snapshot adapters are new.
 */
#define MASHINA_EMU_REFS 1
#define MASHINA_EMU_LIB96 1
#define FELUCCA_UNIFIED_DRUMS 1
#define FELUCCA_NO_SEQUENCER 1
#define UD_CLASSIC 1
#define UD_VOICES 60
#include "web/emu/felucca_web.c"
#include "sampler_starter.h"
#include "state_format.h"

_Static_assert(MASHINA_MSB_MAX==MSB_MAX,"MSB1 geometry");
_Static_assert(MASHINA_STATE_MAX>=MASHINA_INNER_HEADER+sizeof(persist_t)+MSB_MAX,"snapshot capacity");
static uint8_t mashina_state_raw[MASHINA_STATE_MAX];
EXPORT uint8_t *mashina_state_buffer(void){return mashina_state_raw;}
EXPORT uint8_t *mashina_msb_buffer(void){return web_msb_file;}
EXPORT uint32_t mashina_master_value(void){return web_master_adc;}

static void finish_boot(void){
    for(uint32_t i=0;i<180;i++)web_render(1024);
    ring_r=ring_w;ui.force=1;
}
EXPORT uint32_t mashina_init(void){
    web_nor_erase();
    // Install exactly the upstream starter collection, before normal
    // ownership-marker initialization so the firmware seeds STARTER KIT.
    const uint32_t n=sizeof sampler_starter;
    if(n>SMP_BANK_BYTES)return 0;
    for(uint32_t off=0;off<n;){
        uint32_t count=SMP_SECTOR-(off%SMP_SECTOR);
        if(count>n-off)count=n-off;
        memcpy(nor+smp_address(0,off),sampler_starter+off,count);
        off+=count;
    }
    web_boot();finish_boot();
    return ud_layout_ready && ud_smp_bank.slot[0].len>0;
}
EXPORT void mashina_panic(void){panic_all_req=1;}

/* Export the same portable bytes as the Web Library. Strip the SMP4
 * internal sequence number; its CRC and the enclosing MSB CRC are rebuilt.
 * No flash addresses, device credentials or transient voices in MSB1. */
EXPORT uint32_t mashina_msb_capture(void){
    if(!ud_layout_ready || udw.mode || udl_io || ud_store_req || ud_save_quiet)return 0;
    uint8_t *b=web_msb_file,*s=b+MSB_SAMPLE_OFF;
    memset(b,0,MSB_HEADER);
    if(udw_read_record(UDW_CURRENT,0,b+MSB_HEADER))return 0;
    uint32_t pos=MSB_HEADER+UDS_BYTES;
    mashina_write32(b+24,ud_crc(b+MSB_HEADER,UDS_BYTES));
    for(uint32_t k=0;k<UDL_SLOTS;k++,pos+=UDL_REC){
        if(udw_read_record(UDW_KIT,k,b+pos) || !udl_record_valid(b+pos))return 0;
        mashina_write32(b+28+4*k,ud_crc(b+pos,UDL_REC));
    }
    int bank=-1;
    if(udw_smp_select(s,&bank))return 0;
    const uint32_t n=SMP_HEADER+smp_get32(s+12);
    if(n>SMP_BANK_BYTES || n<SMP_HEADER)return 0;
    if(bank>=0){
        const smp_io_t io={ud_smp_boot_read,0,0,0};
        if(smp_read(&io,bank,SMP_HEADER,s+SMP_HEADER,n-SMP_HEADER))return 0;
    }
    smp_put32(s+8,0);
    smp_put32(s+SMP_HEADER_CRC,ud_crc(s,SMP_HEADER_CRC));
    memcpy(b,"MSB1",4);
    mashina_write32(b+4,1);mashina_write32(b+8,UDS_BYTES);
    mashina_write32(b+12,UDL_REC);mashina_write32(b+16,UDL_SLOTS);
    mashina_write32(b+20,n);mashina_write32(b+60,ud_crc(s,n));
    mashina_write32(b+68,ud_crc(b,68));
    // The exact same preflight used before physical USB writes checks
    // semantics, references, all checksums and total bounds.
    uint32_t size=MSB_SAMPLE_OFF+n, crc;
    uint8_t header[MSB_HEADER];web_msb_t v={size,0,UINT32_MAX};
    return msb_preflight(web_msb_read,&v,size,header,&crc)==MSB_OK?size:0;
}
static uint32_t restore_msb(uint32_t size){
    if(web_ud_msb_load(size,UINT32_MAX)!=MSB_OK)return 0;
    master_boot();panic_all_req=1;
    for(uint32_t i=0;i<4;i++)web_render(1024);
    ring_r=ring_w;ui.force=1;
    return 1;
}
EXPORT uint32_t mashina_msb_restore(uint32_t size,uint32_t master){
    if(web_booted || master>1023u || size<MSB_SAMPLE_OFF+SMP_HEADER || size>MSB_MAX ||
       !msb_header_valid(web_msb_file,size))return 0;
    web_master_adc=master;
    return mashina_init() && restore_msb(size);
}

/* DAW state = full MSB + the emulator's global settings and master ADC.
 * No raw memory, audio pointers or active voices. */
EXPORT uint32_t mashina_state_capture(void){
    uint32_t n=mashina_msb_capture();if(!n)return 0;
    persist_t p=persist_saved;settings_export(&p);
    uint8_t *b=mashina_state_raw;
    mashina_write32(b,MASHINA_INNER_MAGIC);
    mashina_write32(b+4,sizeof p);mashina_write32(b+8,n);
    mashina_write32(b+12,web_master_adc);mashina_write32(b+16,0);
    memcpy(b+MASHINA_INNER_HEADER,&p,sizeof p);
    memcpy(b+MASHINA_INNER_HEADER+sizeof p,web_msb_file,n);
    return MASHINA_INNER_HEADER+sizeof p+n;
}
EXPORT uint32_t mashina_state_restore(uint32_t size){
    const uint8_t *b=mashina_state_raw;
    if(web_booted || size<MASHINA_INNER_HEADER+sizeof(persist_t) || size>MASHINA_STATE_MAX ||
       mashina_read32(b)!=MASHINA_INNER_MAGIC || mashina_read32(b+4)!=sizeof(persist_t) ||
       mashina_read32(b+16))return 0;
    uint32_t n=mashina_read32(b+8),master=mashina_read32(b+12);
    if(n>MSB_MAX || n<MSB_SAMPLE_OFF+SMP_HEADER || master>1023 ||
       size!=MASHINA_INNER_HEADER+sizeof(persist_t)+n)return 0;
    persist_t p;memcpy(&p,b+MASHINA_INNER_HEADER,sizeof p);
    if(p.magic!=PERSIST_MAGIC || p.lowcut>2u)return 0;
    memcpy(web_msb_file,b+MASHINA_INNER_HEADER+sizeof p,n);
    web_master_adc=master;
    if(!mashina_init() || !settings_import(&p,sizeof p))return 0;
    panel_init();prefs_update();persist_saved=p;persist_pending=0;
    return restore_msb(n);
}
