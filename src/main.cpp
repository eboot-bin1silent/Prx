#include <stdint.h>
#include <stddef.h>
#include <string.h>

#include <GoldHEN/Common.h>
#include <GoldHEN/Detour.h>
#include <orbis/libkernel.h>

#include "invoker.hpp"

#define attr_public __attribute__((visibility("default")))

attr_public const char* g_pluginName    = "GTAV_InGame_Msg";
attr_public const char* g_pluginDesc    = "Persistent banner test for GTA V CUSA00411 01.57";
attr_public const char* g_pluginAuth    = "PS4Dev";
attr_public uint32_t    g_pluginVersion = 0x00010000;

static constexpr uint64_t RVA_GET_PLAYER_PED   = 0xAA9310;
static constexpr uint64_t RVA_GET_FRAME_COUNT  = 0x9F6430;

static Detour   g_frame_detour;
static bool     g_hook_installed  = false;
static bool     g_logged_first_hk = false;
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

// عناوين دوال الرسم داخل eboot (CUSA00411 v1.57)
static constexpr uint64_t RVA_IS_CONTROL_PRESSED             = 0x00A6A450;
static constexpr uint64_t RVA_BEGIN_TEXT_DISPLAY_HELP        = 0x9E0790;
static constexpr uint64_t RVA_END_TEXT_DISPLAY_HELP          = 0x9E07A0;
static constexpr uint64_t RVA_DRAW_RECT                      = 0x9CCAC0;
static constexpr uint64_t RVA_SET_TEXT_FONT                  = 0x9E19F0;
static constexpr uint64_t RVA_SET_TEXT_SCALE                 = 0x9E18D0;
static constexpr uint64_t RVA_SET_TEXT_COLOUR                = 0x9E18F0;
static constexpr uint64_t RVA_SET_TEXT_CENTRE                = 0x9E1930;
static constexpr uint64_t RVA_BEGIN_TEXT_DISPLAY             = 0x9E0690;
static constexpr uint64_t RVA_ADD_TEXT_SUBSTRING_PLAYER_NAME = 0x9E08F0;
static constexpr uint64_t RVA_END_TEXT_DISPLAY               = 0x9E06C0;

// ===== إعدادات شكل القائمة: غيّرها وجرّب =====
// الإحداثيات من 0 إلى 1، و (x, y) هي مركز المستطيل
static constexpr float MENU_X        = 0.85f;   // المركز أفقياً (أكبر = أقرب لليمين)
static constexpr float MENU_Y        = 0.20f;   // المركز عمودياً (أكبر = أنزل)
static constexpr float MENU_WIDTH    = 0.22f;
static constexpr float HEADER_HEIGHT = 0.06f;

static void draw_rect(float x, float y, float w, float h, int r, int g, int b, int a) {
    rage::invoke_rva<void>(RVA_DRAW_RECT, x, y, w, h, r, g, b, a, 0);
}

// يكتب نصاً يكون x هو منتصفه
static void draw_text_centered(const char* text, float x, float y, float scale) {
    rage::invoke_rva<void>(RVA_SET_TEXT_FONT, 1);
    rage::invoke_rva<void>(RVA_SET_TEXT_SCALE, scale, scale);
    rage::invoke_rva<void>(RVA_SET_TEXT_COLOUR, 255, 255, 255, 255);
    rage::invoke_rva<void>(RVA_SET_TEXT_CENTRE, 1);
    rage::invoke_rva<void>(RVA_BEGIN_TEXT_DISPLAY, "STRING");
    rage::invoke_rva<void>(RVA_ADD_TEXT_SUBSTRING_PLAYER_NAME, text);
    rage::invoke_rva<void>(RVA_END_TEXT_DISPLAY, x, y, 0);
}

static void draw_menu_header(const char* title) {
    draw_rect(MENU_X, MENU_Y, MENU_WIDTH, HEADER_HEIGHT, 20, 100, 200, 230);
    // y النص هو أعلاه، لذلك نرفعه قليلاً عن مركز المستطيل
    draw_text_centered(title, MENU_X, MENU_Y - 0.024f, 0.70f);
}

static void draw_help_box(const char* text) {
    rage::invoke_rva<void>(RVA_BEGIN_TEXT_DISPLAY_HELP, "STRING");
    rage::invoke_rva<void>(RVA_ADD_TEXT_SUBSTRING_PLAYER_NAME, text);
    rage::invoke_rva<void>(RVA_END_TEXT_DISPLAY_HELP, 0, 0, 0, -1);
}

// ===== الأزرار =====
static constexpr int CONTROL_L1 = 205;  // INPUT_FRONTEND_LB
static constexpr int CONTROL_R1 = 206;  // INPUT_FRONTEND_RB

static bool is_pressed(int control) {
    return rage::invoke_rva<int>(RVA_IS_CONTROL_PRESSED, 2, control) != 0;
}

static bool g_menu_open = false;
static bool g_combo_was_down = false;

static void on_game_tick() {
    // نبدّل الحالة مرة واحدة فقط عند بداية الضغط، لا في كل إطار
    bool combo_down = is_pressed(CONTROL_L1) && is_pressed(CONTROL_R1);
    if (combo_down && !g_combo_was_down) {
        g_menu_open = !g_menu_open;
    }
    g_combo_was_down = combo_down;

    if (g_menu_open) {
        draw_menu_header("SILENT MENU");
    } else {
        draw_help_box("Press ~INPUT_FRONTEND_LB~ + ~INPUT_FRONTEND_RB~");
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
