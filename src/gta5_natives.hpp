#pragma once
#include <stdint.h>
#include <string.h>
#include "invoker.hpp"

// ============================================================================
//  فك تشفير جدول Natives لـ GTA V من الذاكرة الحية (rage::scrCommandHash)
//  مهم جداً:
//  الهاشات المدوّنة في خانة b323 أدناه هي هاشات المرجع القياسية (2013/b323).
//  لعبة GTA V تغيّر هاشات الـ Natives مع كل تحديث عبر Crossmap.
//  لإصدار PS4 1.57 (CUSA00411)، يمكنك تمرير جدول Crossmap الخاص بالتحديث
//  أو تعبئة هاش 1.57 المحدّث لكل دالة HUD هنا.
// ============================================================================

namespace gta5 {

namespace hash {
    // التحقق من صحة الجدول (هاش GET_HASH_KEY المعتمد في PS4 CUSA00411 v1.57)
    static constexpr uint64_t GET_HASH_KEY_157 = 0x70E57E9927B6BA58ULL;

    // ------------------------------------------------------------------------
    // دوال الرسائل النصية العادية في HUD (يرجى مطابقتها مع Crossmap إصدارك 1.57)
    // القيم الافتراضية هنا هي هاشات b323 المرجعية للتوضيح:
    // ------------------------------------------------------------------------
    static constexpr uint64_t BEGIN_TEXT_COMMAND_PRINT                  = 0xB87A37EEB7FAA67DULL;
    static constexpr uint64_t END_TEXT_COMMAND_PRINT                    = 0x9D77056A530643F6ULL;

    static constexpr uint64_t BEGIN_TEXT_COMMAND_DISPLAY_HELP           = 0x8509B634FBE7DA11ULL;
    static constexpr uint64_t END_TEXT_COMMAND_DISPLAY_HELP             = 0x238FFE5C7B0498A6ULL;

    static constexpr uint64_t BEGIN_TEXT_COMMAND_THEFEED_POST           = 0x202709F4C58A0424ULL;
    static constexpr uint64_t END_TEXT_COMMAND_THEFEED_POST_TICKER      = 0x2ED7843F8F801023ULL;

    static constexpr uint64_t BEGIN_TEXT_COMMAND_DISPLAY_TEXT           = 0x25FBB336DF1804CBULL;
    static constexpr uint64_t END_TEXT_COMMAND_DISPLAY_TEXT             = 0xCD015E5BB0D96A57ULL;
    static constexpr uint64_t SET_TEXT_FONT                             = 0x66E0276CC5F6B9DAULL;
    static constexpr uint64_t SET_TEXT_SCALE                            = 0x07C837F9A01C34C9ULL;
    static constexpr uint64_t SET_TEXT_COLOUR                           = 0xBE6B23FFA53FB442ULL;
    static constexpr uint64_t SET_TEXT_OUTLINE                          = 0x2513DFB0FB8400FEULL;

