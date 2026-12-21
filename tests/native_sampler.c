/* SPDX-License-Identifier: GPL-3.0-only */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include "../src/firmware_module.c"
static double play(uint32_t status,uint32_t note){
    ud_panic(&ud_device);ring_r=ring_w;
    assert(web_midi(status,note,100));
    double energy=0;
    for(int j=0;j<24;j++){
        web_render(512);
        for(int i=0;i<512;i++){assert(isfinite(out_l[i])&&isfinite(out_r[i]));energy+=out_l[i]*out_l[i]+out_r[i]*out_r[i];}
    }
    return energy;
}
static void write_file(const char *path,const void *b,uint32_t n){
    FILE *f=fopen(path,"wb");assert(f&&n&&fwrite(b,1,n,f)==n);fclose(f);
}
static uint32_t read_file(const char *path,void *b,uint32_t cap){
    FILE *f=fopen(path,"rb");assert(f);uint32_t n=fread(b,1,cap,f);assert(n&&fgetc(f)==EOF);fclose(f);return n;
}
int main(int argc,char **argv){
    assert(argc>=2);
    if(!strcmp(argv[1],"capture")){
        assert(argc==4 && mashina_init());
        assert(web_ud_library_read(0)==UDL_OK);
        assert(web_ud_saved_rx(0)==1 && web_ud_saved_rx(1)==2);
        for(uint32_t i=0;i<32;i++)assert(web_ud_smp_length(i)>0);
        printf("notes %u, %u\n",ud_track_kit(&ud_device,0)->pad[0].note,ud_track_kit(&ud_device,1)->pad[0].note);
        double e0=play(0x90,ud_track_kit(&ud_device,0)->pad[0].note);
        double e1=play(0x91,ud_track_kit(&ud_device,1)->pad[0].note);
        printf("energy %f %f\n",e0,e1);assert(e0>.001 && e1>.001);
        // Actual device panel: SEL switches group, SEQ browses and PLAY auditions.
        uint32_t selected=ud_device.selected;
        web_buttons(1u<<1);web_render(1024);web_buttons(0);web_render(1024);
        assert(ud_device.selected==(selected^1u));
        web_buttons(1u<<9);web_render(1024);web_buttons(0);web_render(1024);
        assert(ud_ui_page==UDUI_SEQ);
        web_buttons(1u<<10);web_render(1024);web_buttons(0);web_render(1024);
        assert(ud_preview_active(&ud_device));
        web_buttons(1u<<10);web_render(1024);web_buttons(0);web_render(1024);
        assert(!ud_preview_active(&ud_device));
        web_buttons(1u<<11);web_render(1024);web_buttons(0);web_render(1024);
        assert(cm_ui_open);
        web_buttons(1u<<11);web_render(1024);web_buttons(0);web_render(1024);
        assert(!cm_ui_open);
        // Test all 32 physical pad routes via their MIDI mappings.
        for(unsigned g=0;g<2;g++)
            for(unsigned pad=0;pad<16;pad++)
                assert(play(0x90+g,36+pad)>.001);
        puts("PASS: SEL, SEQ, PLAY, REC and all 32 MIDI pads");
        assert(web_ud_track_rx(1,9)==0);
        web_master(830);
        uint32_t n=mashina_msb_capture();
        write_file(argv[2],web_msb_file,n);
        n=mashina_state_capture();write_file(argv[3],mashina_state_raw,n);
        puts("PASS: starter bank, real MIDI both groups, unsaved state captured");
    }else if(!strcmp(argv[1],"msb")){
        assert(argc==4);
        uint32_t n=read_file(argv[2],web_msb_file,MSB_MAX);
        assert(mashina_msb_restore(n,700));
        uint32_t z=mashina_msb_capture();assert(z==n);
        write_file(argv[3],web_msb_file,z);
        puts("PASS: exact firmware MSB restoration and recapture");
    }else if(!strcmp(argv[1],"state")){
        assert(argc==4);
        uint32_t n=read_file(argv[2],mashina_state_raw,MASHINA_STATE_MAX);
        assert(mashina_state_restore(n));
        assert(web_ud_saved_rx(1)==9 && web_master_adc==830);
        assert(play(0x98,ud_track_kit(&ud_device,1)->pad[0].note)>.001);
        write_file(argv[3],web_msb_file,mashina_msb_capture());
        puts("PASS: DAW state, routing and volume restored");
    }else{
        assert(argc==3);
        uint32_t n=read_file(argv[2],web_msb_file,MSB_MAX);
        web_msb_file[n-1]^=1;
        assert(!mashina_msb_restore(n,700));
        puts("PASS: corrupted MSB rejected");
    }
}
