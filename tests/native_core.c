/* SPDX-License-Identifier: GPL-3.0-only */
#include "../src/firmware_module.c"
#include <assert.h>
#include <math.h>

static double render_energy(uint32_t frames)
{
    double sum=0;
    while(frames) {
        uint32_t n=frames>127?127:frames;
        web_render(n);
        for (uint32_t i=0;i<n;++i) {
            assert(isfinite(out_l[i]) && isfinite(out_r[i]));
            assert(fabsf(out_l[i])<=1.01f && fabsf(out_r[i])<=1.01f);
            sum += (double)out_l[i]*out_l[i]+(double)out_r[i]*out_r[i];
        }
        frames-=n;
    }
    return sum;
}
int main(void)
{
    assert(mashina_init());
    assert(web_sample_rate()==44100);
    assert(web_lib_slots()==96);
    for(uint32_t slot=33;slot<=128;++slot) assert(mashina_preset(slot));
    assert(mashina_preset(33));
    for(uint32_t mode=0;mode<3;++mode) {
        mashina_panic();render_energy(2048);
        assert(mashina_rate(mode));
        assert(web_midi(0x90,60,100));
        double energy=render_energy(22050);
        printf("rate %u energy %.6f\n", mode, energy);
        assert(energy>0.001);
        assert(web_midi(0x80,60,0));
        render_energy(44100);
    }
    uint32_t before=web_screen_draws();
    web_buttons(1u<<B_EDIT);render_energy(2048);
    web_buttons(0);render_energy(2048);
    assert(web_screen_draws()>before);
    assert(!ui.home && PAGES[ui.page].fam==FAM_EDIT);
    web_buttons(1u<<B_HOME);render_energy(2048);
    web_buttons(0);render_energy(2048);
    assert(ui.home);
    puts("PASS: real panel EDIT/HOME navigation and LCD redraw");
    puts("PASS: actual firmware, 96 factory slots, MIDI and all three rates");
    return 0;
}
