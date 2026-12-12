#pragma once
#include <cstdint>

// A level owns this state. Late callbacks from its loading queue cannot
// reopen a stopped world; the next CLevel starts with a fresh state.
class CstHudWorld {
    enum class Phase { New, Loading, Ready, Reloading, AwaitingActor, Stopped };
    inline static bool application_ended_ = false;
    Phase phase_ = Phase::New;
    // The local serial is assigned at the end of CActor::net_Spawn.
    // Addresses and object IDs may both be reused by a quickload.
    std::uint64_t retired_ = 0;

public:
    void begin_load() { if (phase_ == Phase::New) phase_ = Phase::Loading; }
    void finish_load() { if (phase_ == Phase::Loading) phase_ = Phase::Ready; }
    void begin_reload(std::uint64_t departing = 0) {
        if (phase_ != Phase::Ready && phase_ != Phase::AwaitingActor) return;
        if (departing > retired_) retired_ = departing;
        phase_ = Phase::Reloading;
    }
    // The simulator may return before the new client actor has spawned.
    void finish_reload() { if (phase_ == Phase::Reloading) phase_ = Phase::AwaitingActor; }
    bool observe_actor(bool native_ready, std::uint64_t incarnation) {
        if (application_ended_ || phase_ != Phase::AwaitingActor ||
            !native_ready || incarnation <= retired_) return false;
        phase_ = Phase::Ready;
        return true;
    }
    void stop() { phase_ = Phase::Stopped; }
    static void end_app() { application_ended_ = true; }
    bool ready() const { return !application_ended_ && phase_ == Phase::Ready; }
    // A native frame may run during loading callbacks. Do not recreate
    // transient peers, apply A-Life snapshots or publish old actor state.
    bool replication_blocked() const {
        return !ready();
    }
};

// Defined by the xrGame translation unit that owns the shared HUD font.
void cst_release_hud();
