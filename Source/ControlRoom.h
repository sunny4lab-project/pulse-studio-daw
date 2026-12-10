#pragma once
// Phase 3 Control Room helpers: realtime-safe stereo correlation / mono-compatibility meter, monitoring presets and
// route status. The Control Room state itself lives in Engine (AudioEngine.h) next to the original monitoring
// atomics, which it extends; nothing here touches a transmitted, FOH, recorded or rendered sample.
#include <juce_core/juce_core.h>
#include <array>
#include <atomic>
#include <cmath>
#include <algorithm>

namespace pulse::cr {

// Control Room output slots. Speaker A is the original monitor pair (project attribute bcMonitorPair).
enum Slot { speakerA = 0, speakerB = 1, speakerC = 2, headphones = 3, slotCount = 4 };
constexpr int speakerCount = 3;

// What an operator sees for a Control Room output.
enum class Route { off, ready, missingOnDevice, conflict, noDevice };
inline const char* routeText(Route r) {
    switch (r) {
        case Route::off: return "Not routed";
        case Route::ready: return "Available";
        case Route::missingOnDevice: return "Pair not on this device";
        case Route::conflict: return "Pair in use by another output";
        case Route::noDevice: return "Audio device unavailable";
    }
    return "";
}

// Phase correlation (-1 .. +1) and mono-sum level relative to the average channel level (dB, <= ~0 for in-phase
// material, -3 dB for uncorrelated, towards -inf for anti-phase). Integrated with a ~300 ms time constant.
// Audio thread: process(); any thread: the atomics. No allocation.
struct CorrelationMeter {
    double ab = 0, aa = 0, bb = 0;
    std::atomic<float> correlation { 0.f }, monoDb { 0.f };
    std::atomic<bool> valid { false };
    void reset() noexcept { ab = aa = bb = 0; correlation = 0.f; monoDb = 0.f; valid = false; }
    void process(const float* l, const float* r, int n, double sampleRate) noexcept {
        if (n <= 0) return;
        double sab = 0, saa = 0, sbb = 0;
        if (l != nullptr && r != nullptr)
            for (int i = 0; i < n; ++i) {
                const double x = std::isfinite(l[i]) ? l[i] : 0.0, y = std::isfinite(r[i]) ? r[i] : 0.0;
                sab += x * y; saa += x * x; sbb += y * y;
            }
        const double k = 1.0 - std::exp(-(double) n / (std::max(8000.0, sampleRate) * 0.3));
        ab += k * (sab / n - ab); aa += k * (saa / n - aa); bb += k * (sbb / n - bb);
        const double floor = 1.0e-7;   // about -70 dBFS
        if (aa < floor || bb < floor) { valid = false; correlation = 0.f; monoDb = 0.f; return; }
        correlation = (float) std::clamp(ab / std::sqrt(aa * bb), -1.0, 1.0);
        const double mono = 0.25 * (aa + bb + 2.0 * ab), average = 0.5 * (aa + bb);
        monoDb = (float) std::max(-60.0, 10.0 * std::log10(std::max(1.0e-12, mono / average)));
        valid = true;
    }
};

// A monitoring preset holds listening state only. Recalling one never changes an output pair, a return input,
// arming, LIVE, a transmitted level or any mix / automation data.
struct MonitorPreset {
    bool used = false;
    juce::String name;
    int source = 1, destination = 0, speaker = 0;
    float speakerLevel = .5f, headphoneLevel = .5f, dimDb = -20.f;
    bool dim = false, mono = false, cueToSpeakers = true;
};
constexpr int presetCount = 6;

inline float clampDimDb(float db) { return std::isfinite(db) ? std::clamp(db, -40.f, -6.f) : -20.f; }
inline float clampLevel(float g) { return std::isfinite(g) ? std::clamp(g, 0.f, 1.f) : .5f; }
inline float clampReferenceDb(float db) { return std::isfinite(db) ? std::clamp(db, -40.f, 0.f) : -10.f; }

} // namespace pulse::cr
