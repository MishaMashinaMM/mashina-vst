/* SPDX-License-Identifier: GPL-3.0-only */
#include "../src/firmware_module.c"
#include <assert.h>
#include <stdio.h>

static void tick(void){for(unsigned i=0;i<4;i++)web_render(1024);}
static void setup(void) {
    assert(mashina_init());
    // Distinct real sounds across all six tracks, including a real FM6 preset.
    uint32_t fm=0;
    for(uint32_t i=0;i<LIB_SLOTS;i++)if(web_lib_factory_engine(i)==ENGI_FM6){fm=i;break;}
    assert(web_lib_factory_engine(fm)==ENGI_FM6);
    for(uint32_t k=0;k<NTRK;k++) {
        assert(web_mpr_assign(k,k==5?UP_SLOTS+fm:UP_SLOTS+k)==0);
        tick();
        trk[k].p[P_MUTE]=(k==2);
        trk[k].p[P_ATK]=(int16_t)(10+k);
        midi_rx[k]=(uint8_t)(k+2);
        midi_fixed_vel[k]=(uint8_t)(71+k);
        midi_zone[k][Z_NOTE_MIN]=(uint8_t)(25+k);
        midi_zone[k][Z_NOTE_MAX]=(uint8_t)(92+k);
        midi_zone[k][Z_VEL_MIN]=(uint8_t)(10+k);
        midi_zone[k][Z_VEL_MAX]=(uint8_t)(100+k);
    }
    song.sel=5;
    for(uint32_t k=0;k<UP_SLOTS;k++) {
        char name[13];snprintf(name,sizeof name,"USER%02u",k+1);
        trk[5].p[P_ATK]=(int16_t)(k+1);
        assert(up_store(k,name)==0);
    }
    for(uint32_t k=0;k<FLAT_PROJECT_COUNT;k++) {
        char name[13];snprintf(name,sizeof name,"PROJECT%02u",k+1);
        trk[0].p[P_ATK]=(int16_t)(k+1);
        assert(flat_live_save(k,name)==0);
    }
    // Changes made AFTER SAVE must survive the FLP as well.
    trk[0].p[P_ATK]=63;
    trk[5].p[P_ATK]=42;
    global_eq_on=1;global_eq_gain[0]=7;
    assert(render_half_set(0,RATE_11K));
    render_rate_fallback=RATE_FB_OFF;
    web_master(333);tick();
}
int main(int argc,char** argv) {
    assert(argc==3);
    if(!strcmp(argv[1],"save") || !strcmp(argv[1],"mfb-save")){
        setup();int mfb=!strcmp(argv[1],"mfb-save");
        uint32_t n=mfb?mashina_mfb_capture():mashina_state_capture();assert(n>0);
        FILE* f=fopen(argv[2],"wb");assert(f);assert(fwrite(mfb?mashina_mfb_raw:mashina_state_raw,1,n,f)==n);fclose(f);
        printf("PASS: captured all 27 projects, 32 FM6 USER presets, six active tracks and unsaved edits (%u bytes)\n",n);
        return 0;
    }
    FILE* f=fopen(argv[2],"rb");assert(f);
    int mfb=strncmp(argv[1],"mfb-",4)==0;
    int sparse=!strcmp(argv[1],"mfb-sparse");
    size_t n=fread(mfb?mashina_mfb_raw:mashina_state_raw,1,mfb?sizeof mashina_mfb_raw:sizeof mashina_state_raw,f);
    assert(feof(f));fclose(f);
    if(!strcmp(argv[1],"mfb-bad")){
        mashina_mfb_raw[n-1]^=1;
        assert(!mashina_mfb_restore((uint32_t)n,777));
        puts("PASS: firmware restore rejected corrupted MFB");return 0;
    }
    if(mfb)assert(mashina_mfb_restore((uint32_t)n,777));
    else {
        assert(!mashina_state_restore(1));
        assert(mashina_state_restore((uint32_t)n));
    }
    assert(proj_cur==26 && song.sel==5);
    assert(trk[0].p[P_ATK]==63 && trk[5].p[P_ATK]==42);
    assert(global_eq_on && global_eq_gain[0]==7);
    assert(render_half_request[0]==RATE_11K && render_rate_fallback==RATE_FB_OFF);
    assert(web_master_adc==(mfb?777u:333u));
    for(uint32_t k=0;k<NTRK;k++) {
        assert(trk[k].p[P_MUTE]==(k==2));
        assert(midi_rx[k]==k+2 && midi_fixed_vel[k]==71+k);
        assert(midi_zone[k][Z_NOTE_MIN]==25+k && midi_zone[k][Z_NOTE_MAX]==92+k);
        assert(midi_zone[k][Z_VEL_MIN]==10+k && midi_zone[k][Z_VEL_MAX]==100+k);
    }
    for(uint32_t k=0;k<UP_SLOTS;k++) {
        if(sparse && k==0){assert(!up_used(k));continue;}
        char name[13],expected[13];up_name(k,name);
        snprintf(expected,sizeof expected,"USER%02u",k+1);
        assert(up_used(k) && !strcmp(name,expected));
        assert(up_engine(k)==ENGI_FM6 && up_value(up_rec(k),P_ATK)==(int16_t)(k+1));
        uint8_t pk[FM6_PACKED];assert(upf_get(k,pk)==0);
    }
    for(uint32_t k=0;k<FLAT_PROJECT_COUNT;k++) {
        if(sparse && k==0){assert(!flat_live_name(k,(char[13]){0}));continue;}
        char name[13],expected[13];assert(flat_live_name(k,name));
        snprintf(expected,sizeof expected,"PROJECT%02u",k+1);assert(!strcmp(name,expected));
        assert(!flat_live_load(k) && trk[0].p[P_ATK]==(int16_t)(k+1));
    }
    puts("PASS: fresh firmware restored all slots, FM6 USERs, live unsaved settings, MIDI zones, 11K and master");
}
