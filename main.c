#include <switch.h>
#include <stdio.h>
#include <string.h>
#include <dirent.h>
#include <unistd.h>
#include <time.h>
#include <errno.h>
#include <poll.h>
#include <sys/stat.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <sys/time.h>
#include <strings.h>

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

/* background, text: light backgrounds get black text, dark ones white */
static const struct { const char *name; int bg, fg; } themes[] = {
    {"Black",40,37}, {"Blue",44,37}, {"Red",41,37}, {"Magenta",45,37},
    {"White",47,30}, {"Yellow",43,30}, {"Cyan",46,30}, {"Green",42,30} };
static int theme = 0;
#define CFG "sdmc:/switch/multitool.cfg"

static void colors(void) { printf("\x1b[0m\x1b[%d;%dm", themes[theme].bg, themes[theme].fg); }
static void clear(void) { colors(); printf("\x1b[2J\x1b[1;1H"); }

static int temperature(void) {
    float t = -1;
    if (hosversionBefore(17, 0, 0)) {
        s32 v = -1;
        if (R_SUCCEEDED(tsGetTemperature(TsLocation_Internal, &v))) t = v;
    } else {
        TsSession ts;
        if (R_SUCCEEDED(tsOpenSession(&ts, TsDeviceCode_LocationInternal))) {
            tsSessionGetTemperature(&ts, &t);
            tsSessionClose(&ts);
        }
    }
    return (int)t;
}

static void header(void) {
    static time_t last = 0;
    static SetSysFirmwareVersion fw;
    static u64 lang;
    static u32 bat;
    static s64 nand, sd;
    static int temp;
    time_t now = time(NULL);
    if (now != last) {
        last = now;
        setsysGetFirmwareVersion(&fw);
        setGetSystemLanguage(&lang);
        psmGetBatteryChargePercentage(&bat);
        nsGetFreeSpaceSize(NcmStorageId_BuiltInUser, &nand);
        nsGetFreeSpaceSize(NcmStorageId_SdCard, &sd);
        temp = temperature();
    }
    char clock[9] = "--:--", n[16], c[16], b[8], t[8];
    struct tm *tm = localtime(&now);
    if (tm) strftime(clock, sizeof(clock), "%H:%M", tm);
    snprintf(n, sizeof(n), "%.1f GB", nand / 1073741824.0);
    snprintf(c, sizeof(c), "%.1f GB", sd / 1073741824.0);
    snprintf(b, sizeof(b), "%u%%", bat);
    snprintf(t, sizeof(t), "%d C", temp);
    printf("\x1b[1;1H%-10s|%-6s|%-13s|%-13s|%-8s|%-6s|%s", "Firmware", "Lang", "NAND free", "SD free", "Time", "Batt", "Temp");
    printf("\x1b[2;1H%-10s|%-6.6s|%-13s|%-13s|%-8s|%-6s|%s", fw.display_version, (char *)&lang, n, c, clock, b, t);
    printf("\x1b[3;1H-------------------------------------------------------------------------------");
    for (int y = 4; y <= 40; y++) printf("\x1b[%d;5H|", y);
    AppletType type = appletGetAppletType();
    if (type != AppletType_Application && type != AppletType_SystemApplication) {
        printf("\x1b[5;68H\x1b[47;31m APPLET ");
        colors();
    }
    printf("\x1b[44;48HMade by pineapplezz_ and Claude");
}

/* Returns index or -1 (B). *btn receives A or X. */
static int menu(const char *title, int n, int *cur, u64 *btn) {
    while (appletMainLoop()) {
        u64 k = keys();
        if (k & HidNpadButton_B) return -1;
        if (k & HidNpadButton_AnyDown) *cur = n ? (*cur + 1) % n : 0;
        if (k & HidNpadButton_AnyUp) *cur = n ? (*cur + n - 1) % n : 0;
        if (n && (k & (HidNpadButton_A | HidNpadButton_X))) { if (btn) *btn = k; return *cur; }
        clear();
        header();
        printf("\x1b[5;8H%s", title);
        int top = *cur / ROWS * ROWS;
        for (int i = top; i < n && i < top + ROWS; i++)
            printf("\x1b[%d;1H%3d\x1b[%d;7H%c %.55s", 7 + i - top, i + 1, 7 + i - top, i == *cur ? '>' : ' ', names[i]);
        printf("\x1b[39;8HA: select  X: delete (lists)  B: back\x1b[40;8H%.70s", status);
        consoleUpdate(NULL);
    }
    return -1;
}

