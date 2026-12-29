#include <stdint.h>
#include <stddef.h>
#include <string.h>

#include <GoldHEN/Common.h>
#include <GoldHEN/Detour.h>
#include <orbis/libkernel.h>

#include "invoker.hpp"
#include "gta5_natives.hpp"

#define attr_public __attribute__((visibility("default")))

attr_public const char* g_pluginName    = "GTAV_InGame_Msg";
attr_public const char* g_pluginDesc    = "HUD message hook for GTA V CUSA00411 01.57";
attr_public const char* g_pluginAuth    = "PS4Dev";
attr_public uint32_t    g_pluginVersion = 0x00010000;

static constexpr uint64_t RVA_GET_PLAYER_PED   = 0xAA9310;
static constexpr uint64_t RVA_GET_FRAME_COUNT  = 0x9F6430;
static constexpr uint64_t RVA_COMMAND_HASH_TBL = 0x3E0F910;

static constexpr bool ENABLE_NATIVE_MSG = true;

static Detour   g_frame_detour;
static bool     g_hook_installed  = false;
static bool     g_logged_first_hk = false;
static bool     g_natives_ready   = false;
static bool     g_message_shown   = false;
static int      g_last_frame      = -1;
static uint32_t g_gameplay_frames = 0;

typedef int64_t (*native_handler_t)(rage::scrNativeCallContext*);

static void show_ingame_message(const char* text) {
    gta5::invoke_hash<void>(gta5::hash::BEGIN_TEXT_COMMAND_PRINT, "STRING");
    gta5::invoke_hash<void>(gta5::hash::ADD_TEXT_COMPONENT_SUBSTRING_PLAYER_NAME, text);
    gta5::invoke_hash<void>(gta5::hash::END_TEXT_COMMAND_PRINT, 5000, 1);
}

static void on_game_tick() {
    if (!ENABLE_NATIVE_MSG) return;

    if (!g_natives_ready) {
        g_natives_ready = gta5::init_native_table(RVA_COMMAND_HASH_TBL);
        klog("[%s] init_native_table=%d\n", g_pluginName, g_natives_ready ? 1 : 0);
        if (!g_natives_ready) return;
    }

    if (!g_message_shown && !gta5::is_loading_screen_active()) {
        if (++g_gameplay_frames >= 180) {
            show_ingame_message("~g~GoldHEN PRX~w~ Loaded Inside ~y~GTA V~w~!");
            g_message_shown = true;
            klog("[%s] message sent\n", g_pluginName);
        }
    }
}

static int64_t hk_get_player_ped(rage::scrNativeCallContext* ctx) {
    if (!g_logged_first_hk) {
        g_logged_first_hk = true;
        klog("[%s] hk_get_player_ped hit!\n", g_pluginName);
    }

    int frame = rage::invoke_rva<int>(RVA_GET_FRAME_COUNT);
    if (frame != g_last_frame) {
        g_last_frame = frame;
        on_game_tick();
    }

    return Detour_Stub(&g_frame_detour, native_handler_t, ctx);
}

extern "C" {

attr_public int32_t plugin_load(int32_t argc, const char* argv[]) {
    (void)argc; (void)argv;
    klog("[%s] plugin_load called\n", g_pluginName);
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
    if (!rage::resolve_eboot_base()) {
        klog("[%s] resolve_eboot_base failed\n", g_pluginName);
        return 0;
    }

    klog("[%s] module_start | eboot_base_ok=1 | base=0x%llX\n",
         g_pluginName, static_cast<unsigned long long>(rage::g_eboot_base));

    const uint8_t* p = reinterpret_cast<const uint8_t*>(rage::g_eboot_base + RVA_GET_PLAYER_PED);
    klog("[%s] prologue: %02X %02X %02X %02X %02X %02X %02X %02X\n",
         g_pluginName, p[0], p[1], p[2], p[3], p[4], p[5], p[6], p[7]);

    Detour_Construct(&g_frame_detour, DetourMode_x64);
    void* stub = Detour_DetourFunction(
        &g_frame_detour,
        rage::g_eboot_base + RVA_GET_PLAYER_PED,
        reinterpret_cast<void*>(&hk_get_player_ped)
    );
    g_hook_installed = (stub != nullptr);
    klog("[%s] hook_installed=%d stub=%p\n", g_pluginName, g_hook_installed ? 1 : 0, stub);
    return 0;
}

int module_stop(size_t argc, const void* argp) {
    (void)argc; (void)argp;
    return plugin_unload(0, nullptr);
}

} // extern "C"
