#include "scene_recipe.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

#include <esp_heap_caps.h>
#include <esp_log.h>
#include <nvs.h>

#include "holofest_config.h"

namespace holofest {

namespace {
constexpr const char* kTag = "HoloFestRecipe";
constexpr uint32_t kBlobMagic = 0x48465331u;  // "HFS1"
constexpr uint8_t kBlobVersion = 1;

struct __attribute__((packed)) BinaryHeader {
    uint32_t magic;
    uint8_t version;
    uint8_t motif_mode;
    uint8_t builtin_template;
    uint8_t glow_intensity;
    uint32_t primary_color;
    uint32_t secondary_color;
    uint32_t particle_color;
    uint8_t particle_shape;
    uint8_t particle_motion;
    uint8_t particle_density;
    uint8_t particle_speed;
    uint8_t wind_sway;
    uint8_t flags;  // bit0: depth_3d, bit1: trails_enabled
    uint8_t tap_effect;
    uint8_t double_tap_effect;
    uint8_t blow_effect;
    uint8_t doodle_count;
    char name[36];
    char greeting[40];
};

void CopyTruncated(char* dst, size_t dst_size, const char* src) {
    if (dst == nullptr || dst_size == 0) return;
    if (src == nullptr) {
        dst[0] = '\0';
        return;
    }
    std::strncpy(dst, src, dst_size - 1);
    dst[dst_size - 1] = '\0';
}

uint32_t ParseHexColor(const cJSON* item, uint32_t fallback) {
    if (cJSON_IsNumber(item)) {
        return static_cast<uint32_t>(item->valueint) & 0xFFFFFFu;
    }
    if (!cJSON_IsString(item) || item->valuestring == nullptr) {
        return fallback;
    }
    const char* s = item->valuestring;
    if (s[0] == '#') ++s;
    char* end = nullptr;
    unsigned long v = std::strtoul(s, &end, 16);
    if (end == s) return fallback;
    return static_cast<uint32_t>(v) & 0xFFFFFFu;
}

void FormatHexColor(uint32_t rgb, char out[8]) {
    std::snprintf(out, 8, "#%06lX", static_cast<unsigned long>(rgb & 0xFFFFFFu));
}

int HexVal(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return 10 + (c - 'a');
    if (c >= 'A' && c <= 'F') return 10 + (c - 'A');
    return 0;
}

char HexChar(uint8_t v) {
    static constexpr char kHex[] = "0123456789abcdef";
    return kHex[v & 0x0Fu];
}
}  // namespace

void SceneRecipe::ResetDefaults() {
    CopyTruncated(name, sizeof(name), "浮光定制");
    greeting[0] = '\0';
    primary_color = 0x38BDF8;
    secondary_color = 0x818CF8;
    particle_color = 0xFEF3C7;
    glow_intensity = 82;
    motif_mode = MotifMode::kBuiltinTemplate;
    builtin_template = VisualTemplate::kChristmas;
    template_variant = 0;
    spin_speed = 42;
    cloud_density = 96;
    doodle_count = 0;
    doodle_palette = {0x38BDF8, 0x818CF8, 0xFEF3C7, 0xFF2E4D,
                      0xFFB84D, 0x34D399, 0xF472B6, 0xA78BFA};
    has_pixel_art = false;
    pixel_palette.fill(0);
    pixel_nibbles.fill(0);
    particle_shape = ParticleShape::kSnow;
    particle_motion = ParticleMotion::kFall;
    particle_density = 18;
    particle_speed = 50;
    wind_sway = 40;
    depth_3d = true;
    trails_enabled = true;
    tap_effect = EffectType::kSparkle;
    double_tap_effect = EffectType::kFireworks;
    blow_effect = EffectType::kWindBlow;
}

void SceneRecipe::Sanitize() {
    name[sizeof(name) - 1] = '\0';
    greeting[sizeof(greeting) - 1] = '\0';
    if (name[0] == '\0') {
        CopyTruncated(name, sizeof(name), "浮光定制");
    }
    primary_color &= 0xFFFFFFu;
    secondary_color &= 0xFFFFFFu;
    particle_color &= 0xFFFFFFu;
    glow_intensity = static_cast<uint8_t>(std::clamp<int>(glow_intensity, 0, 100));
    template_variant = static_cast<uint8_t>(std::clamp<int>(template_variant, 0, 2));
    spin_speed = static_cast<uint8_t>(std::clamp<int>(spin_speed, 15, 95));
    cloud_density = static_cast<uint8_t>(std::clamp<int>(cloud_density, 60, 100));
    particle_density = static_cast<uint8_t>(std::clamp<int>(particle_density, 4, 24));
    particle_speed = static_cast<uint8_t>(std::clamp<int>(particle_speed, 10, 100));
    wind_sway = static_cast<uint8_t>(std::clamp<int>(wind_sway, 0, 100));
    if (doodle_count > kMaxDoodlePoints) {
        doodle_count = kMaxDoodlePoints;
    }
    pixel_palette[0] = 0x000000;
}

const char* SceneRecipe::MotifModeName(MotifMode mode) {
    switch (mode) {
        case MotifMode::kNeonDoodle: return "neon_doodle";
        case MotifMode::kPixelArt: return "pixel_art";
        case MotifMode::kBuiltinTemplate:
        default: return "builtin_template";
    }
}

MotifMode SceneRecipe::ParseMotifMode(const char* s) {
    if (s == nullptr) return MotifMode::kBuiltinTemplate;
    if (std::strcmp(s, "neon_doodle") == 0 || std::strcmp(s, "doodle") == 0) {
        return MotifMode::kNeonDoodle;
    }
    if (std::strcmp(s, "pixel_art") == 0 || std::strcmp(s, "pixel") == 0) {
        return MotifMode::kPixelArt;
    }
    return MotifMode::kBuiltinTemplate;
}

const char* SceneRecipe::ParticleShapeName(ParticleShape shape) {
    switch (shape) {
        case ParticleShape::kSnow: return "snow";
        case ParticleShape::kStar: return "star";
        case ParticleShape::kPetal: return "petal";
        case ParticleShape::kFirefly: return "firefly";
        case ParticleShape::kCoin: return "coin";
        case ParticleShape::kHeart: return "heart";
        case ParticleShape::kOrb: return "orb";
        case ParticleShape::kMeteor: return "meteor";
        default: return "snow";
    }
}

ParticleShape SceneRecipe::ParseParticleShape(const char* s) {
    if (s == nullptr) return ParticleShape::kSnow;
    if (std::strcmp(s, "star") == 0) return ParticleShape::kStar;
    if (std::strcmp(s, "petal") == 0) return ParticleShape::kPetal;
    if (std::strcmp(s, "firefly") == 0) return ParticleShape::kFirefly;
    if (std::strcmp(s, "coin") == 0) return ParticleShape::kCoin;
    if (std::strcmp(s, "heart") == 0) return ParticleShape::kHeart;
    if (std::strcmp(s, "orb") == 0) return ParticleShape::kOrb;
    if (std::strcmp(s, "meteor") == 0) return ParticleShape::kMeteor;
    return ParticleShape::kSnow;
}

const char* SceneRecipe::ParticleMotionName(ParticleMotion motion) {
    switch (motion) {
        case ParticleMotion::kFall: return "fall";
        case ParticleMotion::kRise: return "rise";
        case ParticleMotion::kHoverBreath: return "hover";
        case ParticleMotion::kOrbit: return "orbit";
        default: return "fall";
    }
}

ParticleMotion SceneRecipe::ParseParticleMotion(const char* s) {
    if (s == nullptr) return ParticleMotion::kFall;
    if (std::strcmp(s, "rise") == 0) return ParticleMotion::kRise;
    if (std::strcmp(s, "hover") == 0 || std::strcmp(s, "hover_breath") == 0) {
        return ParticleMotion::kHoverBreath;
    }
    if (std::strcmp(s, "orbit") == 0) return ParticleMotion::kOrbit;
    return ParticleMotion::kFall;
}

const char* SceneRecipe::TemplateName(VisualTemplate tpl) {
    switch (tpl) {
        case VisualTemplate::kChristmas: return "christmas";
        case VisualTemplate::kSpringFestival: return "spring_festival";
        case VisualTemplate::kHalloween: return "halloween";
        case VisualTemplate::kMidAutumn: return "mid_autumn";
        case VisualTemplate::kCustomDay: return "custom_day";
        case VisualTemplate::kTermSpringRain: return "spring_rain";
        case VisualTemplate::kTermSpringBlossom: return "spring_blossom";
        case VisualTemplate::kTermSummerLotus: return "summer_lotus";
        case VisualTemplate::kTermSummerSun: return "summer_sun";
        case VisualTemplate::kTermAutumnLeaves: return "autumn_leaves";
        case VisualTemplate::kTermAutumnMoon: return "autumn_moon";
        case VisualTemplate::kTermWinterFrost: return "winter_frost";
        case VisualTemplate::kTermWinterLantern: return "winter_lantern";
        default: return "christmas";
    }
}

VisualTemplate SceneRecipe::ParseTemplate(const char* s) {
    if (s == nullptr) return VisualTemplate::kChristmas;
    if (std::strcmp(s, "spring_festival") == 0) return VisualTemplate::kSpringFestival;
    if (std::strcmp(s, "halloween") == 0) return VisualTemplate::kHalloween;
    if (std::strcmp(s, "mid_autumn") == 0) return VisualTemplate::kMidAutumn;
    if (std::strcmp(s, "custom_day") == 0 || std::strcmp(s, "birthday") == 0) {
        return VisualTemplate::kCustomDay;
    }
    if (std::strcmp(s, "spring_rain") == 0) return VisualTemplate::kTermSpringRain;
    if (std::strcmp(s, "spring_blossom") == 0) return VisualTemplate::kTermSpringBlossom;
    if (std::strcmp(s, "summer_lotus") == 0) return VisualTemplate::kTermSummerLotus;
    if (std::strcmp(s, "summer_sun") == 0) return VisualTemplate::kTermSummerSun;
    if (std::strcmp(s, "autumn_leaves") == 0) return VisualTemplate::kTermAutumnLeaves;
    if (std::strcmp(s, "autumn_moon") == 0) return VisualTemplate::kTermAutumnMoon;
    if (std::strcmp(s, "winter_frost") == 0) return VisualTemplate::kTermWinterFrost;
    if (std::strcmp(s, "winter_lantern") == 0) return VisualTemplate::kTermWinterLantern;
    return VisualTemplate::kChristmas;
}

void SceneRecipe::FillFromThemeSpec(const ThemeSpec& spec, const std::string& custom_title,
                                    SceneRecipe& out) {
    out.ResetDefaults();
    const char* title =
        (spec.visual_template == VisualTemplate::kCustomDay && !custom_title.empty())
            ? custom_title.c_str()
            : spec.name_zh;
    CopyTruncated(out.name, sizeof(out.name), title);
    CopyTruncated(out.greeting, sizeof(out.greeting), title);

    out.primary_color = spec.color_primary;
    out.secondary_color = spec.color_secondary;
    out.particle_color = spec.color_particle;
    out.glow_intensity = 82;
    out.motif_mode = MotifMode::kBuiltinTemplate;
    out.builtin_template = spec.visual_template;
    out.template_variant = spec.variant;
    out.spin_speed = spec.spin_speed;
    out.cloud_density = spec.cloud_density;
    out.tap_effect = spec.tap_effect;
    out.double_tap_effect = spec.double_tap_effect;
    out.blow_effect = spec.blow_effect;
    out.depth_3d = true;
    out.trails_enabled = true;

    switch (spec.visual_template) {
        case VisualTemplate::kChristmas:
        case VisualTemplate::kTermWinterFrost:
            out.particle_shape = ParticleShape::kSnow;
            out.particle_motion = ParticleMotion::kFall;
            out.particle_density = 20;
            out.particle_speed = 42;
            out.wind_sway = 45;
            break;
        case VisualTemplate::kSpringFestival:
        case VisualTemplate::kTermWinterLantern:
            out.particle_shape = ParticleShape::kOrb;
            out.particle_motion = ParticleMotion::kRise;
            out.particle_density = 18;
            out.particle_speed = 38;
            out.wind_sway = 35;
            break;
        case VisualTemplate::kHalloween:
            out.particle_shape = ParticleShape::kFirefly;
            out.particle_motion = ParticleMotion::kHoverBreath;
            out.particle_density = 16;
            out.particle_speed = 32;
            out.wind_sway = 40;
            break;
        case VisualTemplate::kMidAutumn:
            out.particle_shape = ParticleShape::kStar;
            out.particle_motion = ParticleMotion::kRise;
            out.particle_density = 16;
            out.particle_speed = 30;
            out.wind_sway = 30;
            break;
        case VisualTemplate::kCustomDay:
            out.particle_shape = ParticleShape::kHeart;
            out.particle_motion = ParticleMotion::kRise;
            out.particle_density = 18;
            out.particle_speed = 44;
            out.wind_sway = 38;
            break;
        case VisualTemplate::kTermSpringRain:
            out.particle_shape = ParticleShape::kMeteor;
            out.particle_motion = ParticleMotion::kFall;
            out.particle_density = 20;
            out.particle_speed = 78;
            out.wind_sway = 25;
            break;
        case VisualTemplate::kTermSpringBlossom:
        case VisualTemplate::kTermAutumnLeaves:
            out.particle_shape = ParticleShape::kPetal;
            out.particle_motion = ParticleMotion::kFall;
            out.particle_density = 18;
            out.particle_speed = 44;
            out.wind_sway = 65;
            break;
        case VisualTemplate::kTermSummerSun:
            out.particle_shape = ParticleShape::kStar;
            out.particle_motion = ParticleMotion::kOrbit;
            out.particle_density = 16;
            out.particle_speed = 36;
            out.wind_sway = 25;
            break;
        case VisualTemplate::kTermSummerLotus:
        case VisualTemplate::kTermAutumnMoon:
        default:
            out.particle_shape = ParticleShape::kFirefly;
            out.particle_motion = ParticleMotion::kHoverBreath;
            out.particle_density = 18;
            out.particle_speed = 30;
            out.wind_sway = 45;
            break;
    }
    out.Sanitize();
}

cJSON* SceneRecipe::ToJson(const SceneRecipe& r) {
    cJSON* root = cJSON_CreateObject();
    if (root == nullptr) return nullptr;

    char hex[8];
    cJSON_AddStringToObject(root, "name", r.name);
    cJSON_AddStringToObject(root, "greeting", r.greeting);
    FormatHexColor(r.primary_color, hex);
    cJSON_AddStringToObject(root, "primary", hex);
    FormatHexColor(r.secondary_color, hex);
    cJSON_AddStringToObject(root, "secondary", hex);
    FormatHexColor(r.particle_color, hex);
    cJSON_AddStringToObject(root, "particle_color", hex);
    cJSON_AddNumberToObject(root, "glow", r.glow_intensity);

    cJSON_AddStringToObject(root, "motif_mode", MotifModeName(r.motif_mode));
    cJSON_AddStringToObject(root, "template", TemplateName(r.builtin_template));
    cJSON_AddNumberToObject(root, "variant", r.template_variant);
    cJSON_AddNumberToObject(root, "spin_speed", r.spin_speed);

    // Particle config
    cJSON* p = cJSON_AddObjectToObject(root, "particles");
    cJSON_AddStringToObject(p, "shape", ParticleShapeName(r.particle_shape));
    cJSON_AddStringToObject(p, "motion", ParticleMotionName(r.particle_motion));
    cJSON_AddNumberToObject(p, "density", r.particle_density);
    cJSON_AddNumberToObject(p, "speed", r.particle_speed);
    cJSON_AddNumberToObject(p, "wind", r.wind_sway);
    cJSON_AddBoolToObject(p, "depth_3d", r.depth_3d);
    cJSON_AddBoolToObject(p, "trails", r.trails_enabled);

    // Interaction bindings
    cJSON* inter = cJSON_AddObjectToObject(root, "interactions");
    cJSON_AddStringToObject(inter, "tap", FestivalRegistry::EffectName(r.tap_effect));
    cJSON_AddStringToObject(inter, "double_tap", FestivalRegistry::EffectName(r.double_tap_effect));
    cJSON_AddStringToObject(inter, "blow", FestivalRegistry::EffectName(r.blow_effect));

    // Doodle payload
    if (r.motif_mode == MotifMode::kNeonDoodle || r.doodle_count > 0) {
        cJSON* d = cJSON_AddObjectToObject(root, "doodle");
        cJSON* pal = cJSON_AddArrayToObject(d, "palette");
        for (int i = 0; i < kDoodlePaletteSize; ++i) {
            FormatHexColor(r.doodle_palette[i], hex);
            cJSON_AddItemToArray(pal, cJSON_CreateString(hex));
        }
        cJSON* pts = cJSON_AddArrayToObject(d, "pts");
        const int cnt = std::min<int>(r.doodle_count, kMaxDoodlePoints);
        for (int i = 0; i < cnt; ++i) {
            cJSON* pt = cJSON_CreateArray();
            cJSON_AddItemToArray(pt, cJSON_CreateNumber(r.doodle_points[i].x));
            cJSON_AddItemToArray(pt, cJSON_CreateNumber(r.doodle_points[i].y));
            cJSON_AddItemToArray(pt, cJSON_CreateNumber(r.doodle_points[i].color_idx));
            cJSON_AddItemToArray(pt, cJSON_CreateNumber(r.doodle_points[i].flags));
            cJSON_AddItemToArray(pts, pt);
        }
    }

    // Pixel art payload (compact 1024-char hex string in PSRAM-friendly heap)
    if (r.motif_mode == MotifMode::kPixelArt || r.has_pixel_art) {
        cJSON* px = cJSON_AddObjectToObject(root, "pixel");
        cJSON* pal = cJSON_AddArrayToObject(px, "palette");
        for (int i = 0; i < kPixelPaletteSize; ++i) {
            FormatHexColor(r.pixel_palette[i], hex);
            cJSON_AddItemToArray(pal, cJSON_CreateString(hex));
        }
        std::string data;
        data.resize(kPixelCount);
        for (int i = 0; i < kPixelNibbleBytes; ++i) {
            data[i * 2] = HexChar(static_cast<uint8_t>(r.pixel_nibbles[i] >> 4));
            data[i * 2 + 1] = HexChar(static_cast<uint8_t>(r.pixel_nibbles[i] & 0x0Fu));
        }
        cJSON_AddStringToObject(px, "data", data.c_str());
    }

    return root;
}

bool SceneRecipe::FromJson(const cJSON* root, SceneRecipe& out) {
    if (!cJSON_IsObject(root)) return false;

    out.ResetDefaults();
    const cJSON* j_name = cJSON_GetObjectItemCaseSensitive(root, "name");
    if (cJSON_IsString(j_name) && j_name->valuestring != nullptr) {
        CopyTruncated(out.name, sizeof(out.name), j_name->valuestring);
    }
    const cJSON* j_greet = cJSON_GetObjectItemCaseSensitive(root, "greeting");
    if (cJSON_IsString(j_greet) && j_greet->valuestring != nullptr) {
        CopyTruncated(out.greeting, sizeof(out.greeting), j_greet->valuestring);
    }
    out.primary_color = ParseHexColor(cJSON_GetObjectItemCaseSensitive(root, "primary"), 0x38BDF8);
    out.secondary_color =
        ParseHexColor(cJSON_GetObjectItemCaseSensitive(root, "secondary"), 0x818CF8);
    out.particle_color =
        ParseHexColor(cJSON_GetObjectItemCaseSensitive(root, "particle_color"), 0xFEF3C7);
    const cJSON* j_glow = cJSON_GetObjectItemCaseSensitive(root, "glow");
    if (cJSON_IsNumber(j_glow)) {
        out.glow_intensity = static_cast<uint8_t>(std::clamp(j_glow->valueint, 0, 100));
    }

    const cJSON* j_mode = cJSON_GetObjectItemCaseSensitive(root, "motif_mode");
    if (cJSON_IsString(j_mode) && j_mode->valuestring != nullptr) {
        out.motif_mode = ParseMotifMode(j_mode->valuestring);
    }
    const cJSON* j_tpl = cJSON_GetObjectItemCaseSensitive(root, "template");
    if (cJSON_IsString(j_tpl) && j_tpl->valuestring != nullptr) {
        out.builtin_template = ParseTemplate(j_tpl->valuestring);
    }
    const cJSON* j_var = cJSON_GetObjectItemCaseSensitive(root, "variant");
    if (cJSON_IsNumber(j_var)) {
        out.template_variant = static_cast<uint8_t>(std::clamp(j_var->valueint, 0, 2));
    }
    const cJSON* j_spin = cJSON_GetObjectItemCaseSensitive(root, "spin_speed");
    if (cJSON_IsNumber(j_spin)) {
        out.spin_speed = static_cast<uint8_t>(std::clamp(j_spin->valueint, 15, 95));
    }

    const cJSON* p = cJSON_GetObjectItemCaseSensitive(root, "particles");
    if (cJSON_IsObject(p)) {
        const cJSON* sh = cJSON_GetObjectItemCaseSensitive(p, "shape");
        if (cJSON_IsString(sh)) out.particle_shape = ParseParticleShape(sh->valuestring);
        const cJSON* mo = cJSON_GetObjectItemCaseSensitive(p, "motion");
        if (cJSON_IsString(mo)) out.particle_motion = ParseParticleMotion(mo->valuestring);
        const cJSON* dn = cJSON_GetObjectItemCaseSensitive(p, "density");
        if (cJSON_IsNumber(dn)) out.particle_density = static_cast<uint8_t>(dn->valueint);
        const cJSON* sp = cJSON_GetObjectItemCaseSensitive(p, "speed");
        if (cJSON_IsNumber(sp)) out.particle_speed = static_cast<uint8_t>(sp->valueint);
        const cJSON* wi = cJSON_GetObjectItemCaseSensitive(p, "wind");
        if (cJSON_IsNumber(wi)) out.wind_sway = static_cast<uint8_t>(wi->valueint);
        const cJSON* d3 = cJSON_GetObjectItemCaseSensitive(p, "depth_3d");
        if (cJSON_IsBool(d3)) out.depth_3d = cJSON_IsTrue(d3);
        const cJSON* tr = cJSON_GetObjectItemCaseSensitive(p, "trails");
        if (cJSON_IsBool(tr)) out.trails_enabled = cJSON_IsTrue(tr);
    }

    const cJSON* inter = cJSON_GetObjectItemCaseSensitive(root, "interactions");
    if (cJSON_IsObject(inter)) {
        const cJSON* tap = cJSON_GetObjectItemCaseSensitive(inter, "tap");
        if (cJSON_IsString(tap)) {
            EffectType e = FestivalRegistry::ParseEffect(tap->valuestring);
            if (e != EffectType::kNone) out.tap_effect = e;
        }
        const cJSON* dtap = cJSON_GetObjectItemCaseSensitive(inter, "double_tap");
        if (cJSON_IsString(dtap)) {
            EffectType e = FestivalRegistry::ParseEffect(dtap->valuestring);
            if (e != EffectType::kNone) out.double_tap_effect = e;
        }
        const cJSON* blow = cJSON_GetObjectItemCaseSensitive(inter, "blow");
        if (cJSON_IsString(blow)) {
            EffectType e = FestivalRegistry::ParseEffect(blow->valuestring);
            if (e != EffectType::kNone) out.blow_effect = e;
        }
    }

    const cJSON* d = cJSON_GetObjectItemCaseSensitive(root, "doodle");
    if (cJSON_IsObject(d)) {
        const cJSON* pal = cJSON_GetObjectItemCaseSensitive(d, "palette");
        if (cJSON_IsArray(pal)) {
            int idx = 0;
            const cJSON* item = nullptr;
            cJSON_ArrayForEach(item, pal) {
                if (idx >= kDoodlePaletteSize) break;
                out.doodle_palette[idx] = ParseHexColor(item, out.doodle_palette[idx]);
                ++idx;
            }
        }
        const cJSON* pts = cJSON_GetObjectItemCaseSensitive(d, "pts");
        if (cJSON_IsArray(pts)) {
            int cnt = 0;
            const cJSON* pt = nullptr;
            cJSON_ArrayForEach(pt, pts) {
                if (cnt >= kMaxDoodlePoints) break;
                if (!cJSON_IsArray(pt) || cJSON_GetArraySize(pt) < 2) continue;
                const cJSON* jx = cJSON_GetArrayItem(pt, 0);
                const cJSON* jy = cJSON_GetArrayItem(pt, 1);
                const cJSON* jc = cJSON_GetArrayItem(pt, 2);
                const cJSON* jf = cJSON_GetArrayItem(pt, 3);
                DoodlePoint dp;
                dp.x = static_cast<uint8_t>(std::clamp(jx ? jx->valueint : 128, 0, 255));
                dp.y = static_cast<uint8_t>(std::clamp(jy ? jy->valueint : 128, 0, 255));
                dp.color_idx =
                    static_cast<uint8_t>(std::clamp(jc ? jc->valueint : 0, 0, kDoodlePaletteSize - 1));
                dp.flags = static_cast<uint8_t>((jf ? jf->valueint : 0) & 0xFF);
                out.doodle_points[cnt++] = dp;
            }
            out.doodle_count = static_cast<uint8_t>(cnt);
        }
    }

    const cJSON* px = cJSON_GetObjectItemCaseSensitive(root, "pixel");
    if (cJSON_IsObject(px)) {
        const cJSON* pal = cJSON_GetObjectItemCaseSensitive(px, "palette");
        if (cJSON_IsArray(pal)) {
            int idx = 0;
            const cJSON* item = nullptr;
            cJSON_ArrayForEach(item, pal) {
                if (idx >= kPixelPaletteSize) break;
                out.pixel_palette[idx] = ParseHexColor(item, 0x000000);
                ++idx;
            }
        }
        out.pixel_palette[0] = 0x000000;
        const cJSON* data = cJSON_GetObjectItemCaseSensitive(px, "data");
        if (cJSON_IsString(data) && data->valuestring != nullptr) {
            const char* s = data->valuestring;
            const size_t len = std::min<size_t>(std::strlen(s), kPixelCount);
            bool any_lit = false;
            out.pixel_nibbles.fill(0);
            for (size_t i = 0; i < len; ++i) {
                const uint8_t nib = static_cast<uint8_t>(HexVal(s[i]) & 0x0F);
                if (nib != 0) any_lit = true;
                if ((i & 1u) == 0) {
                    out.pixel_nibbles[i >> 1] = static_cast<uint8_t>(nib << 4);
                } else {
                    out.pixel_nibbles[i >> 1] |= nib;
                }
            }
            out.has_pixel_art = any_lit;
        }
    }

    out.Sanitize();
    return true;
}

// ==================== SceneSlotStore (4 compact binary NVS slots) ====================

const char* SceneSlotStore::NvsKeyForSlot(int slot_1_to_4) {
    switch (slot_1_to_4) {
        case 1: return "slot_1";
        case 2: return "slot_2";
        case 3: return "slot_3";
        case 4: return "slot_4";
        default: return nullptr;
    }
}

int SceneSlotStore::ParseSlotId(const std::string& id_or_alias) {
    if (id_or_alias == "custom_1" || id_or_alias == "slot_1" ||
        id_or_alias.find("自定义1") != std::string::npos ||
        id_or_alias.find("槽位1") != std::string::npos ||
        id_or_alias.find("工坊1") != std::string::npos) {
        return 1;
    }
    if (id_or_alias == "custom_2" || id_or_alias == "slot_2" ||
        id_or_alias.find("自定义2") != std::string::npos ||
        id_or_alias.find("槽位2") != std::string::npos ||
        id_or_alias.find("工坊2") != std::string::npos) {
        return 2;
    }
    if (id_or_alias == "custom_3" || id_or_alias == "slot_3" ||
        id_or_alias.find("自定义3") != std::string::npos ||
        id_or_alias.find("槽位3") != std::string::npos ||
        id_or_alias.find("工坊3") != std::string::npos) {
        return 3;
    }
    if (id_or_alias == "custom_4" || id_or_alias == "slot_4" ||
        id_or_alias.find("自定义4") != std::string::npos ||
        id_or_alias.find("槽位4") != std::string::npos ||
        id_or_alias.find("工坊4") != std::string::npos) {
        return 4;
    }
    return 0;
}

std::string SceneSlotStore::SlotIdString(int slot_1_to_4) {
    return "custom_" + std::to_string(std::clamp(slot_1_to_4, 1, kSlotCount));
}

void SceneSlotStore::LoadMetadata() {
    nvs_handle_t h = 0;
    if (nvs_open(HoloFestConfig::kNamespace, NVS_READONLY, &h) != ESP_OK) {
        return;
    }
    for (int s = 1; s <= kSlotCount; ++s) {
        meta_[s - 1] = CustomSlotMeta{};
        const char* key = NvsKeyForSlot(s);
        size_t blob_len = 0;
        if (nvs_get_blob(h, key, nullptr, &blob_len) != ESP_OK ||
            blob_len < sizeof(BinaryHeader)) {
            continue;
        }
        std::vector<uint8_t> buf(blob_len);
        if (nvs_get_blob(h, key, buf.data(), &blob_len) != ESP_OK) {
            continue;
        }
        BinaryHeader hdr = {};
        std::memcpy(&hdr, buf.data(), sizeof(hdr));
        if (hdr.magic != kBlobMagic || hdr.version != kBlobVersion) {
            continue;
        }
        hdr.name[sizeof(hdr.name) - 1] = '\0';
        meta_[s - 1].used = true;
        meta_[s - 1].name = hdr.name[0] ? hdr.name : ("自定义 " + std::to_string(s));
        meta_[s - 1].motif_mode = static_cast<MotifMode>(hdr.motif_mode);
        meta_[s - 1].primary_color = hdr.primary_color & 0xFFFFFFu;
    }
    nvs_close(h);
}

bool SceneSlotStore::SaveSlot(int slot_1_to_4, const SceneRecipe& recipe) {
    const char* key = NvsKeyForSlot(slot_1_to_4);
    if (key == nullptr) return false;

    BinaryHeader hdr = {};
    hdr.magic = kBlobMagic;
    hdr.version = kBlobVersion;
    hdr.motif_mode = static_cast<uint8_t>(recipe.motif_mode);
    hdr.builtin_template = static_cast<uint8_t>(recipe.builtin_template);
    hdr.glow_intensity = recipe.glow_intensity;
    hdr.primary_color = recipe.primary_color;
    hdr.secondary_color = recipe.secondary_color;
    hdr.particle_color = recipe.particle_color;
    hdr.particle_shape = static_cast<uint8_t>(recipe.particle_shape);
    hdr.particle_motion = static_cast<uint8_t>(recipe.particle_motion);
    hdr.particle_density = recipe.particle_density;
    hdr.particle_speed = recipe.particle_speed;
    hdr.wind_sway = recipe.wind_sway;
    hdr.flags = static_cast<uint8_t>((recipe.depth_3d ? 1u : 0u) |
                                     (recipe.trails_enabled ? 2u : 0u) |
                                     ((recipe.template_variant & 0x03u) << 4));
    hdr.tap_effect = static_cast<uint8_t>(recipe.tap_effect);
    hdr.double_tap_effect = static_cast<uint8_t>(recipe.double_tap_effect);
    hdr.blow_effect = static_cast<uint8_t>(recipe.blow_effect);
    hdr.doodle_count = std::min<uint8_t>(recipe.doodle_count, SceneRecipe::kMaxDoodlePoints);
    CopyTruncated(hdr.name, sizeof(hdr.name), recipe.name);
    CopyTruncated(hdr.greeting, sizeof(hdr.greeting), recipe.greeting);

    // Pack only the active motif payload so NVS usage stays minimal (105B..670B per slot!).
    size_t extra_bytes = 0;
    if (recipe.motif_mode == MotifMode::kNeonDoodle) {
        extra_bytes = sizeof(uint32_t) * SceneRecipe::kDoodlePaletteSize +
                      sizeof(DoodlePoint) * hdr.doodle_count;
    } else if (recipe.motif_mode == MotifMode::kPixelArt) {
        extra_bytes = (SceneRecipe::kPixelPaletteSize * 3) + SceneRecipe::kPixelNibbleBytes;
    }

    std::vector<uint8_t> blob(sizeof(BinaryHeader) + extra_bytes);
    std::memcpy(blob.data(), &hdr, sizeof(BinaryHeader));
    uint8_t* cursor = blob.data() + sizeof(BinaryHeader);

    if (recipe.motif_mode == MotifMode::kNeonDoodle) {
        std::memcpy(cursor, recipe.doodle_palette.data(),
                    sizeof(uint32_t) * SceneRecipe::kDoodlePaletteSize);
        cursor += sizeof(uint32_t) * SceneRecipe::kDoodlePaletteSize;
        if (hdr.doodle_count > 0) {
            std::memcpy(cursor, recipe.doodle_points.data(),
                        sizeof(DoodlePoint) * hdr.doodle_count);
        }
    } else if (recipe.motif_mode == MotifMode::kPixelArt) {
        for (int i = 0; i < SceneRecipe::kPixelPaletteSize; ++i) {
            const uint32_t rgb = recipe.pixel_palette[i];
            cursor[0] = static_cast<uint8_t>((rgb >> 16) & 0xFFu);
            cursor[1] = static_cast<uint8_t>((rgb >> 8) & 0xFFu);
            cursor[2] = static_cast<uint8_t>(rgb & 0xFFu);
            cursor += 3;
        }
        std::memcpy(cursor, recipe.pixel_nibbles.data(), SceneRecipe::kPixelNibbleBytes);
    }

    nvs_handle_t h = 0;
    esp_err_t err = nvs_open(HoloFestConfig::kNamespace, NVS_READWRITE, &h);
    if (err != ESP_OK) {
        ESP_LOGE(kTag, "nvs_open failed for %s: %s", key, esp_err_to_name(err));
        return false;
    }
    err = nvs_set_blob(h, key, blob.data(), blob.size());
    if (err == ESP_OK) {
        err = nvs_commit(h);
    }
    nvs_close(h);

    if (err != ESP_OK) {
        ESP_LOGE(kTag, "Failed to save NVS blob %s (%u bytes): %s", key,
                 static_cast<unsigned>(blob.size()), esp_err_to_name(err));
        return false;
    }

    meta_[slot_1_to_4 - 1].used = true;
    meta_[slot_1_to_4 - 1].name = hdr.name;
    meta_[slot_1_to_4 - 1].motif_mode = recipe.motif_mode;
    meta_[slot_1_to_4 - 1].primary_color = recipe.primary_color;
    ESP_LOGI(kTag, "Saved DIY slot %s '%s' (%u bytes in NVS)", key, hdr.name,
             static_cast<unsigned>(blob.size()));
    return true;
}

bool SceneSlotStore::LoadSlot(int slot_1_to_4, SceneRecipe& out) const {
    const char* key = NvsKeyForSlot(slot_1_to_4);
    if (key == nullptr) return false;

    nvs_handle_t h = 0;
    if (nvs_open(HoloFestConfig::kNamespace, NVS_READONLY, &h) != ESP_OK) {
        return false;
    }
    size_t blob_len = 0;
    if (nvs_get_blob(h, key, nullptr, &blob_len) != ESP_OK || blob_len < sizeof(BinaryHeader)) {
        nvs_close(h);
        return false;
    }
    std::vector<uint8_t> blob(blob_len);
    esp_err_t err = nvs_get_blob(h, key, blob.data(), &blob_len);
    nvs_close(h);
    if (err != ESP_OK) return false;

    BinaryHeader hdr = {};
    std::memcpy(&hdr, blob.data(), sizeof(BinaryHeader));
    if (hdr.magic != kBlobMagic || hdr.version != kBlobVersion) {
        return false;
    }

    out.ResetDefaults();
    CopyTruncated(out.name, sizeof(out.name), hdr.name);
    CopyTruncated(out.greeting, sizeof(out.greeting), hdr.greeting);
    out.motif_mode = static_cast<MotifMode>(hdr.motif_mode);
    out.builtin_template = static_cast<VisualTemplate>(hdr.builtin_template);
    out.glow_intensity = hdr.glow_intensity;
    out.primary_color = hdr.primary_color;
    out.secondary_color = hdr.secondary_color;
    out.particle_color = hdr.particle_color;
    out.particle_shape = static_cast<ParticleShape>(hdr.particle_shape);
    out.particle_motion = static_cast<ParticleMotion>(hdr.particle_motion);
    out.particle_density = hdr.particle_density;
    out.particle_speed = hdr.particle_speed;
    out.wind_sway = hdr.wind_sway;
    out.depth_3d = (hdr.flags & 1u) != 0;
    out.trails_enabled = (hdr.flags & 2u) != 0;
    out.template_variant = static_cast<uint8_t>((hdr.flags >> 4) & 0x03u);
    out.tap_effect = static_cast<EffectType>(hdr.tap_effect);
    out.double_tap_effect = static_cast<EffectType>(hdr.double_tap_effect);
    out.blow_effect = static_cast<EffectType>(hdr.blow_effect);

    const uint8_t* cursor = blob.data() + sizeof(BinaryHeader);
    const size_t rem = blob_len - sizeof(BinaryHeader);

    if (out.motif_mode == MotifMode::kNeonDoodle) {
        const size_t pal_bytes = sizeof(uint32_t) * SceneRecipe::kDoodlePaletteSize;
        const size_t cnt = std::min<size_t>(hdr.doodle_count, SceneRecipe::kMaxDoodlePoints);
        const size_t pts_bytes = sizeof(DoodlePoint) * cnt;
        if (rem >= pal_bytes + pts_bytes) {
            std::memcpy(out.doodle_palette.data(), cursor, pal_bytes);
            cursor += pal_bytes;
            if (cnt > 0) {
                std::memcpy(out.doodle_points.data(), cursor, pts_bytes);
            }
            out.doodle_count = static_cast<uint8_t>(cnt);
        }
    } else if (out.motif_mode == MotifMode::kPixelArt) {
        const size_t need = (SceneRecipe::kPixelPaletteSize * 3) + SceneRecipe::kPixelNibbleBytes;
        if (rem >= need) {
            for (int i = 0; i < SceneRecipe::kPixelPaletteSize; ++i) {
                out.pixel_palette[i] = (static_cast<uint32_t>(cursor[0]) << 16) |
                                       (static_cast<uint32_t>(cursor[1]) << 8) |
                                       static_cast<uint32_t>(cursor[2]);
                cursor += 3;
            }
            std::memcpy(out.pixel_nibbles.data(), cursor, SceneRecipe::kPixelNibbleBytes);
            out.has_pixel_art = true;
        }
    }

    out.Sanitize();
    return true;
}

bool SceneSlotStore::DeleteSlot(int slot_1_to_4) {
    const char* key = NvsKeyForSlot(slot_1_to_4);
    if (key == nullptr) return false;

    nvs_handle_t h = 0;
    if (nvs_open(HoloFestConfig::kNamespace, NVS_READWRITE, &h) == ESP_OK) {
        nvs_erase_key(h, key);
        nvs_commit(h);
        nvs_close(h);
    }
    meta_[slot_1_to_4 - 1] = CustomSlotMeta{};
    return true;
}

CustomSlotMeta SceneSlotStore::GetMeta(int slot_1_to_4) const {
    if (slot_1_to_4 < 1 || slot_1_to_4 > kSlotCount) return CustomSlotMeta{};
    return meta_[slot_1_to_4 - 1];
}

}  // namespace holofest
