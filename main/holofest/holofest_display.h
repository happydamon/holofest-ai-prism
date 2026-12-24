#ifndef HOLOFEST_DISPLAY_H
#define HOLOFEST_DISPLAY_H

#include <cstdint>
#include <functional>

class Backlight;
class Display;

namespace holofest {

// Manages optical beam-splitter mirror control (via CO5300 hardware mirror + touch mirror sync),
// AMOLED brightness (10..100%), and gentle AMOLED burn-in protection shift (2-4px every few mins).
class HoloFestDisplay {
public:
    using MirrorApplyFn = std::function<void(bool mirror_x, bool mirror_y)>;

    void Bind(Display* display, Backlight* backlight, MirrorApplyFn mirror_apply_fn);

    void SetPrismMirror(bool mirror_x, bool mirror_y);
    void SetBrightness(uint8_t brightness_percent);
    void SetBurnInProtection(bool enable);

    bool mirror_x() const { return mirror_x_; }
    bool mirror_y() const { return mirror_y_; }
    uint8_t brightness() const { return brightness_; }
    bool burn_in_protect() const { return burn_in_protect_; }

    // Computes current subtle pixel shift (within [-3, +3] px) for AMOLED burn-in protection.
    // Smoothly cycles across a micro-orbit every ~3 minutes so static motifs never wear pixels.
    void GetBurnInOffset(int64_t now_ms, int& dx, int& dy) const;

private:
    Display* display_ = nullptr;
    Backlight* backlight_ = nullptr;
    MirrorApplyFn mirror_apply_fn_;
    bool mirror_x_ = false;
    bool mirror_y_ = false;
    uint8_t brightness_ = 80;
    bool burn_in_protect_ = true;
};

}  // namespace holofest

#endif  // HOLOFEST_DISPLAY_H
