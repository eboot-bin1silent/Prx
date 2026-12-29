/*
 * GTAV_InGame_Msg — Smoke Test (Stability only, no native table / no HUD calls)
 */

#include <stdint.h>
#include <stddef.h>
#include <string.h>

#include <GoldHEN/Common.h>
#include <GoldHEN/Detour.h>
#include <orbis/libkernel.h>

#include "invoker.hpp"

#define attr_public __attribute__((visibility("default")))

attr_public const char* g_pluginName    = "GTAV_InGame_Msg_Test";
attr_public const char* g_pluginDesc    = "Stability test plugin for GoldHEN (no hooks/natives)";
attr_public const char* g_pluginAuth    = "PS4Dev";
attr_public uint32_t    g_pluginVersion = 0x00010000;

extern "C" {

attr_public int32_t plugin_load(int32_t argc, const char* argv[]) {
    (void)argc;
    (void)argv;
    klog("[%s] plugin_load called\n", g_pluginName);
    return 0;
}

attr_public int32_t plugin_unload(int32_t argc, const char* argv[]) {
    (void)argc;
    (void)argv;
    klog("[%s] plugin_unload called\n", g_pluginName);
    return 0;
}

int module_start(size_t argc, const void* argp) {
    (void)argc;
    (void)argp;

    bool got_base = rage::resolve_eboot_base();
    klog("[%s] module_start | eboot_base_ok=%d | base=0x%llX\n",
         g_pluginName,
         got_base ? 1 : 0,
         (unsigned long long)rage::g_eboot_base);
    return 0;
}

int module_stop(size_t argc, const void* argp) {
    (void)argc;
    (void)argp;
    klog("[%s] module_stop called\n", g_pluginName);
    return 0;
}

} // extern "C"
