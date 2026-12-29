/ Hello plugin for GoldHEN: shows an on-screen notification when it loads.
#include <string.h>
#include "plugin_common.h"
#include "Common.h"

attr_public const char *g_pluginName = "hello_plugin";
attr_public const char *g_pluginDesc = "Shows a notification when loaded";
attr_public const char *g_pluginAuth = "me";
attr_public u32 g_pluginVersion = 0x00000100; // 1.00

typedef struct {
    char unused[45];
    char message[3075];
} notify_request_t;

extern int sceKernelSendNotificationRequest(int device, notify_request_t *req, size_t size, int blocking);

static void show_notification(const char *text)
{
    notify_request_t req;
    memset(&req, 0, sizeof(req));
    strncpy(req.message, text, sizeof(req.message) - 1);
    sceKernelSendNotificationRequest(0, &req, sizeof(req), 0);
}

s32 attr_public plugin_load(s32 argc, const char *argv[])
{
    final_printf("[GoldHEN] <%s\\Ver.0x%08x> %s\n", g_pluginName, g_pluginVersion, __func__);
    boot_ver();
    show_notification("Hello from my GoldHEN plugin!");
    return 0;
}

s32 attr_public plugin_unload(s32 argc, const char *argv[])
{
    final_printf("[GoldHEN] <%s\\Ver.0x%08x> %s\n", g_pluginName, g_pluginVersion, __func__);
    return 0;
}

s32 attr_module_hidden module_start(s64 argc, const void *args)
{
    return 0;
}

s32 attr_module_hidden module_stop(s64 argc, const void *args)
{
    return 0;
}
