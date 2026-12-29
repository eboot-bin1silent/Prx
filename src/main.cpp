/*
 * ============================================================================
 *  GTAV_InGame_Msg — GoldHEN PRX Plugin for Grand Theft Auto V (PS4)
 *  يعرض رسالة نصية عادية داخل اللعبة (RAGE HUD Native) — بدون إشعار نظام PS4
 *  وبدون أي Mod Menu.
 *
 *  مبني وفق معمارية GoldHEN_Plugins_SDK + OpenOrbis PS4 Toolchain.
 * ============================================================================
 */

#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <stdio.h>

#include <GoldHEN/Common.h>
#include <GoldHEN/Detour.h>
#include <orbis/libkernel.h>

#include "invoker.hpp"
#include "gta5_natives.hpp"

#define attr_public __attribute__((visibility("default")))

// ----------------------------------------------------------------------------
// 1) بيانات التعريف القياسية لـ GoldHEN Plugin Loader
// ----------------------------------------------------------------------------
attr_public const char* g_pluginName    = "GTAV_InGame_Msg";
attr_public const char* g_pluginDesc    = "Displays a plain in-game RAGE HUD message inside GTA V (no PS4 notification, no menu)";
attr_public const char* g_pluginAuth    = "PS4Dev";
attr_public uint32_t    g_pluginVersion = 0x00010000; // v1.00

static const char* PLUGIN_MESSAGE = "~g~GoldHEN PRX~w~ Loaded Inside ~y~GTA V~w~!";

// ----------------------------------------------------------------------------
// 2) بصمة التحقق + عنوان Frame Hook الآمن لنسخة GTA V CUSA00411 v1.57
//    ملاحظة: GET_PLAYER_PED في 0xAA9310 لا يحتوي أي تعليمة RIP-relative في أول
//    14 بايت، لذلك فإن GoldHEN Detour ينقله بأمان دون كسر الترامبولين.
// ----------------------------------------------------------------------------
static constexpr uint64_t RVA_GET_PLAYER_PED    = 0xAA9310;
static constexpr uint64_t RVA_GET_FRAME_COUNT   = 0x9F6430;
static constexpr uint64_t RVA_COMMAND_HASH_TBL  = 0x3E0F910;

static const uint8_t GTA5_157_PROLOGUE[14] = {
    0x55, 0x48, 0x89, 0xE5, 0x53, 0x50, 0x48,
    0x89, 0xFB, 0x48, 0x8B, 0x43, 0x10, 0x8B
};

static Detour   g_frame_detour;
static bool     g_hook_installed   = false;
static bool     g_natives_ready    = false;
static bool     g_message_shown    = false;
static int      g_last_frame       = -1;
static uint32_t g_gameplay_frames  = 0;

typedef int64_t (*native_handler_t)(rage::scrNativeCallContext*);

// ----------------------------------------------------------------------------
// 3) دالة عرض الرسالة داخل محرك اللعبة (تُستدعى حصراً من خيط السكربت)
// ----------------------------------------------------------------------------
static void show_ingame_message(const char* text) {
    // رسالة عادية أسفل الشاشة (Subtitle) — ليست PS4 Notification ولا Mod Menu
    gta5::invoke_hash<void>(gta5::hash::BEGIN_TEXT_COMMAND_PRINT, "STRING");
    gta5::invoke_hash<void>(gta5::hash::ADD_TEXT_COMPONENT_SUBSTRING_PLAYER_NAME, text);
    gta5::invoke_hash<void>(gta5::hash::END_TEXT_COMMAND_PRINT, 5000, 1);
}

// ----------------------------------------------------------------------------
// 4) دالة التحديث لكل إطار (تعمل داخل خيط السكربت الخاص بـ GTA V)
// ----------------------------------------------------------------------------
static void on_game_tick() {
    if (!g_natives_ready) {
        g_natives_ready = gta5::init_native_table(RVA_COMMAND_HASH_TBL);
        if (!g_natives_ready) return;
    }

    // إظهار الرسالة تلقائياً مرة واحدة بعد انتهاء شاشة التحميل ودخول اللعب
    if (!g_message_shown && !gta5::is_loading_screen_active()) {
        // ننتظر ~180 إطاراً (~3 ثوانٍ) بعد انتهاء التحميل لضمان استقرار الـ HUD
        if (++g_gameplay_frames >= 180) {
            show_ingame_message(PLUGIN_MESSAGE);
            g_message_shown = true;
        }
    }
}

// ----------------------------------------------------------------------------
// 5) Hook على GET_PLAYER_PED — يضمن التنفيذ داخل rage::scrThread الصحيح
// ----------------------------------------------------------------------------
static int64_t hk_get_player_ped(rage::scrNativeCallContext* ctx) {
    // منع تكرار التنفيذ أكثر من مرة في نفس الإطار باستخدام GET_FRAME_COUNT
    int frame = rage::invoke_rva<int>(RVA_GET_FRAME_COUNT);
    if (frame != g_last_frame) {
        g_last_frame = frame;
        on_game_tick();
    }

    return Detour_Stub(&g_frame_detour, native_handler_t, ctx);
}

static bool verify_and_install_hook() {
    if (!rage::resolve_eboot_base()) {
        klog("[%s] Failed to resolve eboot base address\n", g_pluginName);
        return false;
    }

    const uint8_t* target = reinterpret_cast<const uint8_t*>(rage::g_eboot_base + RVA_GET_PLAYER_PED);
    for (size_t i = 0; i < sizeof(GTA5_157_PROLOGUE); ++i) {
        if (target[i] != GTA5_157_PROLOGUE[i]) {
            klog("[%s] Prologue mismatch at RVA 0x%llX (got 0x%02X, expected 0x%02X). Refusing hook!\n",
                 g_pluginName, (unsigned long long)RVA_GET_PLAYER_PED, target[i], GTA5_157_PROLOGUE[i]);
            return false;
        }
    }

    Detour_Construct(&g_frame_detour, DetourMode_x64);
    void* stub = Detour_DetourFunction(
        &g_frame_detour,
        rage::g_eboot_base + RVA_GET_PLAYER_PED,
        reinterpret_cast<void*>(&hk_get_player_ped)
    );

    g_hook_installed = (stub != nullptr);
    klog("[%s] Frame hook %s at 0x%llX\n",
         g_pluginName,
         g_hook_installed ? "INSTALLED" : "FAILED",
         (unsigned long long)(rage::g_eboot_base + RVA_GET_PLAYER_PED));

    return g_hook_installed;
}

// ----------------------------------------------------------------------------
// 6) نقاط دخول GoldHEN PRX (بدون كائنات C++ ثابتة في .init_array)
// ----------------------------------------------------------------------------
extern "C" {

attr_public int32_t plugin_load(int32_t argc, const char* argv[]) {
    (void)argc; (void)argv;
    return 0;
}

attr_public int32_t plugin_unload(int32_t argc, const char* argv[]) {
    (void)argc; (void)argv;
    if (g_hook_installed) {
        Detour_RestoreFunction(&g_frame_detour);
        Detour_Destroy(&g_frame_detour);
        g_hook_installed = false;
    }
    return 0;
}

int module_start(size_t argc, const void* argp) {
    (void)argc; (void)argp;
    klog("[%s] module_start — targeting GTA V (CUSA00411)\n", g_pluginName);
    verify_and_install_hook();
    return 0;
}

int module_stop(size_t argc, const void* argp) {
    (void)argc; (void)argp;
    return plugin_unload(0, nullptr);
}

} // extern "C"
