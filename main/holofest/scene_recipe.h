#ifndef HOLOFEST_SCENE_RECIPE_H
#define HOLOFEST_SCENE_RECIPE_H

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

#include <cJSON.h>

#include "festival_registry.h"

namespace holofest {

enum class MotifMode : uint8_t {
    kBuiltinTemplate = 0,
    kNeonDoodle = 1,
    kPixelArt = 2,
};

enum class ParticleShape : uint8_t {
    kSnow = 0,
    kStar,
    kPetal,
    kFirefly,
    kCoin,
    kHeart,
    kOrb,
    kMeteor,
};

enum class ParticleMotion : uint8_t {
    kFall = 0,
    kRise,
    kHoverBreath,
    kOrbit,
};

struct DoodlePoint {
    uint8_t x = 128;          // Normalized 0..255 inside central prism safe zone
    uint8_t y = 128;          // Normalized 0..255 inside central prism safe zone
    uint8_t color_idx = 0;    // 0..7 index into doodle_palette
    uint8_t flags = 0;        // bit 0 = 1: move_to (stroke start), 0: line_to
};

// Unified data-driven scene description (~720 bytes).
// Never place large instances directly on limited FreeRTOS task stacks; pass by reference or
// allocate dynamically in PSRAM/heap when constructing temporaries.
struct SceneRecipe {
    static constexpr int kMaxDoodlePoints = 64;
    static constexpr int kDoodlePaletteSize = 8;
    static constexpr int kPixelGridSize = 32;
    static constexpr int kPixelCount = kPixelGridSize * kPixelGridSize;      // 1024 pixels
    static constexpr int kPixelNibbleBytes = kPixelCount / 2;                // 512 bytes (4-bit idx)
    static constexpr int kPixelPaletteSize = 16;                             // 0 = transparent, 1..15 RGB

    char name[36] = "浮光定制";
    char greeting[40] = "";

    uint32_t primary_color = 0x38BDF8;
    uint32_t secondary_color = 0x818CF8;
    uint32_t particle_color = 0xFEF3C7;
    uint8_t glow_intensity = 82;  // 0..100

    MotifMode motif_mode = MotifMode::kBuiltinTemplate;
    VisualTemplate builtin_template = VisualTemplate::kChristmas;
    uint8_t template_variant = 0;  // 0..2 sub-variant for individualized 24 solar terms
    uint8_t spin_speed = 42;       // 15..95 Y-axis 3D rotation speed
    uint8_t cloud_density = 96;    // 60..100 point-cloud density scale (%)

    // Neon doodle vector path (max 64 points)
    uint8_t doodle_count = 0;
    std::array<uint32_t, kDoodlePaletteSize> doodle_palette = {
        0x38BDF8, 0x818CF8, 0xFEF3C7, 0xFF2E4D, 0xFFB84D, 0x34D399, 0xF472B6, 0xA78BFA};
    std::array<DoodlePoint, kMaxDoodlePoints> doodle_points{};

    // 32x32 4-bit palette-indexed glowing pixel art (560 bytes total)
    bool has_pixel_art = false;
    std::array<uint32_t, kPixelPaletteSize> pixel_palette{};
    std::array<uint8_t, kPixelNibbleBytes> pixel_nibbles{};

    // Particle Lab settings
    ParticleShape particle_shape = ParticleShape::kSnow;
    ParticleMotion particle_motion = ParticleMotion::kFall;
    uint8_t particle_density = 18;  // 4..24 ambient particles (pool total capped at 40)
    uint8_t particle_speed = 50;    // 10..100
    uint8_t wind_sway = 40;         // 0..100
    bool depth_3d = true;           // 3-layer pseudo-3D depth
    bool trails_enabled = true;     // 2-segment fading afterimage trails

    // Zero-displacement interaction bindings
    EffectType tap_effect = EffectType::kSparkle;
    EffectType double_tap_effect = EffectType::kFireworks;
    EffectType blow_effect = EffectType::kWindBlow;

    // Helper pixel accessors (index 0 = pure black transparent)
    uint8_t GetPixel(int x, int y) const {
        if (x < 0 || x >= kPixelGridSize || y < 0 || y >= kPixelGridSize) return 0;
        const int idx = y * kPixelGridSize + x;
        const uint8_t b = pixel_nibbles[idx >> 1];
        return (idx & 1) == 0 ? static_cast<uint8_t>(b >> 4) : static_cast<uint8_t>(b & 0x0Fu);
    }

    void SetPixel(int x, int y, uint8_t color_idx) {
        if (x < 0 || x >= kPixelGridSize || y < 0 || y >= kPixelGridSize) return;
        const int idx = y * kPixelGridSize + x;
        uint8_t& b = pixel_nibbles[idx >> 1];
        const uint8_t nib = static_cast<uint8_t>(color_idx & 0x0Fu);
        if ((idx & 1) == 0) {
            b = static_cast<uint8_t>((b & 0x0Fu) | (nib << 4));
        } else {
            b = static_cast<uint8_t>((b & 0xF0u) | nib);
        }
    }

    void ResetDefaults();
    void Sanitize();

    static void FillFromThemeSpec(const ThemeSpec& spec, const std::string& custom_title,
                                  SceneRecipe& out);
    static cJSON* ToJson(const SceneRecipe& recipe);
    static bool FromJson(const cJSON* root, SceneRecipe& out);

    // Compact enum <-> string helpers
    static const char* MotifModeName(MotifMode mode);
    static MotifMode ParseMotifMode(const char* s);
    static const char* ParticleShapeName(ParticleShape shape);
    static ParticleShape ParseParticleShape(const char* s);
    static const char* ParticleMotionName(ParticleMotion motion);
    static ParticleMotion ParseParticleMotion(const char* s);
    static const char* TemplateName(VisualTemplate tpl);
    static VisualTemplate ParseTemplate(const char* s);
};

struct CustomSlotMeta {
    bool used = false;
    std::string name;
    MotifMode motif_mode = MotifMode::kBuiltinTemplate;
    uint32_t primary_color = 0x38BDF8;
};

// Manages 4 persistent DIY slots (custom_1 .. custom_4) inside the existing "holofest" NVS
// namespace using compact binary blobs (~160B..720B per slot) so the 16KB NVS partition stays safe.
class SceneSlotStore {
public:
    static constexpr int kSlotCount = 4;

    void LoadMetadata();
    bool SaveSlot(int slot_1_to_4, const SceneRecipe& recipe);
    bool LoadSlot(int slot_1_to_4, SceneRecipe& out) const;
    bool DeleteSlot(int slot_1_to_4);

    CustomSlotMeta GetMeta(int slot_1_to_4) const;
    static int ParseSlotId(const std::string& id_or_alias);  // Returns 1..4 or 0 if not a slot
    static std::string SlotIdString(int slot_1_to_4);

private:
    static const char* NvsKeyForSlot(int slot_1_to_4);

    std::array<CustomSlotMeta, kSlotCount> meta_{};
};

}  // namespace holofest

#endif  // HOLOFEST_SCENE_RECIPE_H
