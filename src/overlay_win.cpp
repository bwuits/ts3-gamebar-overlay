#include "overlay_win.h"

#include <atomic>
#include <chrono>
#include <mutex>
#include <thread>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <Windows.h>
#include <dwmapi.h>
#pragma comment(lib, "dwmapi.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "user32.lib")
#endif

namespace ts3overlay {

namespace {

#ifdef _WIN32
constexpr wchar_t kWindowClassName[] = L"TS3GameBarOverlayClass";
constexpr wchar_t kWindowTitle[] = L"TS3 Game Bar Overlay";
constexpr UINT kMsgSpeakersUpdated = WM_APP + 1;
constexpr UINT kMsgConfigUpdated = WM_APP + 2;
constexpr UINT_PTR kTimerAutoHide = 1;
constexpr COLORREF kColorKey = RGB(0, 0, 1);

uint64_t SteadyNowMs() {
    using namespace std::chrono;
    return static_cast<uint64_t>(
        duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count());
}

COLORREF ToColorRef(uint32_t argb) {
    const BYTE r = static_cast<BYTE>((argb >> 16) & 0xFF);
    const BYTE g = static_cast<BYTE>((argb >> 8) & 0xFF);
    const BYTE b = static_cast<BYTE>(argb & 0xFF);
    return RGB(r, g, b);
}

void DrawRoundedPanel(HDC hdc, const RECT& rect, int radius, COLORREF fill, COLORREF border) {
    HBRUSH brush = CreateSolidBrush(fill);
    HPEN pen = CreatePen(PS_SOLID, 1, border);
    HGDIOBJ oldBrush = SelectObject(hdc, brush);
    HGDIOBJ oldPen = SelectObject(hdc, pen);

    RoundRect(hdc, rect.left, rect.top, rect.right, rect.bottom, radius, radius);

    SelectObject(hdc, oldBrush);
    SelectObject(hdc, oldPen);
    DeleteObject(brush);
    DeleteObject(pen);
}

void DrawStatusDot(HDC hdc, int cx, int cy, int radius, COLORREF color) {
    HBRUSH brush = CreateSolidBrush(color);
    HPEN pen = CreatePen(PS_SOLID, 1, color);
    HGDIOBJ oldBrush = SelectObject(hdc, brush);
    HGDIOBJ oldPen = SelectObject(hdc, pen);

    Ellipse(hdc, cx - radius, cy - radius, cx + radius, cy + radius);

    SelectObject(hdc, oldBrush);
    SelectObject(hdc, oldPen);
    DeleteObject(brush);
    DeleteObject(pen);
}
#endif

} // namespace

struct OverlayWindow::Impl {
    std::mutex mutex;
    OverlayConfig config;
    std::vector<SpeakerEntry> speakers;
    std::atomic<bool> running{false};
    std::thread thread;

#ifdef _WIN32
    HWND hwnd = nullptr;
    HFONT fontName = nullptr;
    HFONT fontBadge = nullptr;