/* Destructive actions need ZL+ZR held together with A */
static bool confirm(const char *what) {
    clear();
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

static void background(void) {
    int cur = theme;
    for (int i = 0; i < 8; i++) strcpy(names[i], themes[i].name);
    int i = menu("Background", 8, &cur, NULL);
    if (i < 0) return;
    theme = i;
    FILE *f = fopen(CFG, "w");
    if (f) { fprintf(f, "%d", theme); fclose(f); }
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
    clear();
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
        clear();
        printf("Brightness: %d%%\n\nLeft/Right: change  B: back\n", (int)(v * 100 + 0.5f));
        consoleUpdate(NULL);
    }
}

/* ---------- controller test ---------- */
static void padtest(void) {
    while (appletMainLoop()) {
        padUpdate(&pad);
        u64 h = padGetButtons(&pad);
        if ((h & HidNpadButton_Plus) && (h & HidNpadButton_Minus)) break;
        HidAnalogStickState l = padGetStickPos(&pad, 0), r = padGetStickPos(&pad, 1);
        static const char *bn[] = {"A","B","X","Y","LStick","RStick","L","R","ZL","ZR","+","-","Left","Up","Right","Down"};
        clear();
        printf("Controller test (hold + and - to exit)\n\nLeft stick:  %6d %6d\nRight stick: %6d %6d\n\nPressed: ", l.x, l.y, r.x, r.y);
        for (int i = 0; i < 16; i++) if (h & (1ULL << i)) printf("%s ", bn[i]);
                if (h & HidNpadButton_AnySL) printf("SL ");
        if (h & HidNpadButton_AnySR) printf("SR ");
        consoleUpdate(NULL);
    }
}

/* ---------- save backup (copy only, saves are never written) ---------- */
static bool copy_tree(const char *src, const char *dst) {
    DIR *d = opendir(src);
    if (!d) return false;
    mkdir(dst, 0777);
    bool ok = true;
    struct dirent *e;
    while ((e = readdir(d))) {
        char a[768], b[768];
        snprintf(a, sizeof(a), "%s/%s", src, e->d_name);
        snprintf(b, sizeof(b), "%s/%s", dst, e->d_name);
        if (e->d_type == DT_DIR) { ok &= copy_tree(a, b); continue; }
        FILE *in = fopen(a, "rb"), *out = fopen(b, "wb");
        static char buf[0x10000];
        size_t got;
        if (in && out) {
            while ((got = fread(buf, 1, sizeof(buf), in))) ok &= fwrite(buf, 1, got, out) == got;
            ok &= !ferror(in);
        } else ok = false;
        if (in) fclose(in);
        if (out && fclose(out)) ok = false;
    }
    closedir(d);
    return ok;
}

static void backup(void) {
    int cur = 0, i;
    int n = load_games();
    while ((i = menu("Backup saves: choose game", n, &cur, NULL)) >= 0) {
        u64 game = ids[i];
        AccountUid users[ACC_USER_LIST_SIZE];
        s32 count = 0; int u = 0;
        accountListAllUsers(users, ACC_USER_LIST_SIZE, &count);
        for (int k = 0; k < count; k++) {
            AccountProfile p; AccountProfileBase base = {0};
            if (R_SUCCEEDED(accountGetProfile(&p, users[k]))) {
                accountProfileGet(&p, NULL, &base);
                accountProfileClose(&p);
            }
            snprintf(names[k], 256, "%s (user %d)", base.nickname, k + 1);
        }
        int k = menu("Choose user", count, &u, NULL);
        if (k >= 0) {
            Result rc = fsdevMountSaveData("save", game, users[k]);
            if (R_SUCCEEDED(rc)) {
                char dst[256];
                mkdir("sdmc:/backup", 0777);
                mkdir("sdmc:/backup/saves", 0777);
                snprintf(dst, sizeof(dst), "sdmc:/backup/saves/%016lX", game);
                mkdir(dst, 0777);
                snprintf(dst, sizeof(dst), "sdmc:/backup/saves/%016lX/%ld_u%d", game, (long)time(NULL), k + 1);
                bool ok = copy_tree("save:/", dst);
                fsdevUnmountDevice("save");
                snprintf(status, sizeof(status), ok ? "Backup saved to /backup/saves" : "Backup FAILED or incomplete");
            } else report("Open save (close the game first)", rc);
        }
        n = load_games();
    }
}

