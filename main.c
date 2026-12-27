#include <switch.h>
#include <stdio.h>
#include <string.h>
#include <dirent.h>
#include <unistd.h>

#define MAX 256
#define ROWS 30
static PadState pad;
static char names[MAX][256];
static u64 ids[MAX];
static char status[128] = "";

static u64 keys(void) { padUpdate(&pad); return padGetButtonsDown(&pad); }
static void report(const char *what, Result rc) {
    if (R_SUCCEEDED(rc)) snprintf(status, sizeof(status), "%s: OK", what);
    else snprintf(status, sizeof(status), "%s: error 0x%X", what, rc);
}

/* Returns index or -1 (B). *btn receives A or X. */
static int menu(const char *title, int n, int *cur, u64 *btn) {
    while (appletMainLoop()) {
        u64 k = keys();
        if (k & HidNpadButton_B) return -1;
        if (k & HidNpadButton_AnyDown) *cur = n ? (*cur + 1) % n : 0;
        if (k & HidNpadButton_AnyUp) *cur = n ? (*cur + n - 1) % n : 0;
        if (n && (k & (HidNpadButton_A | HidNpadButton_X))) { if (btn) *btn = k; return *cur; }
        consoleClear();
        printf("== %s ==\n\n", title);
        int top = *cur / ROWS * ROWS;
        for (int i = top; i < n && i < top + ROWS; i++)
            printf("%c %.70s\n", i == *cur ? '>' : ' ', names[i]);
        printf("\nA: select  X: delete (lists)  B: back\n%s\n", status);
        consoleUpdate(NULL);
    }
    return -1;
}

/* Destructive actions need ZL+ZR held together with A */
static bool confirm(const char *what) {
    consoleClear();
    printf("DELETE %s ?\n\nHold ZL+ZR and press A. B: cancel\n", what);
    consoleUpdate(NULL);
    while (appletMainLoop()) {
        u64 k = keys(), h = padGetButtons(&pad);
        if (k & HidNpadButton_B) break;
        if ((k & HidNpadButton_A) && (h & HidNpadButton_ZL) && (h & HidNpadButton_ZR)) return true;
    }
    return false;
}

static int load_games(void) {
    static NsApplicationRecord rec[MAX];
    static NsApplicationControlData data;
    s32 n = 0;
    Result rc = nsListApplicationRecord(rec, MAX, 0, &n);
    if (R_FAILED(rc)) { report("Game list", rc); return 0; }
    for (int i = 0; i < n; i++) {
        u64 size = 0; NacpLanguageEntry *e = NULL;
        ids[i] = rec[i].application_id;
        snprintf(names[i], 256, "%016lX", ids[i]);
        if (R_SUCCEEDED(nsGetApplicationControlData(NsApplicationControlSource_Storage, ids[i], &data, sizeof(data), &size))
            && R_SUCCEEDED(nacpGetLanguageEntry(&data.nacp, &e)) && e)
            snprintf(names[i], 256, "%s", e->name);
    }
    return n;
}

static void games(void) {
    int cur = 0, i; u64 b;
    int n = load_games();
    while ((i = menu("Games (A: launch)", n, &cur, &b)) >= 0) {
        if (b & HidNpadButton_X) {
            if (confirm(names[i])) {
                report("Delete (saves are kept)", nsDeleteApplicationEntity(ids[i]));
                n = load_games(); cur = 0;
            }
        } else {
            appletRequestLaunchApplication(ids[i], NULL);
            snprintf(status, sizeof(status), "Launch requested");
        }
    }
}

static int load_nro(const char *dir, int n, int depth) {
    DIR *d = opendir(dir);
    if (!d) return n;
    struct dirent *e;
    while (n < MAX && (e = readdir(d))) {
        char p[256];
        if (e->d_name[0] == '.') continue;
        if (snprintf(p, sizeof(p), "%s/%s", dir, e->d_name) >= (int)sizeof(p)) continue;
        size_t len = strlen(p);
        if (e->d_type == DT_DIR) { if (depth) n = load_nro(p, n, depth - 1); }
        else if (len > 4 && !strcasecmp(p + len - 4, ".nro")) strcpy(names[n++], p);
    }
    closedir(d);
    return n;
}

/* true = exit and start the chosen app */
static bool homebrew(void) {
    int cur = 0, i; u64 b;
    int n = load_nro("sdmc:/switch", 0, 2);
    while ((i = menu("Homebrew (A: launch)", n, &cur, &b)) >= 0) {
        if (b & HidNpadButton_X) {
            if (confirm(names[i])) {
                snprintf(status, sizeof(status), remove(names[i]) ? "Delete failed" : "Deleted");
                n = load_nro("sdmc:/switch", 0, 2); cur = 0;
            }
        } else if (envHasNextLoad()) {
            char argv[300];
            snprintf(argv, sizeof(argv), "\"%s\"", names[i]);
            envSetNextLoad(names[i], argv);
            return true;
        }
    }
    return false;
}