    void CreateFonts() {
        fontName = CreateFontW(
            -14, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
            DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
            CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Segoe UI");
        fontBadge = CreateFontW(
            -10, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
            DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
            CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Segoe UI");
    }

    void DestroyFonts() {
        if (fontName) {
            DeleteObject(fontName);
            fontName = nullptr;
        }
        if (fontBadge) {
            DeleteObject(fontBadge);
            fontBadge = nullptr;
        }
    }

    void ResizeToContent(size_t speakerCount) {
        OverlayConfig cfg;
        {
            std::lock_guard<std::mutex> lock(mutex);
            cfg = config;
        }

        if (speakerCount == 0 && !cfg.showWhenEmpty) {
            ShowWindow(hwnd, SW_HIDE);
            return;
        }

        const int rows = speakerCount > 0 ? static_cast<int>(speakerCount) : 1;
        const int height = cfg.padding * 2 + rows * cfg.rowHeight;
        SetWindowPos(
            hwnd, HWND_TOPMOST, cfg.posX, cfg.posY, cfg.width, height,
            SWP_NOACTIVATE | SWP_SHOWWINDOW);
    }

    void Render(HDC hdc, const RECT& clientRect) {
        OverlayConfig cfg;
        std::vector<SpeakerEntry> snapshot;
        {
            std::lock_guard<std::mutex> lock(mutex);
            cfg = config;
            snapshot = speakers;
        }

        // Fill chroma color-key background for crisp transparent rounded corners.
        HBRUSH keyBrush = CreateSolidBrush(kColorKey);
        FillRect(hdc, &clientRect, keyBrush);
        DeleteObject(keyBrush);

        if (snapshot.empty() && !cfg.showWhenEmpty) {
            return;
        }

        DrawRoundedPanel(
            hdc, clientRect, 14,
            ToColorRef(cfg.backgroundColor),
            ToColorRef(cfg.borderColor));

        SetBkMode(hdc, TRANSPARENT);

        if (snapshot.empty()) {
            RECT textRect = clientRect;
            textRect.left += cfg.padding;
            textRect.right -= cfg.padding;
            SetTextColor(hdc, ToColorRef(cfg.mutedColor));
            SelectObject(hdc, fontName);
            DrawTextW(hdc, L"No active speakers", -1, &textRect,
                      DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS);
            return;
        }

        int y = cfg.padding;
        for (const auto& speaker : snapshot) {
            const bool isWhisper = speaker.state == SpeakState::Whispering;
            const bool isMuted = speaker.state == SpeakState::Muted;

            COLORREF dotColor = ToColorRef(cfg.talkingColor);
            COLORREF nameColor = ToColorRef(cfg.textColor);
            if (isWhisper) {
                dotColor = ToColorRef(cfg.whisperColor);
                nameColor = ToColorRef(cfg.whisperTextColor);
            } else if (isMuted) {
                dotColor = ToColorRef(cfg.mutedColor);
                nameColor = ToColorRef(cfg.mutedColor);
            }

            const int centerY = y + cfg.rowHeight / 2;
            DrawStatusDot(hdc, cfg.padding + 8, centerY, 5, dotColor);

            RECT nameRect{
                cfg.padding + 22,
                y,
                clientRect.right - cfg.padding - (isWhisper && cfg.showWhisperBadge ? 68 : 0),
                y + cfg.rowHeight
            };

            SetTextColor(hdc, nameColor);
            SelectObject(hdc, fontName);
            DrawTextW(hdc, speaker.displayName.c_str(), -1, &nameRect,
                      DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS);

            if (isWhisper && cfg.showWhisperBadge) {
                RECT badgeRect{
                    clientRect.right - cfg.padding - 62,
                    centerY - 9,
                    clientRect.right - cfg.padding,
                    centerY + 9
                };
                DrawRoundedPanel(
                    hdc, badgeRect, 8,
                    ToColorRef(cfg.whisperColor),
                    ToColorRef(cfg.whisperColor));
                SetTextColor(hdc, RGB(20, 22, 26));
                SelectObject(hdc, fontBadge);
                DrawTextW(hdc, L"WHISPER", -1, &badgeRect,
                          DT_SINGLELINE | DT_VCENTER | DT_CENTER);
            }

            y += cfg.rowHeight;
        }
    }

    static LRESULT CALLBACK WindowProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
        Impl* self = reinterpret_cast<Impl*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));

        switch (msg) {
        case WM_NCCREATE: {
            auto* cs = reinterpret_cast<CREATESTRUCTW*>(lParam);
            self = static_cast<Impl*>(cs->lpCreateParams);
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
            return DefWindowProcW(hwnd, msg, wParam, lParam);
        }
        case kMsgSpeakersUpdated:
            if (self) {
                size_t count = 0;
                {
                    std::lock_guard<std::mutex> lock(self->mutex);
                    count = self->speakers.size();
                }
                self->ResizeToContent(count);
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            return 0;
        case kMsgConfigUpdated:
            if (self) {
                OverlayConfig cfg;
                size_t count = 0;
                {
                    std::lock_guard<std::mutex> lock(self->mutex);
                    cfg = self->config;
                    count = self->speakers.size();
                }
                LONG_PTR exStyle = GetWindowLongPtrW(hwnd, GWL_EXSTYLE);
                if (cfg.clickThrough) {
                    exStyle |= WS_EX_TRANSPARENT;
                } else {
                    exStyle &= ~WS_EX_TRANSPARENT;
                }
                SetWindowLongPtrW(hwnd, GWL_EXSTYLE, exStyle);
                SetLayeredWindowAttributes(hwnd, kColorKey, cfg.windowOpacity, LWA_COLORKEY | LWA_ALPHA);
                self->ResizeToContent(count);
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            return 0;
        case WM_TIMER:
            if (self && wParam == kTimerAutoHide) {
                bool changed = false;
                size_t count = 0;
                {
                    std::lock_guard<std::mutex> lock(self->mutex);
                    if (self->config.autoHideInactive && !self->speakers.empty()) {
                        const uint64_t now = SteadyNowMs();
                        const uint64_t timeout = self->config.inactiveTimeoutMs;
                        for (auto it = self->speakers.begin(); it != self->speakers.end();) {
                            if (now > it->lastUpdatedMs && (now - it->lastUpdatedMs) > timeout) {
                                it = self->speakers.erase(it);
                                changed = true;
                            } else {
                                ++it;
                            }
                        }
                    }
                    count = self->speakers.size();
                }
                if (changed) {
                    self->ResizeToContent(count);
                    InvalidateRect(hwnd, nullptr, FALSE);
                }
            }
            return 0;
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hwnd, &ps);
            RECT clientRect;
            GetClientRect(hwnd, &clientRect);
            if (self) {
                self->Render(hdc, clientRect);
            }
            EndPaint(hwnd, &ps);
            return 0;
        }
        case WM_ERASEBKGND:
            return 1;
        case WM_DESTROY:
            KillTimer(hwnd, kTimerAutoHide);
            PostQuitMessage(0);
            return 0;
        default:
            return DefWindowProcW(hwnd, msg, wParam, lParam);
        }
    }