/* ---------- file manager ---------- */
static void files(void) {
    char dir[512] = "sdmc:/";
    int cur = 0; u64 b;
    while (appletMainLoop()) {
        int n = 0;
        DIR *d = opendir(dir);
        struct dirent *e;
        while (d && n < MAX && (e = readdir(d)))
            snprintf(names[n++], 256, "%.250s%s", e->d_name, e->d_type == DT_DIR ? "/" : "");
        if (d) closedir(d);
        if (cur >= n) cur = 0;
        int i = menu(dir, n, &cur, &b);
        if (i < 0) {
            if (!strcmp(dir, "sdmc:/")) return;
            dir[strlen(dir) - 1] = 0;
            strrchr(dir, '/')[1] = 0;
            cur = 0;
            continue;
        }
        char p[800];
        snprintf(p, sizeof(p), "%s%s", dir, names[i]);
        if (b & HidNpadButton_X) {
            if (confirm(p)) snprintf(status, sizeof(status), remove(p) ? "Delete failed (folder not empty?)" : "Deleted");
        } else if (p[strlen(p) - 1] == '/' && strlen(p) < sizeof(dir)) { strcpy(dir, p); cur = 0; }
    }
}

/* ---------- FTP server: passive mode, local network only ---------- */
static void say(int fd, const char *t) { send(fd, t, strlen(t), 0); }

static int listener(int port) {
    int fd = socket(AF_INET, SOCK_STREAM, 0), yes = 1;
    struct sockaddr_in a = {0};
    a.sin_family = AF_INET;
    a.sin_port = htons(port);
    setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes));
    if (fd < 0 || bind(fd, (struct sockaddr *)&a, sizeof(a)) || listen(fd, 1)) { if (fd >= 0) close(fd); return -1; }
    return fd;
}

