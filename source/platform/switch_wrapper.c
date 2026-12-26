// Starts and stops the services the app needs. Based on Borealis's switch_wrapper.c.

#include <stdio.h>
#include <stdarg.h>
#include <netinet/in.h>
#include <switch.h>
#if defined(TOTK_NXLINK_DEBUG)
#include <switch/runtime/nxlink.h>
#include <unistd.h>
#endif

#include "platform/update_install.h"
#include "util/totk_log_c.h"

// libnx reads the app's own data from argv[0], or from __romfs_path without one.
extern int __system_argc;
extern char** __system_argv;
extern const char* __romfs_path;

#if defined(TOTK_NXLINK_DEBUG)
extern struct in_addr __nxlink_host;
static int nxlink_sock = -1;
#endif

#ifndef TOTK_BUILD_ID
#define TOTK_BUILD_ID __DATE__ " " __TIME__
#endif

void userAppInit() {
    totk_logf("userAppInit build=%s", TOTK_BUILD_ID);
    appletLockExit();

    SocketInitConfig cfg = *(socketGetDefaultInitConfig());
    AppletType at = appletGetAppletType();
    if (at == AppletType_Application || at == AppletType_SystemApplication) {
        cfg.num_bsd_sessions = 12;
        cfg.sb_efficiency = 8;
        socketInitialize(&cfg);
    } else {
        cfg.num_bsd_sessions = 2;
        cfg.sb_efficiency = 1;
        socketInitialize(&cfg);
    }

#if defined(TOTK_NXLINK_DEBUG)
    if (__nxlink_host.s_addr) {
        nxlink_sock = nxlinkStdio();
        if (nxlink_sock >= 0) {
            totk_logf("nxlink connected");
        } else {
            totk_logf("nxlinkStdio failed");
        }
    } else {
        totk_logf("nxlink skipped (not launched via NetLoader)");
    }
#endif

    fsdevMountSdmc();
    totk_log_session_start();
    const char* ownPath = totk_update_startup(__system_argc > 0 ? __system_argv[0] : NULL);
    if (__system_argc > 0)
        __system_argv[0] = (char*)ownPath;
    else
        __romfs_path = ownPath;
    Result romfsResult = romfsInit();
    if (R_FAILED(romfsResult)) totk_logf("romfsInit failed rc=0x%x path=%s", romfsResult, ownPath);
    plInitialize(PlServiceType_User);
    setsysInitialize();
    setInitialize();
    psmInitialize();
    nifmInitialize(NifmServiceType_User);
    lblInitialize();
}

void userAppExit() {
    totk_logf("userAppExit build=%s", TOTK_BUILD_ID);

    lblExit();
    nifmExit();
    psmExit();
    setExit();
    setsysExit();
    plExit();
    romfsExit();

    // Only now is this app's own file closed, so an update can replace it.
    const char* nextApp = totk_update_finish();
    if (nextApp && envHasNextLoad()) {
        char arguments[512];
        snprintf(arguments, sizeof(arguments), "\"%s\"", nextApp);
        envSetNextLoad(nextApp, arguments);
    }

#if defined(TOTK_NXLINK_DEBUG)
    if (nxlink_sock >= 0) close(nxlink_sock);
#endif

    socketExit();
    appletUnlockExit();
}
