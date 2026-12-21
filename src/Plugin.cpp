/* SPDX-License-Identifier: GPL-3.0-only */
#include "DistrhoPlugin.hpp"
#include "engine.h"
#include "Resampler.hpp"
#include "Panel.hpp"
#include "StatePacket.hpp"
#include <vector>
#include <mutex>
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
    std::mutex engineMutex, stateMutex;
    std::vector<uint8_t> chunk;
    bool resetScreen=false;
    std::atomic<bool> audioInterrupted{false};
    void snapshot() {
        panel.publish([&](PanelFrame& f) {
            if(resetScreen){f.draws=0;resetScreen=false;}
            mashina_engine_panel_frame(engine,f.pixels,&f.draws,&f.buttons,&f.dimButtons,&f.keys,&f.dimKeys);
        });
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
    // VST2 getChunk/setChunk are host non-realtime operations. Keep the
    // returned memory alive per instance, and never block the audio thread
    // on the potentially expensive restore/packing work.
    intptr_t getChunk(void* ptr) {
        if(!ptr)return 0;
        *(void**)ptr=nullptr;
        try {
            std::lock_guard<std::mutex> stateLock(stateMutex);
            std::vector<uint8_t> raw(MASHINA_STATE_MAX);
            MashinaState::Params p;
            uint32_t n=0;
            {
                std::lock_guard<std::mutex> lock(engineMutex);
                if(!engine)return 0;
                p.slot=slot.load();p.rate=rate.load();
                p.loadedSlot=loadedSlot;p.loadedRate=loadedRate;
                n=mashina_engine_capture(engine,raw.data(),uint32_t(raw.size()));
            }
            std::vector<uint8_t> candidate;
            if(!n || !MashinaState::pack(raw.data(),n,p,candidate))return 0;
            chunk.swap(candidate);
            *(void**)ptr=chunk.data();
            return static_cast<intptr_t>(chunk.size());
        }catch(...){return 0;}
    }
    intptr_t setChunk(intptr_t size,const void* ptr) {
        if(size<=0 || size>MashinaState::MaxPacket || !ptr)return 0;
        try {
            std::lock_guard<std::mutex> stateLock(stateMutex);
            std::vector<uint8_t> raw;
            MashinaState::Params p;
            if(!MashinaState::unpack(ptr,static_cast<size_t>(size),raw,p))return 0;
            // Rebuild a fresh independent firmware instance on the host
            // thread; malformed data never replaces the sounding engine.
            MashinaEngine* next=mashina_engine_restore(raw.data(),uint32_t(raw.size()));
            if(!next)return 0;
            MashinaEngine* old;
            {
                std::lock_guard<std::mutex> lock(engineMutex);
                old=engine;engine=next;
                slot.store(p.slot);rate.store(p.rate);
                loadedSlot=p.loadedSlot;loadedRate=p.loadedRate;
                resampler.reset();panelDelay=screenDelay=0;
                panel.clear();panel.releaseInputs.store(true);
                panel.master.store(mashina_engine_master(next));
                resetScreen=true;snapshot();
                panel.generation.fetch_add(1,std::memory_order_release);
            }
            mashina_engine_destroy(old);
            return 1;
        }catch(...){return 0;}
    }
    bool exportMfb(std::vector<uint8_t>& bytes) {
        try {
            std::lock_guard<std::mutex> stateLock(stateMutex);
            bytes.resize(MASHINA_MFB_MAX);
            uint32_t n;
            {
                std::lock_guard<std::mutex> lock(engineMutex);
                n=mashina_engine_export_mfb(engine,bytes.data(),uint32_t(bytes.size()));
            }
            bytes.resize(n);return n!=0;
        }catch(...){return false;}
    }
    bool importMfb(const uint8_t* bytes,uint32_t size) {
        if(!bytes || !size || size>MASHINA_MFB_MAX)return false;
        try {
            std::lock_guard<std::mutex> stateLock(stateMutex);
            uint32_t master;
            {
                std::lock_guard<std::mutex> lock(engineMutex);
                master=mashina_engine_master(engine);
            }
            MashinaEngine* next=mashina_engine_import_mfb(bytes,size,master);
            if(!next)return false;
            MashinaEngine* old;
            {
                std::lock_guard<std::mutex> lock(engineMutex);
                old=engine;engine=next;
                // MFB doesn't carry host-only parameter requests: preserve
                // their controls without reapplying them over the live sound.
                loadedSlot=slot.load();loadedRate=rate.load();
                resampler.reset();panelDelay=screenDelay=0;
                panel.clear();panel.releaseInputs.store(true);
                panel.master.store(mashina_engine_master(next));
                resetScreen=true;snapshot();
                panel.generation.fetch_add(1,std::memory_order_release);
            }
            mashina_engine_destroy(old);
            return true;
        }catch(...){return false;}
    }
    ~MashinaPlugin() override { mashina_engine_destroy(engine); }
protected:
    const char* getLabel() const override {return "MASHINA";}
    const char* getMaker() const override {return "Misha Mashina";}
    const char* getLicense() const override {return "GPL-3.0-only";}
    const char* getHomePage() const override {return DISTRHO_PLUGIN_URI;}
    uint32_t getVersion() const override {return d_version(0,4,0);}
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
    void activate() override {std::lock_guard<std::mutex> lock(engineMutex);resampler.reset();mashina_engine_panic(engine);}
    void deactivate() override {std::lock_guard<std::mutex> lock(engineMutex);mashina_engine_panic(engine);}
    void sampleRateChanged(double sr) override {std::lock_guard<std::mutex> lock(engineMutex);resampler.setRate(sr);}
    void run(const float**,float** out,uint32_t frames,const MidiEvent* events,uint32_t count) override {
        // Every buffer is initialized, even on a failed module or invalid event.
        std::fill(out[0],out[0]+frames,0.f);std::fill(out[1],out[1]+frames,0.f);
        std::unique_lock<std::mutex> lock(engineMutex,std::try_to_lock);
        // A simultaneous host snapshot may briefly win this lock. Do not
        // block the realtime thread; return a silent block on contention.
        if(!lock.owns_lock()){audioInterrupted.store(true,std::memory_order_release);return;}
        if(!engine)return;
        // A note-off may have arrived during a skipped block. Prevent a
        // missed host event from leaving a voice stuck after a save.
        if(audioInterrupted.exchange(false,std::memory_order_acq_rel)){
            mashina_engine_panic(engine);resampler.reset();
        }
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
intptr_t mashinaGetChunk(void* instance,void* ptr) {
    return instance?static_cast<MashinaPlugin*>(static_cast<Plugin*>(instance))->getChunk(ptr):0;
}
intptr_t mashinaSetChunk(void* instance,intptr_t size,const void* ptr) {
    return instance?static_cast<MashinaPlugin*>(static_cast<Plugin*>(instance))->setChunk(size,ptr):0;
}
bool mashinaExportMfb(void* instance,std::vector<uint8_t>& bytes) {
    return instance && static_cast<MashinaPlugin*>(static_cast<Plugin*>(instance))->exportMfb(bytes);
}
bool mashinaImportMfb(void* instance,const uint8_t* bytes,uint32_t size) {
    return instance && static_cast<MashinaPlugin*>(static_cast<Plugin*>(instance))->importMfb(bytes,size);
}
Plugin* createPlugin(){return new MashinaPlugin();}
END_NAMESPACE_DISTRHO