    void RunLoop() {
        HINSTANCE instance = GetModuleHandleW(nullptr);

        WNDCLASSEXW wc{};
        wc.cbSize = sizeof(wc);
        wc.lpfnWndProc = &Impl::WindowProc;
        wc.hInstance = instance;
        wc.lpszClassName = kWindowClassName;
        wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        RegisterClassExW(&wc);

        DWORD exStyle = WS_EX_LAYERED | WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE;
        if (config.clickThrough) {
            exStyle |= WS_EX_TRANSPARENT;
        }

        hwnd = CreateWindowExW(
            exStyle,
            kWindowClassName,
            kWindowTitle,
            WS_POPUP,
            config.posX,
            config.posY,
            config.width,
            config.padding * 2 + config.rowHeight,
            nullptr,
            nullptr,
            instance,
            this);

        if (!hwnd) {
            running = false;
            return;
        }

        CreateFonts();
        SetLayeredWindowAttributes(hwnd, kColorKey, config.windowOpacity, LWA_COLORKEY | LWA_ALPHA);

        // Exclude from Aero peek / ensure crisp compositing alongside Windows Game Bar.
        BOOL disableTransitions = TRUE;
        DwmSetWindowAttribute(hwnd, DWMWA_TRANSITIONS_FORCEDISABLED, &disableTransitions, sizeof(disableTransitions));

        ResizeToContent(0);
        SetTimer(hwnd, kTimerAutoHide, 250, nullptr);

        MSG msg;
        while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }

        DestroyFonts();
        hwnd = nullptr;
        running = false;
        UnregisterClassW(kWindowClassName, instance);
    }
#endif
};

OverlayWindow::~OverlayWindow() {
    Stop();
    delete impl_;
    impl_ = nullptr;
}

bool OverlayWindow::Start(const OverlayConfig& config) {
    if (impl_ && impl_->running) {
        return true;
    }

    if (!impl_) {
        impl_ = new Impl();
    }

    {
        std::lock_guard<std::mutex> lock(impl_->mutex);
        impl_->config = config;
    }

    impl_->running = true;
#ifdef _WIN32
    impl_->thread = std::thread([this]() { impl_->RunLoop(); });
#endif
    return true;
}

void OverlayWindow::Stop() {
    if (!impl_) {
        return;
    }

#ifdef _WIN32
    if (impl_->hwnd) {
        PostMessageW(impl_->hwnd, WM_CLOSE, 0, 0);
    }
    if (impl_->thread.joinable()) {
        impl_->thread.join();
    }
#endif
    impl_->running = false;
}

void OverlayWindow::SetSpeakers(std::vector<SpeakerEntry> speakers) {
    if (!impl_) {
        return;
    }

    {
        std::lock_guard<std::mutex> lock(impl_->mutex);
        impl_->speakers = std::move(speakers);
    }

#ifdef _WIN32
    if (impl_->hwnd) {
        PostMessageW(impl_->hwnd, kMsgSpeakersUpdated, 0, 0);
    }
#endif
}

void OverlayWindow::UpdateConfig(const OverlayConfig& config) {
    if (!impl_) {
        return;
    }

    {
        std::lock_guard<std::mutex> lock(impl_->mutex);
        impl_->config = config;
    }

#ifdef _WIN32
    if (impl_->hwnd) {
        PostMessageW(impl_->hwnd, kMsgConfigUpdated, 0, 0);
    }
#endif
}

bool OverlayWindow::IsRunning() const {
    return impl_ && impl_->running;
}

} // namespace ts3overlay