static void web(void) {
    SwkbdConfig kb; char url[256] = "";
    if (R_FAILED(swkbdCreate(&kb, 0))) return;
    swkbdConfigMakePresetDefault(&kb);
    swkbdConfigSetInitialText(&kb, "https://");
    Result rc = swkbdShow(&kb, url, sizeof(url));
    swkbdClose(&kb);
    if (R_FAILED(rc)) return;
    WebCommonConfig c; WebCommonReply r;
    rc = webPageCreate(&c, url);
    if (R_SUCCEEDED(rc)) { webConfigSetWhitelist(&c, "^http*"); rc = webConfigShow(&c, &r); }
    report("Web (needs title mode)", rc);
}

static void info(void) {
    SetSysFirmwareVersion fw = {0};
    u32 bat = 0, ip = 0; s64 sdf = 0, sdt = 0, nf = 0, nt = 0;
    setsysGetFirmwareVersion(&fw);
    psmGetBatteryChargePercentage(&bat);
    nifmGetCurrentIpAddress(&ip);
    nsGetFreeSpaceSize(NcmStorageId_SdCard, &sdf);
    nsGetTotalSpaceSize(NcmStorageId_SdCard, &sdt);
    nsGetFreeSpaceSize(NcmStorageId_BuiltInUser, &nf);
    nsGetTotalSpaceSize(NcmStorageId_BuiltInUser, &nt);
    snprintf(status, sizeof(status), "FW %s | Battery %u%% | IP %u.%u.%u.%u", fw.display_version, bat,
             ip & 255, (ip >> 8) & 255, (ip >> 16) & 255, ip >> 24);
    consoleClear();
    printf("%s\n\nSD:   %ld / %ld MB free\nNAND: %ld / %ld MB free\n\nB: back\n",
           status, sdf >> 20, sdt >> 20, nf >> 20, nt >> 20);
    consoleUpdate(NULL);
    while (appletMainLoop() && !(keys() & HidNpadButton_B));
}

static void brightness(void) {
    float v = 0.5f;
    lblGetCurrentBrightnessSetting(&v);
    while (appletMainLoop()) {
        u64 k = keys();
        if (k & HidNpadButton_B) break;
        if (k & HidNpadButton_AnyRight) v += 0.1f;
        if (k & HidNpadButton_AnyLeft) v -= 0.1f;
        v = v > 1 ? 1 : v < 0.1f ? 0.1f : v;
        lblSetCurrentBrightnessSetting(v);
        consoleClear();
        printf("Brightness: %d%%\n\nLeft/Right: change  B: back\n", (int)(v * 100 + 0.5f));
        consoleUpdate(NULL);
    }
}

int main(void) {
    consoleInit(NULL);
    padConfigureInput(1, HidNpadStyleSet_NpadStandard);
    padInitializeDefault(&pad);
    setInitialize(); setsysInitialize(); nsInitialize(); lblInitialize(); psmInitialize(); spsmInitialize();
    nifmInitialize(NifmServiceType_System);

    static const char *items[] = { "Games", "Homebrew", "System info / storage", "Brightness",
        "Toggle Wi-Fi", "Toggle Bluetooth", "Album", "Mii editor", "Web browser", "Controllers",
        "Reboot", "Power off", "Exit" };
    int cur = 0;
    while (appletMainLoop()) {
        for (int i = 0; i < 13; i++) strcpy(names[i], items[i]);
        int c = menu("MultiTool", 13, &cur, NULL);
        status[0] = 0;
        bool on = false;
        if (c < 0 || c == 12) break;
        if (c == 0) games();
        if (c == 1 && homebrew()) break;
        if (c == 2) info();
        if (c == 3) brightness();
        if (c == 4) {
            Result rc = nifmIsWirelessCommunicationEnabled(&on);
            if (R_SUCCEEDED(rc)) rc = nifmSetWirelessCommunicationEnabled(!on);
            report(on ? "Wi-Fi off" : "Wi-Fi on", rc);
        }
        if (c == 5) {
            Result rc = setsysGetBluetoothEnableFlag(&on);
            if (R_SUCCEEDED(rc)) rc = setsysSetBluetoothEnableFlag(!on);
            report(on ? "Bluetooth off" : "Bluetooth on", rc);
        }
        if (c == 6) report("Album", albumLaShowAllAlbumFiles());
        if (c == 7) report("Mii", miiLaShowMiiEdit(MiiSpecialKeyCode_Normal));
        if (c == 8) web();
        if (c == 9) {
            HidLaControllerSupportArg a;
            hidLaCreateControllerSupportArg(&a);
            report("Controllers", hidLaShowControllerSupport(NULL, &a));
        }
        if (c == 10) report("Reboot", spsmShutdown(true));
        if (c == 11) report("Power off", spsmShutdown(false));
    }

    nifmExit(); spsmExit(); psmExit(); lblExit(); nsExit(); setsysExit(); setExit();
    consoleExit(NULL);
    return 0;
}
