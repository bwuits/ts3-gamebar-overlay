#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace ts3overlay {

enum class SpeakState : uint8_t {
    Idle = 0,
    Talking = 1,
    Whispering = 2,
    Muted = 3
};

struct SpeakerEntry {
    uint64_t serverConnectionHandlerID = 0;
    uint16_t clientID = 0;
    std::wstring displayName;
    SpeakState state = SpeakState::Idle;
    uint64_t lastUpdatedMs = 0;
};

struct OverlayConfig {
    // Window placement & dimensions
    int posX = 24;
    int posY = 24;
    int width = 260;
    int rowHeight = 32;
    int padding = 10;
    int maxVisibleSpeakers = 8;

    // Appearance (0xAARRGGBB)
    uint32_t backgroundColor = 0xC814161A;
    uint32_t borderColor = 0x60FFFFFF;
    uint32_t talkingColor = 0xFF2ECC71;      // Green for normal voice
    uint32_t whisperColor = 0xFFFF9F1C;      // Amber/Orange for whisper
    uint32_t whisperTextColor = 0xFFFFD166;  // Warm tint for whisper names
    uint32_t textColor = 0xFFF2F4F8;
    uint32_t mutedColor = 0xFF7D8590;

    // Behavior
    uint8_t windowOpacity = 230;             // 0..255
    bool showWhisperBadge = true;
    bool clickThrough = true;
    bool showWhenEmpty = false;
    bool autoHideInactive = true;
    uint32_t inactiveTimeoutMs = 1500;
};

} // namespace ts3overlay
