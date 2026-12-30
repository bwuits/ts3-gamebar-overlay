#pragma once

#include "config.h"

#include <vector>

namespace ts3overlay {

class OverlayWindow {
public:
    OverlayWindow() = default;
    ~OverlayWindow();

    OverlayWindow(const OverlayWindow&) = delete;
    OverlayWindow& operator=(const OverlayWindow&) = delete;

    // Spawns the dedicated Win32 message-loop thread and creates the layered overlay window.
    bool Start(const OverlayConfig& config);

    // Signals the overlay thread to exit and joins it cleanly.
    void Stop();

    // Thread-safe update of active speakers displayed in the overlay.
    void SetSpeakers(std::vector<SpeakerEntry> speakers);

    // Updates visual/behavior configuration at runtime.
    void UpdateConfig(const OverlayConfig& config);

    // Returns whether the overlay window thread is currently active.
    bool IsRunning() const;

private:
    struct Impl;
    Impl* impl_ = nullptr;
};

} // namespace ts3overlay
