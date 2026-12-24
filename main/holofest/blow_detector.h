#ifndef HOLOFEST_BLOW_DETECTOR_H
#define HOLOFEST_BLOW_DETECTOR_H

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <functional>

namespace holofest {

// Zero-I2S-init, read-only microphone PCM observer for breath/blow interaction.
// - Mounted passively onto AudioService's existing 16kHz microphone stream.
// - Strictly active ONLY when xiaozhi is in Idle state and no audio is playing.
// - Distinguishes sustained 250ms-600ms broadband wind/breath noise from speech & brief knocks
//   using RMS energy + first-difference broadband ratio + Zero-Crossing Rate (ZCR).
// - Non-blocking O(N) scan with zero heap allocation and 2-second cooldown.
class BlowDetector {
public:
    using BlowCallback = std::function<void()>;

    void SetCallback(BlowCallback cb) { on_blow_ = std::move(cb); }
    void SetEnabled(bool enabled) { enabled_.store(enabled); }
    void SetSensitivity(int sensitivity);  // 1..10 (10 = most sensitive)

    // Updated by Application state listener so FeedPcm() can fast-exit during Listening/Speaking.
    void SetIdleGate(bool is_idle) { idle_gate_.store(is_idle); }

    bool IsEnabled() const { return enabled_.load(); }
    int Sensitivity() const { return sensitivity_.load(); }

    // Called from AudioInputTask with raw 16kHz PCM frames (read-only, must never block).
    void FeedPcm(const int16_t* pcm, size_t total_samples, int channels, bool playback_idle);

private:
    BlowCallback on_blow_;
    std::atomic<bool> enabled_{true};
    std::atomic<bool> idle_gate_{false};
    std::atomic<int> sensitivity_{6};

    // State accessed exclusively from AudioInputTask (no mutex needed on hot path).
    int sustained_ms_ = 0;
    int quiet_gap_ms_ = 0;
    int64_t cooldown_until_ms_ = 0;
};

}  // namespace holofest

#endif  // HOLOFEST_BLOW_DETECTOR_H
