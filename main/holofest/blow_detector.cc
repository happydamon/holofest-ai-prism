#include "blow_detector.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

#include <esp_log.h>
#include <esp_timer.h>

namespace holofest {

namespace {
constexpr const char* kTag = "HoloFestBlow";
constexpr int kMinBlowDurationMs = 250;
constexpr int kMaxBlowWindowMs = 600;
constexpr int64_t kBlowCooldownMs = 2000;  // 2-second cooldown
}  // namespace

void BlowDetector::SetSensitivity(int sensitivity) {
    sensitivity_.store(std::clamp(sensitivity, 1, 10));
}

void BlowDetector::FeedPcm(const int16_t* pcm, size_t total_samples, int channels,
                           bool playback_idle) {
    if (pcm == nullptr || total_samples == 0 || channels <= 0) {
        return;
    }
    // Strict anti-false-trigger gate: disabled, non-Idle state, or speaker playback active.
    if (!enabled_.load(std::memory_order_relaxed) ||
        !idle_gate_.load(std::memory_order_relaxed) || !playback_idle) {
        sustained_ms_ = 0;
        quiet_gap_ms_ = 0;
        return;
    }

    const int64_t now_ms = esp_timer_get_time() / 1000;
    if (now_ms < cooldown_until_ms_) {
        sustained_ms_ = 0;
        return;
    }

    const size_t frames = total_samples / static_cast<size_t>(channels);
    if (frames < 32) {
        return;
    }

    // Analyze channel 0 (microphone channel) with zero allocations.
    int64_t sum_sq = 0;
    int64_t diff_abs_sum = 0;
    int64_t amp_abs_sum = 0;
    int zero_crossings = 0;
    int16_t prev = pcm[0];

    for (size_t i = 0; i < frames; ++i) {
        const int16_t s = pcm[i * static_cast<size_t>(channels)];
        sum_sq += static_cast<int64_t>(s) * static_cast<int64_t>(s);
        amp_abs_sum += std::abs(static_cast<int>(s));
        diff_abs_sum += std::abs(static_cast<int>(s) - static_cast<int>(prev));
        if ((s >= 0 && prev < 0) || (s < 0 && prev >= 0)) {
            ++zero_crossings;
        }
        prev = s;
    }

    const float rms = std::sqrt(static_cast<float>(sum_sq) / static_cast<float>(frames));
    const float zcr = static_cast<float>(zero_crossings) / static_cast<float>(frames);
    // Broadband roughness ratio: breath/wind has sustained mid-high turbulence and strong amplitude;
    // normal speech is lower ZCR with syllabic pauses, while table knocks last < 80ms.
    const float hf_ratio =
        (amp_abs_sum > 0) ? static_cast<float>(diff_abs_sum) / static_cast<float>(amp_abs_sum) : 0.0f;

    // Map sensitivity 1..10 -> RMS threshold 3600 (least sensitive) down to 900 (most sensitive).
    const int sens = sensitivity_.load(std::memory_order_relaxed);
    const float rms_thresh = 3900.0f - static_cast<float>(sens) * 300.0f;

    // Frame duration at 16kHz (160 samples = 10ms)
    const int frame_ms = std::max(1, static_cast<int>((frames * 1000) / 16000));

    // Breath hitting MEMS mic produces strong broadband/wind pressure (high RMS + turbulent spectrum).
    const bool wind_frame = (rms >= rms_thresh) && (zcr >= 0.06f || hf_ratio >= 0.20f);
    if (wind_frame) {
        sustained_ms_ += frame_ms;
        quiet_gap_ms_ = 0;
        if (sustained_ms_ >= kMinBlowDurationMs && sustained_ms_ <= kMaxBlowWindowMs) {
            sustained_ms_ = 0;
            cooldown_until_ms_ = now_ms + kBlowCooldownMs;
            ESP_LOGI(kTag, "Blow detected! rms=%.0f zcr=%.3f hf=%.2f", rms, zcr, hf_ratio);
            if (on_blow_) {
                on_blow_();
            }
        }
    } else {
        quiet_gap_ms_ += frame_ms;
        if (quiet_gap_ms_ > 60) {
            // Brief knocks or syllabic speech pauses reset accumulation cleanly.
            sustained_ms_ = 0;
        }
    }
}

}  // namespace holofest
