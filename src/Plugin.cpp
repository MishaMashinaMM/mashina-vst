/* SPDX-License-Identifier: GPL-3.0-only */
#include "DistrhoPlugin.hpp"
#include "engine.h"
#include "Resampler.hpp"
#include "Panel.hpp"
#include <atomic>
#include <algorithm>
#include <cmath>

START_NAMESPACE_DISTRHO
class MashinaPlugin final : public Plugin {
    MashinaEngine* engine=nullptr;
    Resampler resampler;
    std::atomic<unsigned> slot{33},rate{0};
    unsigned loadedSlot=33,loadedRate=0;
    unsigned panelDelay=0, screenDelay=0;
    PanelBridge panel;
    void snapshot() {
        panel.publish([&](PanelFrame& f) {mashina_engine_panel_frame(engine,f.pixels,&f.draws,&f.buttons,&f.dimButtons,&f.keys,&f.dimKeys);});
    }
    bool pull(float* l,float* r,uint32_t n) {
        if(panel.releaseInputs.exchange(false,std::memory_order_acq_rel)) {
            panel.clear();
            mashina_engine_panel_event(engine,PanelButtons,0,0);
            mashina_engine_panel_event(engine,PanelKeys,0,0);
        }
        // A very quick press+release still gets multiple firmware input scans.
        while(n) {
            if(!panelDelay) {
                PanelEvent e;
                if(panel.pop(e)) {
                    if(!mashina_engine_panel_event(engine,e.action,e.role,e.value))return false;
                    panelDelay=192;
                }
            }
            const uint32_t k=panelDelay?std::min(n,panelDelay):n;
            if(!mashina_engine_render(engine,l,r,k))return false;
            if(panelDelay)panelDelay-=k;
            n-=k;l+=k;r+=k;
            screenDelay+=k;
            if(screenDelay>=1323) {
                screenDelay=0;
                if(panel.visible.load(std::memory_order_relaxed))snapshot();
            }
        }
        return true;
    }
public:
    MashinaPlugin():Plugin(2,0,0) {
        if(!isDummyInstance()) engine=mashina_engine_create();
        resampler.setRate(getSampleRate());
        if(engine)snapshot();
    }
    PanelBridge& panelBridge(){return panel;}
    ~MashinaPlugin() override { mashina_engine_destroy(engine); }
protected:
    const char* getLabel() const override {return "MASHINA";}
    const char* getMaker() const override {return "Misha Mashina";}
    const char* getLicense() const override {return "GPL-3.0-only";}
    const char* getHomePage() const override {return DISTRHO_PLUGIN_URI;}
    uint32_t getVersion() const override {return d_version(0,2,0);}
    void initParameter(uint32_t i,Parameter& p) override {
        p.hints=kParameterIsInteger|kParameterIsAutomatable;
        if(i==0){
            p.name="Factory preset";p.symbol="factory";p.ranges.min=33;p.ranges.max=128;p.ranges.def=33;
        }else{
            p.name="Synthesis rate";p.symbol="rate";p.ranges.min=0;p.ranges.max=2;p.ranges.def=0;
        }
    }
    float getParameterValue(uint32_t i) const override {
        return static_cast<float>(i==0?slot.load():rate.load());
    }
    void setParameterValue(uint32_t i,float v) override {
        if(!std::isfinite(v))return;
        if(i==0)slot.store(static_cast<unsigned>(std::lround(std::max(33.f,std::min(128.f,v)))));
        if(i==1)rate.store(static_cast<unsigned>(std::lround(std::max(0.f,std::min(2.f,v)))));
    }
    void activate() override {resampler.reset();mashina_engine_panic(engine);}
    void deactivate() override {mashina_engine_panic(engine);}
    void sampleRateChanged(double sr) override {resampler.setRate(sr);}
    void run(const float**,float** out,uint32_t frames,const MidiEvent* events,uint32_t count) override {
        // Every buffer is initialized, even on a failed module or invalid event.
        std::fill(out[0],out[0]+frames,0.f);std::fill(out[1],out[1]+frames,0.f);
        if(!engine)return;
        const auto s=slot.load();
        if(s!=loadedSlot && mashina_engine_preset(engine,s)) loadedSlot=s;
        const auto q=rate.load();
        if(q!=loadedRate && mashina_engine_rate(engine,q)) loadedRate=q;
        uint32_t cursor=0;
        auto render=[&](uint32_t end) {
            end=std::max(cursor,std::min(end,frames));
            if(!resampler.render(out[0]+cursor,out[1]+cursor,end-cursor,
              [&](float* l,float* r,uint32_t n){return pull(l,r,n);})) {
                std::fill(out[0]+cursor,out[0]+frames,0.f);
                std::fill(out[1]+cursor,out[1]+frames,0.f);
                return false;
            }
            cursor=end;return true;
        };
        for(uint32_t i=0;i<count;++i) {
            const auto& e=events[i];
            if(e.frame>=frames || e.size<1 || e.size>3)continue;
            const uint8_t* m=e.data;
            if(m[0]<0x80 || m[0]>=0xf0)continue;
            if(!render(e.frame))return;
            if(!mashina_engine_midi(engine,m[0],e.size>1?m[1]:0,e.size>2?m[2]:0))
                mashina_engine_panic(engine);
        }
        render(frames);
    }
};
PanelBridge* getMashinaPanel(void* instance) {
    if(!instance)return nullptr;
    return &static_cast<MashinaPlugin*>(static_cast<Plugin*>(instance))->panelBridge();
}
Plugin* createPlugin(){return new MashinaPlugin();}
END_NAMESPACE_DISTRHO
