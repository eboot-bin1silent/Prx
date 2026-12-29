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
attr_public const char* g_pluginDesc    = "Persistent banner test for GTA V CUSA00411 01.57";
attr_public const char* g_pluginAuth    = "PS4Dev";
attr_public uint32_t    g_pluginVersion = 0x00010000;

static constexpr uint64_t RVA_GET_PLAYER_PED   = 0xAA9310;
static constexpr uint64_t RVA_GET_FRAME_COUNT  = 0x9F6430;
static constexpr uint64_t RVA_COMMAND_HASH_TBL = 0x3E0F910;

static Detour   g_frame_detour;
static bool     g_hook_installed  = false;
static bool     g_logged_first_hk = false;
static bool     g_tried_natives   = false;
static bool     g_natives_ready   = false;
static int      g_last_frame      = -1;

typedef int64_t (*native_handler_t)(rage::scrNativeCallContext*);

static void send_ps4_notification(const char* msg) {
    OrbisNotificationRequest req;
    memset(&req, 0, sizeof(req));
    req.type = NotificationRequest;
    req.unk3 = 0;
    req.useIconImageUri = 0;
    req.targetId = -1;
    strncpy(req.message, msg, sizeof(req.message) - 1);
    int ret = sceKernelSendNotificationRequest(0, &req, sizeof(req), 0);
    klog("[%s] notify ret=%d\n", g_pluginName, ret);
}

static void draw_persistent_hud_text(const char* text, float x, float y, float scale) {
    gta5::invoke_hash<void>(gta5::hash::SET_TEXT_FONT, 0);
    gta5::invoke_hash<void>(gta5::hash::SET_TEXT_SCALE, scale, scale);
    gta5::invoke_hash<void>(gta5::hash::SET_TEXT_COLOUR, 255, 255, 255, 255);
    gta5::invoke_hash<void>(gta5::hash::SET_TEXT_OUTLINE);
    gta5::invoke_hash<void>(gta5::hash::BEGIN_TEXT_COMMAND_DISPLAY_TEXT, "STRING");
    gta5::invoke_hash<void>(gta5::hash::ADD_TEXT_COMPONENT_SUBSTRING_PLAYER_NAME, text);
    gta5::invoke_hash<void>(gta5::hash::END_TEXT_COMMAND_DISPLAY_TEXT, x, y);
}

static void on_game_tick() {
    if (!g_tried_natives) {
        g_tried_natives = true;
        klog("[%s] calling init_native_table...\n", g_pluginName);
        g_natives_ready = gta5::init_native_table(RVA_COMMAND_HASH_TBL);
        klog("[%s] init_native_table=%d count=%u\n", g_pluginName, g_natives_ready ? 1 : 0, gta5::g_table_count);
    }

    if (!g_natives_ready) return;

    draw_persistent_hud_text("GoldHEN PRX Active - Press L1 + R1", 0.015f, 0.03f, 0.40f);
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
    send_ps4_notification("GTAV_InGame_Msg Loaded");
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
