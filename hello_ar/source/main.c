// hello_ar - Educational GoldHEN plugin (PRX)
// Shows a notification and logs process info to klog when loaded.
#include <stdio.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "plugin_common.h"

attr_public const char *g_pluginName = "hello_ar";
attr_public const char *g_pluginDesc = "Hello plugin (Arabic tutorial)";
attr_public const char *g_pluginAuth = "Tutorial";
attr_public uint32_t g_pluginVersion = 0x00000100; // 1.00

static struct proc_info procInfo;

int32_t attr_public plugin_load(int32_t argc, const char *argv[]) {
    final_printf("[%s] plugin_load\n", g_pluginName);

    // current process (game) information
    sys_sdk_proc_info(&procInfo);
    print_proc_info();

    // on-screen notification
    Notify(TEX_ICON_SYSTEM, "hello_ar loaded\nTitle: %s  v%s",
           procInfo.titleid, procInfo.version);
    return 0;
}

int32_t attr_public plugin_unload(int32_t argc, const char *argv[]) {
    final_printf("[%s] plugin_unload\n", g_pluginName);
    return 0;
}

s32 attr_module_hidden module_start(s64 argc, const void *args) {
    return 0;
}

s32 attr_module_hidden module_stop(s64 argc, const void *args) {
    return 0;
}
