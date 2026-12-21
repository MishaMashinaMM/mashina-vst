/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include <atomic>
#include <cstdint>
#include <mutex>

struct PanelFrame {
    uint16_t pixels[240*240]{};
    uint32_t draws=0, buttons=0, dimButtons=0, keys=0, dimKeys=0;
};
enum PanelAction : uint32_t { PanelButtons, PanelKeys, PanelEncoder, PanelMaster };
struct PanelEvent { uint32_t action, role; int32_t value; };

// Single editor producer, single DSP consumer. GUI never calls firmware.
// No GUI lock acquisition can block the audio callback.
class PanelBridge {
    static constexpr unsigned capacity=512;
    PanelEvent events[capacity]{};
    std::atomic<unsigned> head{0}, tail{0};
    std::mutex frameMutex;
    PanelFrame latest;
public:
    std::atomic<bool> visible{false};
    std::atomic<int> master{700};
    std::atomic<unsigned> generation{0};
    std::atomic<bool> releaseInputs{false};
    bool send(PanelEvent event) {
        unsigned h=head.load(std::memory_order_relaxed);
        unsigned next=(h+1)%capacity;
        if(next==tail.load(std::memory_order_acquire)) {
            // Release held controls on overflow, rather than leave a stuck note.
            releaseInputs.store(true,std::memory_order_release);
            return false;
        }
        events[h]=event;
        head.store(next,std::memory_order_release);
        return true;
    }
    bool pop(PanelEvent& event) {
        unsigned t=tail.load(std::memory_order_relaxed);
        if(t==head.load(std::memory_order_acquire))return false;
        event=events[t];tail.store((t+1)%capacity,std::memory_order_release);
        return true;
    }
    void clear() {tail.store(head.load(std::memory_order_acquire),std::memory_order_release);}
    template<class Read> void publish(Read read) {
        if(frameMutex.try_lock()) { read(latest);frameMutex.unlock(); }
    }
    void copy(PanelFrame& dest) {std::lock_guard<std::mutex> lock(frameMutex);dest=latest;}
};