static int wait_accept(int fd, int ms) {
    struct pollfd p = { fd, POLLIN, 0 };
    if (poll(&p, 1, ms) <= 0) return -1;
    int c = accept(fd, NULL, NULL);
    struct timeval tv = { 10, 0 };
    if (c >= 0) setsockopt(c, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
    return c;
}

static void command(int c, int *pasv, char *cwd, char *line, u32 ip) {
    static char buf[0x8000];
    char *arg = strchr(line, ' ');
    if (arg) *arg++ = 0; else arg = "";
    char v[600], p[640];
    if (arg[0] == '/') snprintf(v, sizeof(v), "%s", arg);
    else snprintf(v, sizeof(v), "%s%s%s", cwd, cwd[1] ? "/" : "", arg);
    if (strstr(v, "..")) { say(c, "550 No\r\n"); return; }
    snprintf(p, sizeof(p), "sdmc:%s", v);
    if (!strcasecmp(line, "USER") || !strcasecmp(line, "PASS")) say(c, "230 OK\r\n");
    else if (!strcasecmp(line, "SYST")) say(c, "215 UNIX Type: L8\r\n");
    else if (!strcasecmp(line, "TYPE")) say(c, "200 OK\r\n");
    else if (!strcasecmp(line, "PWD")) { snprintf(buf, 700, "257 \"%s\"\r\n", cwd); say(c, buf); }
    else if (!strcasecmp(line, "CWD") || !strcasecmp(line, "CDUP")) {
        if (!strcasecmp(line, "CDUP")) { char *q = strrchr(cwd, '/'); q[q == cwd] = 0; say(c, "250 OK\r\n"); return; }
        DIR *d = opendir(p);
        if (d && strlen(v) < 256) { strcpy(cwd, v); say(c, "250 OK\r\n"); } else say(c, "550 No folder\r\n");
        if (d) closedir(d);
    } else if (!strcasecmp(line, "PASV")) {
        if (*pasv < 0) *pasv = listener(5001);
        snprintf(buf, 100, "227 Passive (%u,%u,%u,%u,19,137)\r\n", ip & 255, (ip >> 8) & 255, (ip >> 16) & 255, ip >> 24);
        say(c, *pasv < 0 ? "425 No port\r\n" : buf);
    } else if (!strcasecmp(line, "LIST") || !strcasecmp(line, "RETR") || !strcasecmp(line, "STOR")) {
        bool list = !strcasecmp(line, "LIST"), store = !strcasecmp(line, "STOR");
        DIR *d = NULL; FILE *f = NULL;
        if (list) { snprintf(p, sizeof(p), "sdmc:%s", cwd); d = opendir(p); }
        else if (store && !access(p, F_OK)) { say(c, "550 File exists, not overwritten\r\n"); return; }
        else f = fopen(p, store ? "wb" : "rb");
        if (!d && !f) { say(c, "550 Failed\r\n"); return; }
        say(c, "150 Opening\r\n");
        int dc = *pasv >= 0 ? wait_accept(*pasv, 10000) : -1;
        bool ok = dc >= 0;
        if (ok && list) {
            struct dirent *e;
            while ((e = readdir(d))) {
                char full[900]; struct stat st = {0};
                snprintf(full, sizeof(full), "%s/%s", p, e->d_name);
                stat(full, &st);
                snprintf(buf, 700, "%crw-rw-rw- 1 nx nx %ld Jan 1 2026 %s\r\n", e->d_type == DT_DIR ? 'd' : '-', (long)st.st_size, e->d_name);
                say(dc, buf);
            }
        } else if (ok && store) {
            int got;
            while ((got = recv(dc, buf, sizeof(buf), 0)) > 0) ok &= fwrite(buf, 1, got, f) == (size_t)got;
            ok &= got == 0;
        } else if (ok) {
            size_t got;
            while (ok && (got = fread(buf, 1, sizeof(buf), f))) ok = send(dc, buf, got, 0) == (ssize_t)got;
        }
        if (d) closedir(d);
        if (f && fclose(f)) ok = false;
        if (dc >= 0) close(dc);
        say(c, ok ? "226 Done\r\n" : "426 Failed\r\n");
    } else if (!strcasecmp(line, "QUIT")) say(c, "221 Bye\r\n");
    else say(c, "502 Not supported\r\n");
}

static void ftp(void) {
    u32 ip = 0;
    nifmGetCurrentIpAddress(&ip);
    if (!ip || R_FAILED(socketInitializeDefault())) { snprintf(status, sizeof(status), "No network"); return; }
    int srv = listener(5000), c = -1, pasv = -1;
    char cwd[256] = "/";
    while (srv >= 0 && appletMainLoop() && !(keys() & HidNpadButton_B)) {
        clear();
        printf("FTP server: ftp://%u.%u.%u.%u:5000\nAnyone on this Wi-Fi can connect. Use at home only.\n%s\n\nB: stop", ip & 255, (ip >> 8) & 255, (ip >> 16) & 255, ip >> 24, c < 0 ? "Waiting..." : "Connected");
        consoleUpdate(NULL);
        if (c < 0) {
            c = wait_accept(srv, 0);
            if (c >= 0) { strcpy(cwd, "/"); say(c, "220 MultiTool-NX\r\n"); }
            continue;
        }
        struct pollfd pf = { c, POLLIN, 0 };
        if (poll(&pf, 1, 0) <= 0) continue;
        char line[512];
        int got = recv(c, line, sizeof(line) - 1, 0);
        if (got <= 0) { close(c); c = -1; continue; }
        line[got] = 0;
        line[strcspn(line, "\r\n")] = 0;
        command(c, &pasv, cwd, line, ip);
    }
    if (c >= 0) close(c);
    if (pasv >= 0) close(pasv);
    if (srv >= 0) close(srv); else snprintf(status, sizeof(status), "FTP: cannot open port");
    socketExit();
}

int main(void) {
    consoleInit(NULL);
    padConfigureInput(1, HidNpadStyleSet_NpadStandard);
    padInitializeDefault(&pad);
    setInitialize(); setsysInitialize(); nsInitialize(); lblInitialize(); psmInitialize(); spsmInitialize();
    nifmInitialize(NifmServiceType_System);
    tsInitialize(); timeInitialize();
    accountInitialize(AccountServiceType_System);
    FILE *f = fopen(CFG, "r");
    if (f) { if (fscanf(f, "%d", &theme) != 1 || theme < 0 || theme > 7) theme = 0; fclose(f); }

    static const char *items[] = { "Games", "Homebrew", "System info / storage", "Brightness",
        "Toggle Wi-Fi", "Toggle Bluetooth", "Album", "Mii editor", "Web browser", "Controllers",
        "Reboot", "Power off", "Background", "Backup saves", "File manager", "FTP server", "Controller test", "Exit" };
    int cur = 0;
    while (appletMainLoop()) {
        for (int i = 0; i < 18; i++) strcpy(names[i], items[i]);
        int c = menu("MultiTool", 18, &cur, NULL);
        status[0] = 0;
        bool on = false;
        if (c < 0 || c == 17) break;
        if (c == 13) backup();
        if (c == 14) files();
        if (c == 15) ftp();
        if (c == 16) padtest();
        if (c == 12) background();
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

    accountExit(); tsExit(); nifmExit(); spsmExit(); psmExit(); lblExit(); nsExit(); setsysExit(); setExit();
    consoleExit(NULL);
    return 0;
}
