#ifndef HOLOFEST_FESTIVAL_REGISTRY_H
#define HOLOFEST_FESTIVAL_REGISTRY_H

#include <cstddef>
#include <cstdint>
#include <string>

#include "holofest_config.h"

namespace holofest {

enum class ThemeCategory : uint8_t {
    kMajorFestival = 0,
    kSolarTerm = 1,
    kCustomDay = 2,
};

// Visual & 3D point-cloud sculpture templates:
// 4 hero major festivals + 1 custom birthday/anniversary + 8 high-density 24-solar-term 3D micro-landscapes.
enum class VisualTemplate : uint8_t {
    // 4 Hero Major Festivals
    kChristmas = 0,
    kSpringFestival,
    kHalloween,
    kMidAutumn,
    // Custom Anniversary / Birthday
    kCustomDay,
    // 8 High-Density 3D Solar-Term Micro-Landscape Engines (3 individualized terms each)
    kTermSpringRain,      // 早春生发: 立春(0) / 雨水(1) / 惊蛰(2)
    kTermSpringBlossom,   // 仲春花事: 春分(0) / 清明(1) / 谷雨(2)
    kTermSummerLotus,     // 初夏清荷: 立夏(0) / 小满(1) / 芒种(2)
    kTermSummerSun,       // 盛夏曜阳: 夏至(0) / 小暑(1) / 大暑(2)
    kTermAutumnLeaves,    // 深秋枫染: 秋分(0) / 寒露(1) / 霜降(2)
    kTermAutumnMoon,      // 初秋清露: 立秋(0) / 处暑(1) / 白露(2)
    kTermWinterFrost,     // 仲冬凝雪: 立冬(0) / 小雪(1) / 大雪(2)
    kTermWinterLantern,   // 岁末傲梅: 冬至(0) / 小寒(1) / 大寒(2)
};

enum class EffectType : uint8_t {
    kNone = 0,
    kSparkle,
    kSnowStorm,
    kFireworks,
    kCoinRain,
    kGhostPop,
    kLanternFly,
    kThunder,
    kPetals,
    kWindBlow,
    kCandleBlow,
};

struct ThemeSpec {
    const char* id;
    const char* name_zh;
    const char* name_en;
    const char* atmosphere;  // Short festive description returned to xiaozhi LLM
    ThemeCategory category;
    VisualTemplate visual_template;
    uint32_t color_primary;    // 0xRRGGBB primary 3D hologram color
    uint32_t color_secondary;  // 0xRRGGBB secondary gradient / base ring color
    uint32_t color_particle;   // 0xRRGGBB highlight core / ambient sprite color
    uint8_t start_month;       // Solar term start month (1..12) or festival month
    uint8_t start_day;         // Solar term start day (1..31) or festival day
    EffectType tap_effect;
    EffectType double_tap_effect;
    EffectType blow_effect;
    uint8_t variant;           // 0..2 sub-variant inside each 24-solar-term engine
    uint8_t spin_speed;        // 15..95 Y-axis 3D rotation speed
    uint8_t cloud_density;     // 65..100 point-cloud density scale (%)
};

struct NextFestivalInfo {
    const char* id;
    const char* name_zh;
    int days_remaining;
};

class FestivalRegistry {
public:
    static size_t Count();
    static const ThemeSpec& At(size_t index);

    // Exact or fuzzy lookup by ID, Chinese name, or common alias (returns nullptr if unknown).
    // Note: "auto" is handled by callers; Find("auto") returns nullptr.
    static const ThemeSpec* Find(const std::string& id_or_alias);
    static int IndexOf(const std::string& id);

    // Cycle to next/prev theme in registry.
    static const ThemeSpec& Next(const std::string& current_id, int delta);

    // Calendar auto-matcher: Custom Anniversary -> Major Festival (lunar table + Gregorian) -> 24 Solar Terms.
    static const ThemeSpec& ResolveAuto(int year, int month, int day,
                                        const HoloFestSettings& settings);

    // Countdown to the next upcoming major festival (or enabled custom anniversary if sooner).
    static NextFestivalInfo GetNextMajorFestival(int year, int month, int day,
                                                 const HoloFestSettings& settings);

    // Parse effect name string (English or Chinese alias) into EffectType.
    static EffectType ParseEffect(const std::string& name);
    static const char* EffectName(EffectType effect);

    // Artistic exhibition seal character ("春"/"夏"/"秋"/"冬"/"节"/"庆") & 4-char cultural motif.
    static const char* GetSealChar(VisualTemplate tpl, uint8_t variant);
    static const char* GetPoeticMotif(VisualTemplate tpl, uint8_t variant);
};

}  // namespace holofest

#endif  // HOLOFEST_FESTIVAL_REGISTRY_H