    static constexpr uint64_t ADD_TEXT_COMPONENT_SUBSTRING_PLAYER_NAME  = 0x6C188BE134E074AAULL;
    static constexpr uint64_t GET_IS_LOADING_SCREEN_ACTIVE              = 0x10D0A8F259E93EC3ULL;
    static constexpr uint64_t IS_CONTROL_PRESSED                        = 0xF3A21BCD95725A4AULL;
} // namespace hash

struct NativeSlot {
    uint64_t hash;
    void*    fn;
};

static constexpr uint32_t TABLE_SLOTS = 16384;
static constexpr uint32_t TABLE_MASK  = TABLE_SLOTS - 1;

inline NativeSlot g_table[TABLE_SLOTS];
inline uint32_t   g_table_count = 0;

inline void insert_slot(uint64_t h, void* fn) {
    if (!h || g_table_count >= TABLE_SLOTS / 2) return;
    uint32_t i = static_cast<uint32_t>(h ^ (h >> 32)) & TABLE_MASK;
    for (;;) {
        if (g_table[i].hash == 0) {
            g_table[i].hash = h;
            g_table[i].fn   = fn;
            g_table_count++;
            return;
        }
        if (g_table[i].hash == h) {
            g_table[i].fn = fn;
            return;
        }
        i = (i + 1) & TABLE_MASK;
    }
}

inline void* find_native(uint64_t h) {
    if (!h || !g_table_count) return nullptr;
    uint32_t i = static_cast<uint32_t>(h ^ (h >> 32)) & TABLE_MASK;
    for (uint32_t p = 0; p < TABLE_SLOTS; ++p) {
        if (g_table[i].hash == 0) return nullptr;
        if (g_table[i].hash == h) return g_table[i].fn;
        i = (i + 1) & TABLE_MASK;
    }
    return nullptr;
}

inline bool init_native_table(uint64_t rva_table) {
    uintptr_t base = rage::g_eboot_base;
    if (!base) return false;

    memset(g_table, 0, sizeof(g_table));
    g_table_count = 0;

    static constexpr uint32_t BUCKET_COUNT    = 256;
    static constexpr uint32_t NODE_MAX_ENTRY  = 7;
    static constexpr uint64_t EBOOT_TEXT_SIZE = 0x2ECC000;

    uintptr_t table = base + rva_table;
    for (uint32_t b = 0; b < BUCKET_COUNT; ++b) {
        uintptr_t node = *reinterpret_cast<uintptr_t*>(table + 8ULL * b);
        for (uint32_t chain = 0; node && chain < 256; ++chain) {
            if (node <= 0x10000 || (node & 0xF) != 0) break;

            uint32_t node_key = *reinterpret_cast<uint32_t*>(node + 0x08);
            uint32_t ca       = *reinterpret_cast<uint32_t*>(node + 0x48);
            uint32_t cb       = *reinterpret_cast<uint32_t*>(node + 0x4C);
            uint32_t count    = ca ^ cb ^ static_cast<uint32_t>(node + 0x48);
            if (count > NODE_MAX_ENTRY) break;

            for (uint32_t i = 0; i < count; ++i) {
                uintptr_t field = node + 0x54 + 0x10 * static_cast<uintptr_t>(i);
                uint32_t ekey   = *reinterpret_cast<uint32_t*>(field + 8);
                uint32_t lo     = *reinterpret_cast<uint32_t*>(field)     ^ ekey ^ static_cast<uint32_t>(field);
                uint32_t hi     = *reinterpret_cast<uint32_t*>(field + 4) ^ ekey ^ static_cast<uint32_t>(field);
                uint64_t h      = (static_cast<uint64_t>(hi) << 32) | lo;

                void* fn = *reinterpret_cast<void**>(node + 0x10 + 8ULL * i);
                uintptr_t fp = reinterpret_cast<uintptr_t>(fn);
                if (fp >= base && fp < base + EBOOT_TEXT_SIZE) {
                    insert_slot(h, fn);
                }
            }

            uint32_t mask = node_key ^ static_cast<uint32_t>(node);
            uint32_t nlo  = *reinterpret_cast<uint32_t*>(node + 0x00) ^ mask;
            uint32_t nhi  = *reinterpret_cast<uint32_t*>(node + 0x04) ^ mask;
            node = (static_cast<uint64_t>(nhi) << 32) | nlo;
        }
    }

    // اختبار صحة الجدول عبر GET_HASH_KEY("gtalua") == 0x72B71C36
    void* fn = find_native(hash::GET_HASH_KEY_157);
    if (!fn) return false;

    rage::native_setup ctx;
    ctx.push("gtalua");
    reinterpret_cast<rage::native_fn_t>(fn)(&ctx);
    return ctx.get_return<uint32_t>() == 0x72B71C36u;
}

template <typename R, typename... Args>
inline R invoke_hash(uint64_t h, Args... args) {
    void* fn = find_native(h);
    if (!fn) {
        if constexpr (!__is_same(R, void)) return R{};
        else return;
    }

    rage::native_setup ctx;
    int dummy[] = { 0, ((ctx.push(args)), 0)... };
    (void)dummy;

    reinterpret_cast<rage::native_fn_t>(fn)(&ctx);
    ctx.set_vector_results();

    if constexpr (!__is_same(R, void)) {
        return ctx.get_return<R>();
    }
}

inline bool is_loading_screen_active() {
    return invoke_hash<int>(hash::GET_IS_LOADING_SCREEN_ACTIVE) != 0;
}

inline bool is_control_pressed(int pad_index, int control) {
    return invoke_hash<int>(hash::IS_CONTROL_PRESSED, pad_index, control) != 0;
}

} // namespace gta5
