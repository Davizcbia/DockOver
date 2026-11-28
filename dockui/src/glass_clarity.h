#pragma once
// The global Liquid Glass tint (Settings > Appearance > Liquid Glass, appearance.glassTint 0..100), as in macOS 27:
// one slider takes every glass surface from clear (0: the tuned glass exactly as Glass Studio set it) to tinted (100:
// macOS 27 "most opaque": the backdrop melts into a soft colour wash under a milky veil and the edge barely bends it).
//
// Every process that draws glass shares one value through a small named file mapping, so a drag in Settings shows in
// the Dock, the menu bar and the desktop widgets while it moves. Each process seeds the mapping from its settings when
// it loads them (Seed) and keeps its handle open, so the value lives while any of them runs. Settings publishes the
// value while dragging (Publish), which also broadcasts kMessageName; windows that draw glass repaint on it. The
// transform runs at the one GPU glass entry point (liquid_glass.cpp), after every role and surface tuning, and it is
// never written back: Glass Studio keeps editing the clear set.
#include <windows.h>

#include <algorithm>

#include "glass_params.h"

namespace dock::glassclarity {

constexpr const wchar_t* kMappingName = L"Local\\DockOverGlassTint";
constexpr const wchar_t* kMessageName = L"DockOverGlassTintChanged";

struct Shared {
    volatile LONG percent;  // 0..100
};

inline Shared* Map() {
    static Shared* const shared = [] {
        // Kept open for the life of the process on purpose: the value survives as long as any glass process runs.
        HANDLE h = CreateFileMappingW(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, sizeof(Shared), kMappingName);
        if (!h) return static_cast<Shared*>(nullptr);
        return static_cast<Shared*>(MapViewOfFile(h, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(Shared)));
    }();
    return shared;
}

inline LONG& LocalPercent() { static LONG value = 0; return value; }  // used when the mapping is unavailable

inline UINT Message() {
    static const UINT message = RegisterWindowMessageW(kMessageName);
    return message;
}

inline int Percent() {
    if (Shared* s = Map()) return std::clamp(static_cast<int>(InterlockedCompareExchange(&s->percent, 0, 0)), 0, 100);
    return std::clamp(static_cast<int>(LocalPercent()), 0, 100);
}
inline float Value() { return static_cast<float>(Percent()) / 100.0f; }

// From a process's own settings (startup and every reload). Returns true when the shared value changed.
inline bool Seed(int percent) {
    percent = std::clamp(percent, 0, 100);
    LocalPercent() = percent;
    Shared* s = Map();
    return s && InterlockedExchange(&s->percent, percent) != percent;
}

// Settings while the slider moves: set the value and ask every window to repaint.
inline void Publish(int percent) {
    Seed(percent);
    SendNotifyMessageW(HWND_BROADCAST, Message(), static_cast<WPARAM>(std::clamp(percent, 0, 100)), 0);
}

inline float Mix(float a, float b, float t) { return a + (b - a) * t; }

// Applies tint t (0..1) to a surface's parameters. settingsShader: the Settings window's glass shader, whose sidebar
// and capsule shapes read their veil from tint.r instead of the tint colour (settings_window.cpp SettingsGlass).
inline void Apply(GlassParameters& p, float t, bool settingsShader = false) {
    t = std::clamp(t, 0.0f, 1.0f);
    // Clear lenses stay clear: the whole-desktop blur behind popups and the pressed slider / switch thumb have no
    // glass body (bodyTone 0), and Reduce Transparency already draws an opaque material.
    if (t <= 0.0f || p.bodyTone < 0.5f || p.reducedTransparency) return;
    p.frost = Mix(p.frost, 1.0f, t);                          // all blurred: the wallpaper becomes a colour wash
    p.blurSpread = Mix(p.blurSpread, 1.0f, t);                // the widest blur the material has (40 px)
    p.density = Mix(p.density, 1.0f, t);                      // the full body tone
    p.refraction = Mix(p.refraction, p.refraction * 0.3f, t);  // the edge still reads, but hardly bends the backdrop
    p.dispersion = Mix(p.dispersion, 0.0f, t);
    p.saturation = Mix(p.saturation, (std::min)(p.saturation, 1.0f), t);
    if (settingsShader && p.settingsShape != SettingsGlassShape::Standard) {  // Standard uses the production shader
        p.tintR = Mix(p.tintR, 1.0f, t);
        return;
    }
    // The milky veil: a neutral tint mixed with the surface's own tint (glass.hlsl mixes tint x 0.25, so 1.6 = 40 %).
    const float target = 1.6f;
    const float s0 = (std::max)(p.tintStrength, 0.0f);
    if (s0 >= target) return;
    const float s1 = Mix(s0, target, t), added = s1 - s0;
    const float n = p.dark ? 0.20f : 0.97f;
    p.tintR = (p.tintR * s0 + n * added) / s1;
    p.tintG = (p.tintG * s0 + n * added) / s1;
    p.tintB = (p.tintB * s0 + (p.dark ? 0.21f : 0.97f) * added) / s1;
    p.tintStrength = s1;
}

}  // namespace dock::glassclarity
