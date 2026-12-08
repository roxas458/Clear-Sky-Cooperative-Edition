#pragma once

// A level owns this state. Late callbacks from its loading queue cannot
// reopen a stopped world; the next CLevel starts with a fresh state.
class CstHudWorld {
    enum class Phase { New, Loading, Ready, Reloading, Stopped };
    inline static bool application_ended_ = false;
    Phase phase_ = Phase::New;

public:
    void begin_load() { if (phase_ == Phase::New) phase_ = Phase::Loading; }
    void finish_load() { if (phase_ == Phase::Loading) phase_ = Phase::Ready; }
    void begin_reload() { if (phase_ == Phase::Ready) phase_ = Phase::Reloading; }
    void finish_reload() { if (phase_ == Phase::Reloading) phase_ = Phase::Ready; }
    void stop() { phase_ = Phase::Stopped; }
    static void end_app() { application_ended_ = true; }
    bool ready() const { return !application_ended_ && phase_ == Phase::Ready; }
    // A native frame may run during loading callbacks. Do not recreate
    // transient peers, apply A-Life snapshots or publish old actor state.
    bool replication_blocked() const {
        return application_ended_ || phase_ == Phase::Loading ||
            phase_ == Phase::Reloading || phase_ == Phase::Stopped;
    }
};

// Defined by the xrGame translation unit that owns the shared HUD font.
void cst_release_hud();
