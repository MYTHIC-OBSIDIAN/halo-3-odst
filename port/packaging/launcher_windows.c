// Halo 3: ODST - Windows GUI Launcher & First-Run Setup (Halo3ODST.exe)
//
// Zero-dependency Win32 GUI (/subsystem:windows, x86_64):
//   - Zero black console window when double-clicked or launched from Start Menu / Desktop
//   - Dark Halo 3: ODST setup window with drag-and-drop, native ISO/folder pickers,
//     and live progress bar reading `PROGRESS <pct> <msg>` from xiso.exe and shaderpack.exe
//   - Stores all user game data, profiles and config (halo3_odst.ini) in a "data" folder beside Halo3ODST.exe
//     (ODST_DATA, ODST_PROFILES and ODST_CONFIG for the game)
//   - Hold Shift while launching (or pass --setup) to open Setup / Maintenance anytime
//   - Profile select (gamertag dropdown), Play Halo 3: ODST once set up; System Link and splitscreen only
//   - Full CLI compatibility (--iso, --disc, --res, --scale, --fps, --raw-mouse, --lan, etc.)

#define UNICODE
#define _UNICODE
#define WIN32_LEAN_AND_MEAN
#define COBJMACROS

#include <windows.h>
#include <commdlg.h>
#include <shellapi.h>
#include <shlobj.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include <math.h>
#include <mfplay.h>

#include "../sdk/kernel/storage.h"
#include "../probe/extra/controller_glyph_icons.h" // HD Text's Xbox 360 button icons

#define IDI_ODST 101

__declspec(dllexport) DWORD NvOptimusEnablement = 0x00000001u;
__declspec(dllexport) int AmdPowerXpressRequestHighPerformance = 1;

#define IDC_BTN_ISO     1001
#define IDC_BTN_FOLDER  1002
#define IDC_BTN_PLAY    1003
#define IDC_BTN_REBUILD 1004
#define IDC_BTN_DATA      1005
#define IDC_BTN_CANCEL    1006
#define IDC_EDIT_PROFILE  1008
#define IDC_BTN_PROF_MENU 1009
#define IDC_BTN_IMPORT    1013
#define IDC_BTN_IMPORT_MAPS 1020 // Import 360 Content
#define IDM_PROF_BASE     2000

#define WM_APP_PROGRESS (WM_APP + 1)
#define WM_APP_DONE     (WM_APP + 2)

#include "../shaders/shader_pack.h"
#include "../shaders/xenos_spirv_abi.h"

#define PATH_CAP 2048
#define CMD_CAP 12288
#define GAMERTAG_MAX 15
#define PROFILE_LIST_MAX 32

// The launcher's dark color palette
#define COL_BG          RGB(13, 21, 32)
#define COL_CARD        RGB(20, 33, 48)
#define COL_CARD_BORDER RGB(38, 61, 87)
#define COL_ACCENT      RGB(56, 152, 216)
#define COL_ACCENT_HI   RGB(82, 174, 236)
#define COL_ACCENT_DN   RGB(36, 118, 176)
#define COL_BTN         RGB(28, 45, 66)
#define COL_BTN_HI      RGB(38, 60, 88)
#define COL_BTN_DN      RGB(20, 34, 52)
#define COL_AMBER_BTN   RGB(54, 36, 18)
#define COL_AMBER_HI    RGB(77, 51, 24)
#define COL_AMBER_DN    RGB(38, 25, 12)
#define COL_AMBER_BD    RGB(216, 133, 28)
#define COL_AMBER_BD_HI RGB(255, 174, 61)
#define COL_AMBER_TEXT  RGB(255, 226, 176)
#define COL_BTN_DIS     RGB(22, 31, 43)
#define COL_TEXT        RGB(232, 232, 232)
#define COL_TEXT_DIM    RGB(124, 136, 126)
#define COL_TEXT_DIS    RGB(70, 76, 71)
#define COL_BAR_BG      RGB(5, 7, 6)
#define COL_ERR         RGB(255, 112, 112)
#define COL_OK          RGB(94, 227, 158)

typedef struct {
    wchar_t here_dir[PATH_CAP];
    wchar_t bin_dir[PATH_CAP];
    wchar_t data_dir[PATH_CAP];
    wchar_t profiles_dir[PATH_CAP]; // savegame\profiles (ODST_PROFILES for the game)
    wchar_t save_dir[PATH_CAP];     // savegame, beside data: the save data (ODST_SAVEGAME for the game)
    wchar_t iso_path[PATH_CAP];
    wchar_t disc_path[PATH_CAP];
    wchar_t saved_disc_path[PATH_CAP];
    wchar_t shader_pack[PATH_CAP];
    wchar_t local_version[128];
    wchar_t shader_abi[64];
    char    profile_name[GAMERTAG_MAX + 1];
    char    profiles[PROFILE_LIST_MAX][GAMERTAG_MAX + 1];
    int     profile_count;
    int     profile_from_cli;
    int     skip_launcher;
    int     custom_shader_pack;
    int     portable_mode;
    int     reextract;
    int     rebuild_shaders;
    int     force_setup;
    int     headless;
    int     jobs;
} LauncherConfig;

typedef struct {
    HWND     hwnd;
    HFONT    font_title;
    HFONT    font_sub;
    HFONT    font_body;
    HFONT    font_bold;
    HFONT    font_small;
    HFONT    font_key;   // keycap legends (halo3_body.otf, as the game's keycaps)
    HICON    icon_big;
    HICON    icon_small;
    HBRUSH   brush_input;
    UINT     dpi;

    HWND     btn_iso;
    HWND     btn_folder;
    HWND     btn_play;
    HWND     btn_rebuild;
    HWND     btn_data;
    HWND     btn_cancel;
    HWND     edit_profile;
    HWND     btn_prof_menu;
    int      closing;       // the window going
    HWND     btn_import;
    HWND     btn_import_maps;
    HWND     hover_btn;

    int      busy;
    int      publishing;
    int      ready_to_play;
    int      prewarming;    // Play's shader prewarm running (busy)
    int      launch_after_ui;
    int      has_error;
    int      progress_pct;
    int      chk_hover;
    wchar_t  stage_text[256];
    wchar_t  detail_text[512];
    wchar_t  profile_err[128];

    CRITICAL_SECTION lock;
    HANDLE   worker_thread;
    HANDLE   active_child;
    volatile LONG cancel_requested;
} UiState;

static LauncherConfig g_cfg;
static UiState        g_ui;

// ---- the Guide's look and a controller's navigation (the in-game Guide's, port/probe/extra/guide_ingame_ui.cpp) ----
// The selection is a row of the profile card (the gamertag, Skip account menu) or a button of the bottom row; the
// D-pad, the left stick and the arrow keys move it, A / Enter / Space choose, B / Escape close, left / right step the
// gamertag row's profiles, Start plays. Hovering selects, as the Guide's.
enum { NAV_GAMERTAG, NAV_SKIP, NAV_BUTTONS, NAV_ROWS };
static int   g_nav = NAV_BUTTONS;  // the selected row
static HWND  g_nav_button;         // ... and button, NAV_BUTTONS
static DWORD g_nav_since;          // when it took the selection (the pulse starts at its peak)
static int   g_nav_pad;            // a controller was the last input: its prompts show, else the keys'

static int s_px(int v) {
    return MulDiv(v, (int)(g_ui.dpi ? g_ui.dpi : 96), 96);
}

static void trim_ws(wchar_t *s) {
    size_t n = wcslen(s);
    while (n > 0 && (s[n - 1] == L'\r' || s[n - 1] == L'\n' || s[n - 1] == L' ' || s[n - 1] == L'\t')) {
        s[--n] = 0;
    }
}

static int file_exists(const wchar_t *path) {
    DWORD a = GetFileAttributesW(path);
    return (a != INVALID_FILE_ATTRIBUTES) && !(a & FILE_ATTRIBUTE_DIRECTORY);
}

static int dir_exists(const wchar_t *path) {
    DWORD a = GetFileAttributesW(path);
    return (a != INVALID_FILE_ATTRIBUTES) && (a & FILE_ATTRIBUTE_DIRECTORY);
}

static int join_path(wchar_t *out, size_t cap, const wchar_t *a, const wchar_t *b) {
    size_t la = wcslen(a), lb = wcslen(b);
    size_t sep = la > 0 && a[la - 1] != L'\\' && a[la - 1] != L'/';
    if (la + sep + lb >= cap) {
        out[0] = 0;
        return 0;
    }
    wmemcpy(out, a, la);
    if (sep) out[la++] = L'\\';
    wmemcpy(out + la, b, lb + 1);
    return 1;
}

// Keep the output terminated with CRTs that return -1 on truncation.
static int format_wide(wchar_t *out, size_t cap, const wchar_t *fmt, ...) {
    if (!out || !cap) return 0;
    out[0] = 0;
    va_list ap;
    va_start(ap, fmt);
    int n = _vsnwprintf(out, cap, fmt, ap);
    va_end(ap);
    out[cap - 1] = 0;
    return n >= 0 && (size_t)n < cap;
}

static int absolute_path(wchar_t out[PATH_CAP], const wchar_t *path) {
    wchar_t full[PATH_CAP];
    DWORD n = GetFullPathNameW(path, PATH_CAP, full, NULL);
    if (!n || n >= PATH_CAP) return 0;
    wcscpy(out, full);
    return 1;
}

// The game uses narrow Win32 storage APIs. Check the handoff before staging files.
static int game_path_supported(const wchar_t *path, size_t suffix_length) {
    char narrow[PORT_STORAGE_PATH];
    wchar_t wide[PORT_STORAGE_PATH];
    int n = WideCharToMultiByte(CP_ACP, 0, path, -1, narrow, sizeof(narrow), NULL, NULL);
    return n > 0 && (size_t)n + suffix_length <= sizeof(narrow) &&
           MultiByteToWideChar(CP_ACP, 0, narrow, n, wide, PORT_STORAGE_PATH) &&
           wcscmp(path, wide) == 0;
}

static void ensure_dir_recursive(const wchar_t *path) {
    wchar_t tmp[PATH_CAP];
    wcsncpy(tmp, path, PATH_CAP - 1);
    tmp[PATH_CAP - 1] = 0;
    for (wchar_t *p = tmp; *p; ++p) {
        if (*p == L'/') *p = L'\\';
    }
    size_t len = wcslen(tmp);
    while (len > 3 && tmp[len - 1] == L'\\') tmp[--len] = 0;
    for (wchar_t *p = tmp + 1; *p; ++p) {
        if (*p == L'\\') {
            if (p > tmp && *(p - 1) == L':') continue;
            *p = 0;
            CreateDirectoryW(tmp, NULL);
            *p = L'\\';
        }
    }
    CreateDirectoryW(tmp, NULL);
}

// Save data from before the savegame folder (data\<name>), moved to savegame\<name> once: whole folders, renamed (both
// are beside each other, on one volume). 1 when it is in the savegame folder now or there was none, 0 when it could not
// be moved (it is then used where it is).
static int move_save_folder(const wchar_t *name) {
    wchar_t from[PATH_CAP], to[PATH_CAP];
    if (!join_path(from, PATH_CAP, g_cfg.data_dir, name) || !join_path(to, PATH_CAP, g_cfg.save_dir, name))
        return 0;
    if (!dir_exists(from) || dir_exists(to))
        return 1;
    ensure_dir_recursive(g_cfg.save_dir);
    return MoveFileExW(from, to, 0) ? 1 : 0;
}

static void read_small_text_file(const wchar_t *path, wchar_t *out, size_t cap) {
    out[0] = 0;
    HANDLE h = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) return;
    char buf[256];
    DWORD n = 0;
    if (ReadFile(h, buf, sizeof(buf) - 1, &n, NULL) && n > 0) {
        buf[n] = 0;
        if (n < sizeof(buf) - 1 && MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, buf, -1, out, (int)cap))
            trim_ws(out);
        else
            out[0] = 0;
    }
    CloseHandle(h);
}

static int write_small_text_file(const wchar_t *path, const wchar_t *text) {
    char utf8[256];
    int n = WideCharToMultiByte(CP_UTF8, 0, text, -1, utf8, sizeof(utf8), NULL, NULL);
    if (!n) return 0;
    utf8[n - 1] = '\n';
    FILE *f = _wfopen(path, L"wb");
    if (!f) return 0;
    int ok = fwrite(utf8, 1, (size_t)n, f) == (size_t)n;
    return fclose(f) == 0 && ok;
}

static int is_valid_disc_dir(const wchar_t *dir) {
    if (!dir || !dir[0] || !dir_exists(dir)) return 0;
    wchar_t xex[PATH_CAP], mm[PATH_CAP], h100[PATH_CAP], intro[PATH_CAP], mid[PATH_CAP], arm[PATH_CAP];
    if (!join_path(xex, PATH_CAP, dir, L"default.xex") ||
        !join_path(mm, PATH_CAP, dir, L"maps\\mainmenu.map") ||
        !join_path(h100, PATH_CAP, dir, L"maps\\h100.map") ||
        !join_path(intro, PATH_CAP, dir, L"maps\\005_intro.map") ||
        !join_path(mid, PATH_CAP, dir, L"maps\\midship.map") ||
        !join_path(arm, PATH_CAP, dir, L"maps\\armory.map"))
        return 0;
    return file_exists(xex) && file_exists(mm) && file_exists(h100) &&
           !file_exists(intro) && !file_exists(mid) && !file_exists(arm);
}

static int xdvdfs_find_entry(FILE *fp, uint64_t part_base, uint32_t dir_sector, uint32_t dir_size,
                             const char *target, uint32_t *out_sec, uint32_t *out_sz, uint8_t *out_attr) {
    if (dir_size == 0 || dir_size > (16u << 20)) return 0;
    uint8_t *buf = (uint8_t *)malloc(dir_size);
    if (!buf) return 0;
    if (_fseeki64(fp, (int64_t)(part_base + (uint64_t)dir_sector * 2048ull), SEEK_SET) != 0 ||
        fread(buf, 1, dir_size, fp) != dir_size) {
        free(buf);
        return 0;
    }
    // This is the binary search tree within one directory. The caller only reads the root and maps/.
    uint16_t stack[4097] = {0};
    uint8_t visited[8192] = {0};
    size_t sp = 1;
    int found = 0;
    for (unsigned steps = 0; sp > 0 && steps < 4096; ++steps) {
        uint16_t node = stack[--sp];
        uint32_t off = (uint32_t)node * 4u;
        if (off + 14u > dir_size || (visited[node / 8] & (1u << (node % 8)))) continue;
        visited[node / 8] |= (uint8_t)(1u << (node % 8));
        uint16_t left  = (uint16_t)(buf[off] | ((uint16_t)buf[off + 1] << 8));
        uint16_t right = (uint16_t)(buf[off + 2] | ((uint16_t)buf[off + 3] << 8));
        uint32_t esec  = (uint32_t)buf[off + 4] | ((uint32_t)buf[off + 5] << 8) |
                         ((uint32_t)buf[off + 6] << 16) | ((uint32_t)buf[off + 7] << 24);
        uint32_t esz   = (uint32_t)buf[off + 8] | ((uint32_t)buf[off + 9] << 8) |
                         ((uint32_t)buf[off + 10] << 16) | ((uint32_t)buf[off + 11] << 24);
        uint8_t attr = buf[off + 12];
        uint8_t nlen = buf[off + 13];
        if (off + 14u + nlen > dir_size) continue;
        char ename[256];
        memcpy(ename, buf + off + 14, nlen);
        ename[nlen] = 0;
        if (_stricmp(ename, target) == 0) {
            if (out_sec) *out_sec = esec;
            if (out_sz) *out_sz = esz;
            if (out_attr) *out_attr = attr;
            found = 1;
            break;
        }
        if (left != 0 && left != 0xFFFF) stack[sp++] = left;
        if (right != 0 && right != 0xFFFF) stack[sp++] = right;
    }
    free(buf);
    return found;
}

// Fast (<1ms) check verifying an Xbox 360 XDVDFS ISO is Halo 3: ODST Campaign Disc 1.
static int validate_odst_iso(const wchar_t *iso_path, wchar_t *reason, size_t reason_cap) {
    if (reason && reason_cap) reason[0] = 0;
    if (!iso_path || !iso_path[0] || !file_exists(iso_path)) {
        if (reason && reason_cap) format_wide(reason, reason_cap, L"Choose an ISO file the launcher can read.");
        return 0;
    }
    FILE *fp = _wfopen(iso_path, L"rb");
    if (!fp) {
        if (reason && reason_cap) format_wide(reason, reason_cap, L"Choose an ISO file the launcher can read.");
        return 0;
    }
    static const uint64_t bases[] = { 0x00000000ull, 0x0FD90000ull, 0x02080000ull, 0x18300000ull };
    uint64_t part_base = 0;
    uint32_t root_sec = 0, root_sz = 0;
    int valid_xiso = 0;
    uint8_t hdr[32];
    for (size_t i = 0; i < sizeof(bases) / sizeof(bases[0]); ++i) {
        if (_fseeki64(fp, (int64_t)(bases[i] + 32ull * 2048ull), SEEK_SET) != 0) continue;
        if (fread(hdr, 1, sizeof(hdr), fp) != sizeof(hdr)) continue;
        if (memcmp(hdr, "MICROSOFT*XBOX*MEDIA", 20) == 0) {
            part_base = bases[i];
            root_sec = (uint32_t)hdr[20] | ((uint32_t)hdr[21] << 8) | ((uint32_t)hdr[22] << 16) | ((uint32_t)hdr[23] << 24);
            root_sz  = (uint32_t)hdr[24] | ((uint32_t)hdr[25] << 8) | ((uint32_t)hdr[26] << 16) | ((uint32_t)hdr[27] << 24);
            valid_xiso = 1;
            break;
        }
    }
    if (!valid_xiso) {
        fclose(fp);
        if (reason && reason_cap)
            format_wide(reason, reason_cap, L"Not a valid Xbox 360 XDVDFS disc image. Select Halo 3: ODST Campaign Disc 1.");
        return 0;
    }

    uint32_t maps_sec = 0, maps_sz = 0;
    uint8_t maps_attr = 0, xex_attr = 0;
    int has_xex = xdvdfs_find_entry(fp, part_base, root_sec, root_sz, "default.xex", NULL, NULL, &xex_attr) &&
                  !(xex_attr & 0x10u);
    int has_maps = xdvdfs_find_entry(fp, part_base, root_sec, root_sz, "maps", &maps_sec, &maps_sz, &maps_attr) &&
                   (maps_attr & 0x10u);
    if (!has_maps) {
        fclose(fp);
        if (reason && reason_cap)
            format_wide(reason, reason_cap, L"Not a valid Halo 3: ODST Campaign Disc 1 ISO (missing maps/h100.map).");
        return 0;
    }

    int has_intro    = xdvdfs_find_entry(fp, part_base, maps_sec, maps_sz, "005_intro.map", NULL, NULL, NULL);
    int has_midship  = xdvdfs_find_entry(fp, part_base, maps_sec, maps_sz, "midship.map",   NULL, NULL, NULL);
    int has_armory   = xdvdfs_find_entry(fp, part_base, maps_sec, maps_sz, "armory.map",    NULL, NULL, NULL);
    int has_h100     = xdvdfs_find_entry(fp, part_base, maps_sec, maps_sz, "h100.map",      NULL, NULL, NULL);
    int has_mainmenu = xdvdfs_find_entry(fp, part_base, maps_sec, maps_sz, "mainmenu.map",  NULL, NULL, NULL);
    fclose(fp);

    if (has_intro) {
        if (reason && reason_cap)
            format_wide(reason, reason_cap, L"That disc is Halo 3, not Halo 3: ODST. Select Halo 3: ODST Campaign Disc 1.");
        return 0;
    }
    if (has_midship || has_armory) {
        if (reason && reason_cap)
            format_wide(reason, reason_cap, L"That is ODST Disc 2 (Halo 3 Multiplayer). Select Halo 3: ODST Campaign Disc 1.");
        return 0;
    }
    if (!has_h100) {
        if (reason && reason_cap)
            format_wide(reason, reason_cap, L"Not a valid Halo 3: ODST Campaign Disc 1 ISO (missing maps/h100.map).");
        return 0;
    }
    if (!has_xex || !has_mainmenu) {
        if (reason && reason_cap)
            format_wide(reason, reason_cap, L"Not a valid Halo 3: ODST Campaign Disc 1 ISO (missing default.xex or maps/mainmenu.map).");
        return 0;
    }
    return 1;
}

static uint64_t gamertag_xuid(const char *tag) {
    uint64_t h = 0xcbf29ce484222325ull;
    for (const char *p = tag; *p; ++p) h = (h ^ (unsigned char)*p) * 0x100000001b3ull;
    return 0xE000000000000000ull | (h & 0x0000ffffffffffffull) | 2ull;
}

static int gamertag_ieq(const char *a, const char *b) {
    while (*a && *b) {
        char ca = (*a >= 'A' && *a <= 'Z') ? (char)(*a + 32) : *a;
        char cb = (*b >= 'A' && *b <= 'Z') ? (char)(*b + 32) : *b;
        if (ca != cb) return 0;
        a++; b++;
    }
    return *a == *b;
}

static int gamertag_valid(const char *tag) {
    if (!tag || !((tag[0] >= 'a' && tag[0] <= 'z') || (tag[0] >= 'A' && tag[0] <= 'Z'))) return 0;
    size_t n = 0;
    for (; tag[n]; ++n) {
        char c = tag[n];
        int alnum = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9');
        if (n >= GAMERTAG_MAX || !(alnum || (c == ' ' && tag[n - 1] != ' '))) return 0;
    }
    return n > 0 && tag[n - 1] != ' ';
}

static void trim_ascii(char *s) {
    size_t n = strlen(s);
    while (n > 0 && (s[n - 1] == '\r' || s[n - 1] == '\n' || s[n - 1] == ' ' || s[n - 1] == '\t')) s[--n] = 0;
}

static void add_profile_unique(const char *tag) {
    if (!tag || !tag[0] || g_cfg.profile_count >= PROFILE_LIST_MAX) return;
    for (int i = 0; i < g_cfg.profile_count; ++i) {
        if (gamertag_ieq(g_cfg.profiles[i], tag)) return;
    }
    snprintf(g_cfg.profiles[g_cfg.profile_count], GAMERTAG_MAX + 1, "%s", tag);
    g_cfg.profile_count++;
}

// The game's created profiles (savegame\\profiles\\catalog.txt, the mirror port/sdk/xam/profiles.c keeps of them) into the
// gamertag list: read at start and again whenever the window is activated.
static void add_catalog_profiles(void) {
    wchar_t cat_path[PATH_CAP];
    join_path(cat_path, PATH_CAP, g_cfg.profiles_dir, L"catalog.txt");
    FILE *cf = _wfopen(cat_path, L"rb");
    if (cf) {
        char line[128];
        if (fgets(line, sizeof(line), cf) && strncmp(line, "H3PROFILES 1", 12) == 0) {
            while (fgets(line, sizeof(line), cf) && g_cfg.profile_count < PROFILE_LIST_MAX) {
                trim_ascii(line);
                if (strlen(line) >= 18 && line[16] == ' ') {
                    const char *gt = line + 17;
                    if (gamertag_valid(gt)) {
                        add_profile_unique(gt);
                    }
                }
            }
        }
        fclose(cf);
    }
}

static void load_launcher_prefs(void) {
    g_cfg.profile_count = 0;
    char saved_profile[GAMERTAG_MAX + 1] = {0};

    wchar_t ini_path[PATH_CAP];
    join_path(ini_path, PATH_CAP, g_cfg.data_dir, L"launcher.ini");
    FILE *f = _wfopen(ini_path, L"rb");
    if (f) {
        char line[PATH_CAP * 4 + 16];
        while (fgets(line, sizeof(line), f)) {
            // Strip only the record terminator. The disc path may end in spaces.
            line[strcspn(line, "\r\n")] = 0;
            if (strncmp(line, "profile=", 8) == 0) {
                snprintf(saved_profile, sizeof(saved_profile), "%s", line + 8);
                trim_ascii(saved_profile);
            } else if (strncmp(line, "skip_launcher=", 14) == 0) {
                g_cfg.skip_launcher = (atoi(line + 14) != 0);
            } else if (strncmp(line, "disc_path=", 10) == 0) {
                wchar_t path[PATH_CAP];
                if (MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, line + 10, -1, path, PATH_CAP))
                    wcscpy(g_cfg.saved_disc_path, path);
            }
        }
        fclose(f);
    }

    if (!g_cfg.profile_from_cli) {
        wchar_t env_w[64] = {0};
        char env_a[64] = {0};
        if (GetEnvironmentVariableW(L"ODST_PROFILE_NAME", env_w, 64) == 0) {
            GetEnvironmentVariableW(L"ODST_GAMERTAG", env_w, 64);
        }
        if (env_w[0]) WideCharToMultiByte(CP_UTF8, 0, env_w, -1, env_a, sizeof(env_a), NULL, NULL);
        if (env_a[0] && gamertag_valid(env_a)) {
            snprintf(g_cfg.profile_name, sizeof(g_cfg.profile_name), "%s", env_a);
        } else if (saved_profile[0] && gamertag_valid(saved_profile)) {
            snprintf(g_cfg.profile_name, sizeof(g_cfg.profile_name), "%s", saved_profile);
        } else {
            snprintf(g_cfg.profile_name, sizeof(g_cfg.profile_name), "Player 1");
        }
    }

    add_profile_unique(g_cfg.profile_name);
    add_profile_unique("Player 1");
    add_catalog_profiles();
}

static int write_launcher_prefs(const wchar_t *path, const wchar_t *disc) {
    FILE *f = _wfopen(path, L"wb");
    if (!f) return 0;
    int ok = fprintf(f, "profile=%s\nskip_launcher=%d\n",
            g_cfg.profile_name[0] ? g_cfg.profile_name : "Player 1",
            g_cfg.skip_launcher ? 1 : 0) >= 0;
    if (disc[0]) {
        char utf8[PATH_CAP * 4];
        ok = ok && WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, disc, -1,
                                       utf8, sizeof(utf8), NULL, NULL) &&
             fprintf(f, "disc_path=%s\n", utf8) >= 0;
    }
    return fclose(f) == 0 && ok;
}

static void save_launcher_prefs(void) {
    ensure_dir_recursive(g_cfg.data_dir);
    wchar_t ini_path[PATH_CAP], tmp[PATH_CAP];
    if (!join_path(ini_path, PATH_CAP, g_cfg.data_dir, L"launcher.ini") ||
        !format_wide(tmp, PATH_CAP, L"%ls.%lu.tmp", ini_path, GetCurrentProcessId()))
        return;
    if (!write_launcher_prefs(tmp, g_cfg.saved_disc_path) ||
        !MoveFileExW(tmp, ini_path, MOVEFILE_REPLACE_EXISTING))
        DeleteFileW(tmp);
}

static int commit_selected_profile(wchar_t *err_out, size_t err_cap) {
    if (g_ui.edit_profile) {
        wchar_t wbuf[64] = {0};
        GetWindowTextW(g_ui.edit_profile, wbuf, 63);
        char abuf[64] = {0};
        WideCharToMultiByte(CP_UTF8, 0, wbuf, -1, abuf, sizeof(abuf), NULL, NULL);
        snprintf(g_cfg.profile_name, sizeof(g_cfg.profile_name), "%s", abuf);
    }

    char cleaned[GAMERTAG_MAX + 1];
    const char *p = g_cfg.profile_name;
    while (*p == ' ') p++;
    snprintf(cleaned, sizeof(cleaned), "%s", p);
    trim_ascii(cleaned);
    if (!cleaned[0]) snprintf(cleaned, sizeof(cleaned), "Player 1");

    if (!gamertag_valid(cleaned)) {
        if (err_out) format_wide(err_out, err_cap, L"Start with a letter (1-15 chars)");
        return 0;
    }
    snprintf(g_cfg.profile_name, sizeof(g_cfg.profile_name), "%s", cleaned);
    add_profile_unique(cleaned);
    save_launcher_prefs();

    // the game makes the profile itself (ODST_STARTUP_PROFILE, port/sdk/xam/profiles.c)
    return 1;
}

static int file_is_newer(const wchar_t *a, const wchar_t *b) {
    WIN32_FILE_ATTRIBUTE_DATA fa, fb;
    if (!GetFileAttributesExW(a, GetFileExInfoStandard, &fa)) return 0;
    if (!GetFileAttributesExW(b, GetFileExInfoStandard, &fb)) return 1;
    return CompareFileTime(&fa.ftLastWriteTime, &fb.ftLastWriteTime) > 0;
}

static void parent_dir(const wchar_t *path, wchar_t *out, size_t cap) {
    wcsncpy(out, path, cap - 1);
    out[cap - 1] = 0;
    wchar_t *slash = wcsrchr(out, L'\\');
    wchar_t *fslash = wcsrchr(out, L'/');
    if (fslash && (!slash || fslash > slash)) slash = fslash;
    if (slash == out || (slash == out + 2 && out[1] == L':')) slash[1] = 0;
    else if (slash) *slash = 0;
    else out[0] = 0;
}

static int validate_odst_disc_dir(wchar_t out[PATH_CAP], const wchar_t *path, wchar_t *reason, size_t reason_cap) {
    if (reason && reason_cap) reason[0] = 0;
    wchar_t candidate[PATH_CAP];
    if (!path || !path[0] || !absolute_path(candidate, path)) {
        if (reason && reason_cap)
            format_wide(reason, reason_cap, L"Select an extracted Halo 3: ODST Campaign Disc 1 folder.");
        return 0;
    }
    size_t len = wcslen(candidate);
    while (len > 3 && (candidate[len - 1] == L'\\' || candidate[len - 1] == L'/')) candidate[--len] = 0;

    if (!is_valid_disc_dir(candidate)) {
        const wchar_t *name = wcsrchr(candidate, L'\\');
        if (name && _wcsicmp(name + 1, L"maps") == 0) {
            wchar_t parent[PATH_CAP], pmaps[PATH_CAP];
            parent_dir(candidate, parent, PATH_CAP);
            if (join_path(pmaps, PATH_CAP, parent, L"maps") && dir_exists(pmaps)) {
                wcscpy(candidate, parent);
            }
        }
    }

    wchar_t intro[PATH_CAP], mid[PATH_CAP], arm[PATH_CAP];
    if (join_path(intro, PATH_CAP, candidate, L"maps\\005_intro.map") && file_exists(intro)) {
        if (reason && reason_cap)
            format_wide(reason, reason_cap, L"That disc is Halo 3, not Halo 3: ODST. Select Halo 3: ODST Campaign Disc 1.");
        return 0;
    }
    if ((join_path(mid, PATH_CAP, candidate, L"maps\\midship.map") && file_exists(mid)) ||
        (join_path(arm, PATH_CAP, candidate, L"maps\\armory.map") && file_exists(arm))) {
        if (reason && reason_cap)
            format_wide(reason, reason_cap, L"That is ODST Disc 2 (Halo 3 Multiplayer). Select Halo 3: ODST Campaign Disc 1.");
        return 0;
    }
    if (!is_valid_disc_dir(candidate)) {
        if (reason && reason_cap)
            format_wide(reason, reason_cap, L"Folder must contain default.xex, maps\\mainmenu.map, and maps\\h100.map.");
        return 0;
    }
    wcscpy(out, candidate);
    return 1;
}

static int normalize_disc_dir(wchar_t out[PATH_CAP], const wchar_t *path) {
    return validate_odst_disc_dir(out, path, NULL, 0);
}

static void write_console_or_stdout(const char *utf8) {
    DWORD len = (DWORD)strlen(utf8);
    HANDLE h = GetStdHandle(STD_OUTPUT_HANDLE);
    if (h && h != INVALID_HANDLE_VALUE) {
        DWORD mode = 0, written = 0;
        if (GetConsoleMode(h, &mode)) {
            WriteConsoleA(h, utf8, len, &written, NULL);
            return;
        }
        if (WriteFile(h, utf8, len, &written, NULL) && written > 0) {
            return;
        }
    }
    if (AttachConsole(ATTACH_PARENT_PROCESS)) {
        h = GetStdHandle(STD_OUTPUT_HANDLE);
        if (h && h != INVALID_HANDLE_VALUE) {
            DWORD written = 0;
            WriteFile(h, utf8, len, &written, NULL);
        }
    }
}

static void print_version(void) {
    char ver[128], abi[64], buf[512];
    WideCharToMultiByte(CP_UTF8, 0, g_cfg.local_version, -1, ver, sizeof(ver), NULL, NULL);
    WideCharToMultiByte(CP_UTF8, 0, g_cfg.shader_abi, -1, abi, sizeof(abi), NULL, NULL);
    snprintf(buf, sizeof(buf), "Halo 3: ODST %s (Windows, shader ABI %s)\r\n",
             ver[0] ? ver : "unknown", abi[0] ? abi : "unknown");
    write_console_or_stdout(buf);
}

static void print_help(void) {
    static const char *help =
        "Halo 3: ODST (Windows)\r\n"
        "\r\n"
        "Usage:\r\n"
        "  Halo3ODST.exe [C:\\path\\to\\Halo3ODST.iso | C:\\path\\to\\odst-disc] [options]\r\n"
        "\r\n"
        "Double-click Halo3ODST.exe for guided first-time setup (select your retail Halo 3: ODST\r\n"
        "Campaign Disc 1 .iso and play). Hold Shift while launching or pass --setup to reopen Setup.\r\n"
        "\r\n"
        "Disc & Setup:\r\n"
        "  --setup                 Open the Setup & Maintenance window\r\n"
        "  --iso PATH              Retail Halo 3: ODST Disc 1 image (XGD2/Redump/raw XISO)\r\n"
        "  --disc PATH             Extracted ODST Disc 1 directory\r\n"
        "  --dlc PATH              DLC map packs directory (STFS LIVE/PIRS/CON)\r\n"
        "  --data PATH             Save/cache/config directory (default: data beside Halo3ODST.exe)\r\n"
        "  --config PATH           Path to halo3_odst.ini config file\r\n"
#ifndef ODST_RELEASE_BUILD
        "  --shader-pack PATH      Override Pack v3 shader pack path\r\n"
#endif
        "  --reextract             Re-extract ISO even if cached disc exists\r\n"
        "  --rebuild-shaders       Re-translate Pack v3 shaders\r\n"
        "  -j, --jobs N            Shader translation threads\r\n"
        "\r\n"
        "Graphics, Input & Multiplayer:\r\n"
        "  --res WxH               Window resolution (e.g. 1920x1080, 3840x2160)\r\n"
        "  --window-mode MODE      windowed, borderless, fullscreen\r\n"
        "  --renderer NAME         auto, vulkan\r\n"
#ifndef ODST_RELEASE_BUILD
        "  --scale 1|2|3           Internal render scale (1=720p, 2=1440p, 3=4K)\r\n"
#endif
        "  --fps N                 Target frame rate (30, 60, 120, 240, or 0 uncapped)\r\n"
#ifndef ODST_RELEASE_BUILD
        "  --interpolate 0|1       Toggle high-Hz frame interpolation\r\n"
        "  --no-interpolate        Shorthand for --interpolate 0\r\n"
#endif
        "  --vsync 0|1             Toggle VSync\r\n"
#ifndef ODST_RELEASE_BUILD
        "  --gamma N               Display gamma curve (0..3)\r\n"
        "  --gpu N                 Select Vulkan GPU index\r\n"
        "  --hd-text MODE          HD UI text mode (0=off, 1=native-resolution font, sdf=Guide SDF)\r\n"
        "  --raw-mouse             Enable raw mouse-look\r\n"
        "  --mouse-capture         Capture cursor to window\r\n"
#else
        "  --hd-text 0|1           Enable or disable HD UI text (default: 1)\r\n"
#endif
        "  --mouse-sens FLOAT      Mouse sensitivity multiplier\r\n"
#ifndef ODST_RELEASE_BUILD
        "  --players 1..4          Local split-screen players\r\n"
        "  --guests 0..3           Local guest players\r\n"
        "  --coop-4p               Allow 4-player local Campaign co-op\r\n"
#endif
        "  --gamertag NAME         Local profile gamertag\r\n"
#ifndef ODST_RELEASE_BUILD
        "  --audio-backend NAME    Audio backend\r\n"
        "  --audio-channels 2|6    Audio channels\r\n"
        "  --no-audio              Disable audio output\r\n"
#endif
        "  --voice / --no-voice    Enable or disable microphone voice chat\r\n"
#ifndef ODST_RELEASE_BUILD
        "  --lan                   Enable System Link LAN over UDP\r\n"
        "  --lan-port PORT         System Link UDP port\r\n"
        "  --lan-addr IP           System Link bind address\r\n"
        "  --lan-slots N           Multi-instance LAN slot count\r\n"
        "  --lan-peer IP[:PORT]    Additional LAN peer\r\n"
#endif
#ifndef ODST_RELEASE_BUILD
        "  --map NAME              Quick-boot directly into a map\r\n"
        "  --frame-stats N         Print frame timing stats every N frames\r\n"
#endif
        "  --version               Print bundled version and exit\r\n";
    write_console_or_stdout(help);
}

static int valid_pe(const wchar_t *path) {
    if (!file_exists(path)) return 0;
    FILE *f = _wfopen(path, L"rb");
    if (!f) return 0;
    uint8_t header[64], signature[4];
    int valid = 0;
    if (fread(header, 1, sizeof(header), f) == sizeof(header) && header[0] == 'M' && header[1] == 'Z') {
        uint32_t offset = (uint32_t)header[60] | ((uint32_t)header[61] << 8) |
                          ((uint32_t)header[62] << 16) | ((uint32_t)header[63] << 24);
        valid = _fseeki64(f, offset, SEEK_SET) == 0 &&
                fread(signature, 1, sizeof(signature), f) == sizeof(signature) &&
                memcmp(signature, "PE\0\0", sizeof(signature)) == 0;
    }
    fclose(f);
    return valid;
}

// Check the pack header, file length and table checksum before offering Play.
static int shader_pack_abi(const wchar_t *path) {
    if (!file_exists(path)) return 0;
    FILE *f = _wfopen(path, L"rb");
    if (!f) return 0;

    union {
        struct s_shader_pack_file_header v2;
        struct s_shader_pack_file_header_v3 v3;
    } header;
    int abi = 0;
    if (fread(&header, 1, sizeof(header), f) != sizeof(header) ||
        header.v3.magic != SHADER_PACK_MAGIC ||
        _fseeki64(f, 0, SEEK_END) != 0 ||
        _ftelli64(f) != (int64_t)header.v3.file_size)
        goto done;

    uint32_t header_size, blob_offset, table_crc;
    int version_abi;
    if (header.v3.version == SHADER_PACK_VERSION_XENOS && header.v3.module_count && header.v3.xenos_count) {
        version_abi = (int)header.v3.abi_version;
        if (version_abi != XE_ABI_VERSION && version_abi != XE_ABI_VERSION_BINDLESS) goto done;
        header_size = version_abi == XE_ABI_VERSION_BINDLESS ? sizeof(struct s_shader_pack_file_header_v3_abi6)
                                                            : sizeof(header.v3);
        blob_offset = header.v3.blob_offset;
        table_crc = header.v3.table_crc32;
        if (header.v3.blob_size != header.v3.file_size - blob_offset) goto done;
    } else if (header.v2.version == SHADER_PACK_VERSION && header.v2.module_count && header.v2.microcode_count) {
        version_abi = SHADER_PACK_VERSION;
        header_size = sizeof(header.v2);
        blob_offset = header.v2.blob_offset;
        table_crc = header.v2.table_crc32;
        if (header.v2.blob_size != header.v2.file_size - blob_offset) goto done;
    } else {
        goto done;
    }
    if (header.v3.header_size != header_size || blob_offset <= header_size || blob_offset >= header.v3.file_size ||
        _fseeki64(f, header_size, SEEK_SET) != 0)
        goto done;

    uint32_t crc_table[256];
    for (uint32_t i = 0; i < 256; ++i) {
        uint32_t entry = i;
        for (int bit = 0; bit < 8; ++bit)
            entry = (entry >> 1) ^ ((entry & 1u) ? 0xedb88320u : 0);
        crc_table[i] = entry;
    }
    uint32_t crc = 0xffffffffu;
    uint8_t bytes[8192];
    for (uint32_t remaining = blob_offset - header_size; remaining > 0;) {
        size_t n = remaining < sizeof(bytes) ? remaining : sizeof(bytes);
        if (fread(bytes, 1, n, f) != n) goto done;
        for (size_t i = 0; i < n; ++i)
            crc = (crc >> 8) ^ crc_table[(crc ^ bytes[i]) & 0xffu];
        remaining -= (uint32_t)n;
    }
    if ((crc ^ 0xffffffffu) == table_crc) abi = version_abi;

done:
    fclose(f);
    return abi;
}

static int select_setup_disc(void) {
    if (g_cfg.disc_path[0])
        return normalize_disc_dir(g_cfg.disc_path, g_cfg.disc_path);
    if (g_cfg.saved_disc_path[0] && normalize_disc_dir(g_cfg.disc_path, g_cfg.saved_disc_path))
        return 1;
    wchar_t cached[PATH_CAP];
    if (join_path(cached, PATH_CAP, g_cfg.data_dir, L"disc") && normalize_disc_dir(g_cfg.disc_path, cached))
        return 1;
    if (join_path(cached, PATH_CAP, g_cfg.here_dir, L"disc") && normalize_disc_dir(g_cfg.disc_path, cached))
        return 1;
    return 0;
}

static const wchar_t *external_disc_path(const wchar_t *disc) {
    wchar_t cached[PATH_CAP];
    join_path(cached, PATH_CAP, g_cfg.data_dir, L"disc");
    return _wcsicmp(disc, cached) == 0 ? L"" : disc;
}

static int managed_pack_current(void) {
    if (shader_pack_abi(g_cfg.shader_pack) != XE_ABI_VERSION) return 0;
    wchar_t pack_dir[PATH_CAP], sidecar[PATH_CAP], text[64];
    parent_dir(g_cfg.shader_pack, pack_dir, PATH_CAP);
    if (g_cfg.shader_abi[0]) {
        join_path(sidecar, PATH_CAP, pack_dir, L"abi.txt");
        read_small_text_file(sidecar, text, 64);
        if (wcscmp(text, g_cfg.shader_abi) != 0) return 0;
    }
    return 1;
}

static int check_setup_ready(wchar_t *reason_out, size_t reason_cap) {
    if (reason_out && reason_cap) reason_out[0] = 0;
    if (g_cfg.iso_path[0]) {
        if (reason_out) format_wide(reason_out, reason_cap, g_cfg.reextract ?
                                   L"Re-extracting the selected ODST Disc 1 image..." : L"Preparing the selected ODST Disc 1 image...");
        return 0;
    }
    if (!select_setup_disc()) {
        if (reason_out) format_wide(reason_out, reason_cap, L"Select your Halo 3: ODST Disc 1 image (.iso) or extracted disc folder.");
        return 0;
    }
    if (!game_path_supported(g_cfg.disc_path, sizeof("\\maps\\mainmenu.map") - 1)) {
        if (reason_out) format_wide(reason_out, reason_cap, L"The disc path is too long or uses characters the game cannot open.");
        return 0;
    }
    if (g_cfg.custom_shader_pack && !shader_pack_abi(g_cfg.shader_pack)) {
        if (reason_out) format_wide(reason_out, reason_cap, L"The specified Vulkan shader pack is missing, corrupt, or incompatible.");
        return 0;
    }

    wchar_t pe[PATH_CAP], xex[PATH_CAP];
    join_path(pe, PATH_CAP, g_cfg.data_dir, L"default.pe");
    join_path(xex, PATH_CAP, g_cfg.disc_path, L"default.xex");
    if (!valid_pe(pe) || file_is_newer(xex, pe) ||
        _wcsicmp(external_disc_path(g_cfg.disc_path), external_disc_path(g_cfg.saved_disc_path)) != 0) {
        if (reason_out) format_wide(reason_out, reason_cap, L"Updating retail executable data...");
        return 0;
    }
    if (!g_cfg.custom_shader_pack && (g_cfg.rebuild_shaders || !managed_pack_current())) {
        if (reason_out) format_wide(reason_out, reason_cap, L"The managed Vulkan shader pack needs rebuilding.");
        return 0;
    }
    return 1;
}

static void ui_set_status(int pct, int err, const wchar_t *stage, const wchar_t *detail) {
    EnterCriticalSection(&g_ui.lock);
    if (pct >= 0) g_ui.progress_pct = pct;
    g_ui.has_error = err;
    if (stage) {
        wcsncpy(g_ui.stage_text, stage, 255);
        g_ui.stage_text[255] = 0;
    }
    if (detail) {
        wcsncpy(g_ui.detail_text, detail, 511);
        g_ui.detail_text[511] = 0;
    }
    LeaveCriticalSection(&g_ui.lock);
    if (g_ui.hwnd) {
        PostMessageW(g_ui.hwnd, WM_APP_PROGRESS, 0, 0);
    }
}

// Encode arguments using the Windows CRT backslash and quote rules.
static int build_command_line(wchar_t *out, size_t cap, const wchar_t *const argv[]) {
    if (!cap) return 0;
    out[0] = 0;
    size_t used = 0;
    for (size_t arg = 0; argv[arg]; ++arg) {
        if (cap - used < (arg ? 4u : 3u)) return 0;
        if (arg) out[used++] = L' ';
        out[used++] = L'"';
        const wchar_t *p = argv[arg];
        for (;;) {
            size_t slashes = 0;
            while (*p == L'\\') {
                ++slashes;
                ++p;
            }
            if (*p == L'"' || !*p) slashes *= 2;
            if (*p == L'"') ++slashes;
            if (slashes + (*p ? 3u : 2u) > cap - used) return 0;
            while (slashes > 0) {
                out[used++] = L'\\';
                --slashes;
            }
            if (!*p) break;
            out[used++] = *p++;
        }
        out[used++] = L'"';
    }
    out[used] = 0;
    return 1;
}

// Run a child tool with CREATE_NO_WINDOW, piping stdout/stderr to setup.log and parsing
// `PROGRESS <0..100> <message>` lines into [pct_start .. pct_end].
static int run_tool_with_progress(const wchar_t *const argv[], HANDLE log_file,
                                  int pct_start, int pct_end, const wchar_t *stage_label,
                                  wchar_t *last_err, size_t last_err_cap) {
    if (InterlockedCompareExchange(&g_ui.cancel_requested, 0, 0)) return -2;

    wchar_t cmd[CMD_CAP];
    if (!build_command_line(cmd, CMD_CAP, argv)) {
        format_wide(last_err, last_err_cap, L"The helper command line is too long.");
        return -1;
    }

    SECURITY_ATTRIBUTES sa = { sizeof(sa), NULL, TRUE };
    HANDLE read_pipe = NULL, write_pipe = NULL;
    if (!CreatePipe(&read_pipe, &write_pipe, &sa, 0)) return -1;
    SetHandleInformation(read_pipe, HANDLE_FLAG_INHERIT, 0);

    STARTUPINFOW si;
    ZeroMemory(&si, sizeof(si));
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    si.hStdOutput = write_pipe;
    si.hStdError = write_pipe;
    si.hStdInput = GetStdHandle(STD_INPUT_HANDLE);

    PROCESS_INFORMATION pi;
    ZeroMemory(&pi, sizeof(pi));
    DWORD flags = CREATE_NO_WINDOW;
    if (!CreateProcessW(argv[0], cmd, NULL, NULL, TRUE, flags, NULL, g_cfg.data_dir, &si, &pi)) {
        DWORD error = GetLastError();
        CloseHandle(read_pipe);
        CloseHandle(write_pipe);
        format_wide(last_err, last_err_cap, L"Failed to launch helper tool (error %lu).", error);
        return -1;
    }
    CloseHandle(write_pipe);
    CloseHandle(pi.hThread);

    EnterCriticalSection(&g_ui.lock);
    g_ui.active_child = pi.hProcess;
    if (InterlockedCompareExchange(&g_ui.cancel_requested, 0, 0)) TerminateProcess(pi.hProcess, 1);
    LeaveCriticalSection(&g_ui.lock);

    char chunk[1024];
    char line[1024];
    size_t line_len = 0;
    DWORD nread = 0;
    while (ReadFile(read_pipe, chunk, sizeof(chunk), &nread, NULL) && nread > 0) {
        if (log_file && log_file != INVALID_HANDLE_VALUE) {
            DWORD written = 0;
            WriteFile(log_file, chunk, nread, &written, NULL);
        }
        if (g_cfg.headless) {
            HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);
            if (hOut && hOut != INVALID_HANDLE_VALUE) {
                DWORD w = 0;
                WriteFile(hOut, chunk, nread, &w, NULL);
            }
        }
        for (DWORD i = 0; i < nread; ++i) {
            char c = chunk[i];
            if (c == '\r') continue;
            if (c == '\n') {
                line[line_len] = 0;
                if (strncmp(line, "PROGRESS ", 9) == 0) {
                    char *endp = NULL;
                    long p = strtol(line + 9, &endp, 10);
                    if (p < 0) p = 0;
                    if (p > 100) p = 100;
                    const char *msg = (endp && *endp == ' ') ? (endp + 1) : "";
                    int mapped = pct_start + (int)((p * (pct_end - pct_start)) / 100);
                    wchar_t wmsg[512] = {0};
                    MultiByteToWideChar(CP_UTF8, 0, msg, -1, wmsg, 511);
                    ui_set_status(mapped, 0, stage_label, wmsg);
                } else if (line[0] == '[') {
                    int cur = 0, tot = 0;
                    if (sscanf(line, "[%d/%d]", &cur, &tot) == 2 && tot > 0) {
                        int p = (cur * 92) / tot;
                        int mapped = pct_start + (p * (pct_end - pct_start)) / 100;
                        wchar_t wline[512] = {0};
                        MultiByteToWideChar(CP_UTF8, 0, line, -1, wline, 511);
                        ui_set_status(mapped, 0, stage_label, wline);
                    } else if (strncmp(line, "[ SPA ]", 7) == 0) {
                        int mapped = pct_start + (96 * (pct_end - pct_start)) / 100;
                        ui_set_status(mapped, 0, stage_label, L"Extracting achievement data and icons...");
                    }
                } else if (strncmp(line, "PREWARM ", 8) == 0) { // the game's pipeline prewarm (desktop_prewarm.c)
                    unsigned done = 0, total = 0;
                    if (sscanf(line + 8, "%u %u", &done, &total) == 2 && total && done <= total) {
                        wchar_t wmsg[128];
                        format_wide(wmsg, 128, L"Preparing graphics for this device (%u / %u)...", done, total);
                        ui_set_status(pct_start + (int)((uint64_t)done * (pct_end - pct_start) / total), 0, stage_label,
                                      wmsg);
                    }
                } else if (line_len > 0) {
                    wchar_t wline[512] = {0};
                    MultiByteToWideChar(CP_UTF8, 0, line, -1, wline, 511);
                    wcsncpy(last_err, wline, last_err_cap - 1);
                    last_err[last_err_cap - 1] = 0;
                }
                line_len = 0;
            } else if (line_len < sizeof(line) - 1) {
                line[line_len++] = c;
            }
        }
    }
    CloseHandle(read_pipe);

    WaitForSingleObject(pi.hProcess, INFINITE);
    DWORD exit_code = 1;
    GetExitCodeProcess(pi.hProcess, &exit_code);

    EnterCriticalSection(&g_ui.lock);
    g_ui.active_child = NULL;
    LeaveCriticalSection(&g_ui.lock);
    CloseHandle(pi.hProcess);

    if (InterlockedCompareExchange(&g_ui.cancel_requested, 0, 0)) return -2;
    return (int)exit_code;
}

typedef struct {
    wchar_t path[PATH_CAP];
    wchar_t tmp[PATH_CAP];
    wchar_t backup[PATH_CAP];
    int had_previous;
} SetupFile;

static int remove_setup_file(const wchar_t *path) {
    if (DeleteFileW(path)) return 1;
    DWORD error = GetLastError();
    return error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND;
}

static int prepare_setup_file(SetupFile *file, const wchar_t *dir, const wchar_t *name) {
    if (!join_path(file->path, PATH_CAP, dir, name)) return 0;
    if (!format_wide(file->tmp, PATH_CAP, L"%ls.tmp", file->path) ||
        !format_wide(file->backup, PATH_CAP, L"%ls.bak", file->path)) {
        file->tmp[0] = 0;
        return 0;
    }
    return remove_setup_file(file->tmp);
}

static int move_setup_path(const wchar_t *from, const wchar_t *to) {
    return MoveFileExW(from, to, MOVEFILE_REPLACE_EXISTING);
}

static int sync_setup_file(const wchar_t *path) {
    HANDLE file = CreateFileW(path, GENERIC_WRITE, FILE_SHARE_READ, NULL, OPEN_EXISTING,
                              FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE) return 0;
    BOOL ok = FlushFileBuffers(file);
    return CloseHandle(file) && ok;
}

// Only used on extracted staging trees and retired caches. Never traverse links.
static void remove_disc_tree(const wchar_t *path, unsigned depth) {
    if (depth == 0) return;
    DWORD attr = GetFileAttributesW(path);
    if (attr == INVALID_FILE_ATTRIBUTES) return;
    if (!(attr & FILE_ATTRIBUTE_DIRECTORY)) {
        DeleteFileW(path);
        return;
    }
    if (!(attr & FILE_ATTRIBUTE_REPARSE_POINT)) {
        wchar_t child[PATH_CAP];
        WIN32_FIND_DATAW entry;
        if (!join_path(child, PATH_CAP, path, L"*")) return;
        HANDLE find = FindFirstFileW(child, &entry);
        if (find != INVALID_HANDLE_VALUE) {
            do {
                if (wcscmp(entry.cFileName, L".") == 0 || wcscmp(entry.cFileName, L"..") == 0) continue;
                if (join_path(child, PATH_CAP, path, entry.cFileName)) remove_disc_tree(child, depth - 1);
            } while (FindNextFileW(find, &entry));
            FindClose(find);
        }
    }
    RemoveDirectoryW(path);
}

static int setup_cancelled(void) {
    return InterlockedCompareExchange(&g_ui.cancel_requested, 0, 0) != 0;
}

static int start_publishing(void) {
    EnterCriticalSection(&g_ui.lock);
    int publish = !setup_cancelled();
    g_ui.publishing = publish;
    LeaveCriticalSection(&g_ui.lock);
    return publish;
}

// Keep backups until every replacement has been published.
static int publish_setup(SetupFile files[], size_t count, const wchar_t *disc, const wchar_t *staged_disc,
                         const wchar_t *disc_backup) {
    size_t published = 0;
    int saved_disc = 0, moved_disc = 0, ok = 0;
    for (size_t i = 0; i < count; ++i) {
        SetupFile *file = &files[i];
        if (!sync_setup_file(file->tmp)) goto finish;
        DWORD attr = GetFileAttributesW(file->path);
        if (attr == INVALID_FILE_ATTRIBUTES) {
            DWORD error = GetLastError();
            if (error != ERROR_FILE_NOT_FOUND && error != ERROR_PATH_NOT_FOUND) goto finish;
            continue;
        }
        if (!CreateHardLinkW(file->backup, file->path, NULL) && !CopyFileW(file->path, file->backup, TRUE)) {
            DWORD error = GetLastError();
            if (error != ERROR_FILE_EXISTS && error != ERROR_ALREADY_EXISTS) remove_setup_file(file->backup);
            goto finish;
        }
        file->had_previous = 1;
    }
    if (!start_publishing()) goto finish;
    if (staged_disc[0]) {
        if (GetFileAttributesW(disc_backup) != INVALID_FILE_ATTRIBUTES) goto finish;
        if (GetFileAttributesW(disc) != INVALID_FILE_ATTRIBUTES) {
            if (!MoveFileW(disc, disc_backup)) goto finish;
            saved_disc = 1;
        }
        if (!MoveFileW(staged_disc, disc)) goto finish;
        moved_disc = 1;
    }
    for (; published < count; ++published) {
        if (!move_setup_path(files[published].tmp, files[published].path)) goto finish;
    }
    ok = 1;

finish:
    if (!ok) {
        for (size_t i = 0; i < published; ++i) {
            if (files[i].had_previous) {
                move_setup_path(files[i].backup, files[i].path);
                files[i].had_previous = 0;
            } else {
                remove_setup_file(files[i].path);
            }
        }
        if (moved_disc) move_setup_path(disc, staged_disc);
        if (saved_disc) move_setup_path(disc_backup, disc);
    } else if (saved_disc) {
        remove_disc_tree(disc_backup, 32);
    }
    for (size_t i = 0; i < count; ++i) {
        if (files[i].had_previous) remove_setup_file(files[i].backup);
    }
    return ok;
}

static DWORD WINAPI setup_worker_proc(LPVOID param) {
    (void)param;
    SetupFile files[5] = {0};
    size_t count = 0;
    wchar_t cached_disc[PATH_CAP], staged_disc[PATH_CAP] = {0}, disc_backup[PATH_CAP] = {0};
    wchar_t pack_manifest[PATH_CAP] = {0}, last_err[512] = {0};
    int ok = 0, rc = 0;
    HANDLE lock = INVALID_HANDLE_VALUE, log_file = INVALID_HANDLE_VALUE;

    ensure_dir_recursive(g_cfg.data_dir);
    wchar_t lock_path[PATH_CAP], log_path[PATH_CAP];
    if (!join_path(lock_path, PATH_CAP, g_cfg.data_dir, L".setup.lock") ||
        !join_path(log_path, PATH_CAP, g_cfg.data_dir, L"setup.log") ||
        !join_path(cached_disc, PATH_CAP, g_cfg.data_dir, L"disc"))
        goto staging_failed;
    lock = CreateFileW(lock_path, GENERIC_WRITE, 0, NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (lock == INVALID_HANDLE_VALUE) {
        DWORD error = GetLastError();
        if (error != ERROR_SHARING_VIOLATION) goto staging_failed;
        ui_set_status(0, 1, L"Halo 3: ODST Setup Is Busy", L"Another launcher is preparing this data folder.");
        goto finish;
    }
    log_file = CreateFileW(log_path, GENERIC_WRITE, FILE_SHARE_READ, NULL,
                          CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);

    if (g_cfg.custom_shader_pack && !shader_pack_abi(g_cfg.shader_pack)) {
        ui_set_status(0, 1, L"Invalid Vulkan Shader Pack",
                      L"The specified pack is missing, corrupt, or incompatible. Provide a valid pack or remove the override.");
        goto finish;
    }

    int has_base = select_setup_disc();
    int need_extract = g_cfg.iso_path[0] != 0;
    if (has_base && !need_extract && !game_path_supported(g_cfg.disc_path, sizeof("\\maps\\mainmenu.map") - 1)) {
        ui_set_status(0, 1, L"Halo 3: ODST Disc Path Error",
                      L"Choose a shorter disc path with characters supported by the Windows system code page.");
        goto finish;
    }
    wchar_t dlc_root[PATH_CAP] = {0};
    DWORD dlc_len = GetEnvironmentVariableW(L"ODST_DLC", dlc_root, PATH_CAP);
    if (dlc_len >= PATH_CAP) goto staging_failed;
    if (!dlc_len && !join_path(dlc_root, PATH_CAP, g_cfg.data_dir, L"dlc")) goto staging_failed;

    const wchar_t *disc = g_cfg.disc_path;
    if (need_extract) {
        if (!validate_odst_iso(g_cfg.iso_path, last_err, 512)) {
            ui_set_status(0, 1, L"Invalid ODST Disc Image", last_err);
            goto finish;
        }
        wchar_t xiso[PATH_CAP], disc_tmp[PATH_CAP];
        if (!join_path(xiso, PATH_CAP, g_cfg.bin_dir, L"xiso.exe") ||
            !join_path(disc_tmp, PATH_CAP, g_cfg.data_dir, L"disc.tmp") ||
            !join_path(disc_backup, PATH_CAP, g_cfg.data_dir, L"disc.bak"))
            goto staging_failed;
        remove_disc_tree(disc_tmp, 32);
        if (!CreateDirectoryW(disc_tmp, NULL)) goto staging_failed;
        wcscpy(staged_disc, disc_tmp);
        disc = staged_disc;
        const wchar_t *label = L"Step 1 of 2 - Extracting Halo 3: ODST";
        ui_set_status(1, 0, label, L"Scanning Xbox 360 disc image...");
        const wchar_t *argv[] = { xiso, L"extract", L"--progress", g_cfg.iso_path, disc, NULL };
        last_err[0] = 0;
        rc = run_tool_with_progress(argv, log_file, 0, 55, label, last_err, 512);
        if (setup_cancelled()) goto cancelled;
        if (rc != 0 || !is_valid_disc_dir(disc)) {
            ui_set_status(0, 1, L"ISO Extraction Failed",
                          rc != 0 && last_err[0] ? last_err :
                          L"Select a retail Halo 3: ODST Campaign Disc 1 ISO with default.xex, maps\\mainmenu.map, and maps\\h100.map.");
            goto finish;
        }
    } else if (!has_base) {
        ui_set_status(0, 1, L"Invalid Halo 3: ODST Disc",
                      L"Select an extracted Halo 3: ODST Disc 1 folder with default.xex, maps\\mainmenu.map and maps\\h100.map.");
        goto finish;
    }

    const wchar_t *external = need_extract ? L"" : external_disc_path(disc);
    int disc_changed = _wcsicmp(external, g_cfg.saved_disc_path) != 0;
    wchar_t xex[PATH_CAP], active_pe[PATH_CAP];
    if (!join_path(xex, PATH_CAP, disc, L"default.xex") ||
        !join_path(active_pe, PATH_CAP, g_cfg.data_dir, L"default.pe"))
        goto staging_failed;
    const wchar_t *pe = active_pe;
    int need_pe = need_extract || disc_changed || !valid_pe(pe) || file_is_newer(xex, pe);
    if (need_pe) {
        wchar_t xex2pe[PATH_CAP];
        SetupFile *output = &files[count++];
        if (!join_path(xex2pe, PATH_CAP, g_cfg.bin_dir, L"xex2pe.exe") ||
            !prepare_setup_file(output, g_cfg.data_dir, L"default.pe"))
            goto staging_failed;
        pe = output->tmp;
        const wchar_t *label = L"Unpacking default.xex";
        int unpack_start = need_extract ? 56 : 2;
        ui_set_status(unpack_start, 0, label, L"Preparing the Halo 3: ODST executable...");
        const wchar_t *argv[] = { xex2pe, xex, pe, NULL };
        last_err[0] = 0;
        rc = run_tool_with_progress(argv, log_file, unpack_start, unpack_start + 2, label, last_err, 512);
        if (setup_cancelled()) goto cancelled;
        if (rc != 0 || !valid_pe(pe)) {
            ui_set_status(0, 1, L"XEX Unpack Failed",
                          rc != 0 && last_err[0] ? last_err : L"Failed to unpack a valid Halo 3: ODST executable. See setup.log for details.");
            goto finish;
        }
    }

    if (!g_cfg.custom_shader_pack && (need_pe || g_cfg.rebuild_shaders || !managed_pack_current())) {
        wchar_t pack_dir[PATH_CAP], maps[PATH_CAP], shaderpack[PATH_CAP], jobs[32], abi[8];
        parent_dir(g_cfg.shader_pack, pack_dir, PATH_CAP);
        ensure_dir_recursive(pack_dir);
        SetupFile *output = &files[count++];
        if (!join_path(maps, PATH_CAP, disc, L"maps") ||
            !join_path(shaderpack, PATH_CAP, g_cfg.bin_dir, L"shaderpack.exe") ||
            !prepare_setup_file(output, pack_dir, L"odst_shaders.pack") ||
            !format_wide(jobs, 32, L"%d", g_cfg.jobs) ||
            !format_wide(abi, 8, L"%d", XE_ABI_VERSION))
            goto staging_failed;
        if (!format_wide(pack_manifest, PATH_CAP, L"%ls.tsv", output->tmp)) {
            pack_manifest[0] = 0;
            goto staging_failed;
        }
        if (!remove_setup_file(pack_manifest)) goto staging_failed;
        const wchar_t *argv[17] = { shaderpack, L"--xenos", L"--xenos-abi", abi, L"--all", L"--progress",
                                 L"--maps-dir", maps, L"--executable", pe, L"--out", output->tmp, L"-j", jobs };
        if (dir_exists(dlc_root)) {
            argv[14] = L"--dlc-dir";
            argv[15] = dlc_root;
        }
        const wchar_t *label = L"Compiling Vulkan Shaders";
        int shader_start = need_extract ? 58 : 5;
        ui_set_status(shader_start, 0, label, L"Reading Halo 3: ODST map files...");
        last_err[0] = 0;
        rc = run_tool_with_progress(argv, log_file, shader_start, 99, label, last_err, 512);
        if (setup_cancelled()) goto cancelled;
        if (rc != 0 || shader_pack_abi(output->tmp) != XE_ABI_VERSION) {
            ui_set_status(0, 1, L"Shader Compilation Failed",
                          rc != 0 && last_err[0] ? last_err : L"The helper did not produce a valid ABI 5 shader pack. See setup.log for details.");
            goto finish;
        }
        if (g_cfg.shader_abi[0]) {
            SetupFile *stamp = &files[count++];
            if (!prepare_setup_file(stamp, pack_dir, L"abi.txt") ||
                !write_small_text_file(stamp->tmp, g_cfg.shader_abi))
                goto staging_failed;
        }
    }

    if (disc_changed) {
        SetupFile *prefs = &files[count++];
        if (!prepare_setup_file(prefs, g_cfg.data_dir, L"launcher.ini") ||
            !write_launcher_prefs(prefs->tmp, external))
            goto staging_failed;
    }
    if (!publish_setup(files, count, cached_disc, staged_disc, disc_backup)) goto staging_failed;
    if (pack_manifest[0]) {
        wchar_t manifest[PATH_CAP];
        if (format_wide(manifest, PATH_CAP, L"%ls.tsv", g_cfg.shader_pack))
            move_setup_path(pack_manifest, manifest);
    }
    if (need_extract) {
        wcscpy(g_cfg.disc_path, cached_disc);
        g_cfg.iso_path[0] = 0;
        g_cfg.reextract = 0;
    }
    if (disc_changed) wcscpy(g_cfg.saved_disc_path, external);
    g_cfg.rebuild_shaders = 0;
    ui_set_status(0, 0, L"Ready to Play", L"");
    ok = 1;
    goto finish;

staging_failed:
    if (!setup_cancelled()) {
        ui_set_status(0, 1, L"Setup Could Not Save Files",
                      L"Check available space, data-folder permissions, and path length, then try again.");
        goto finish;
    }
cancelled:
    ui_set_status(0, 0, L"Setup cancelled.", L"Select your Halo 3: ODST disc image or disc folder to try again.");

finish:
    for (size_t i = 0; i < count; ++i) {
        if (files[i].tmp[0]) remove_setup_file(files[i].tmp);
    }
    if (pack_manifest[0]) remove_setup_file(pack_manifest);
    if (staged_disc[0]) remove_disc_tree(staged_disc, 32);
    if (g_cfg.headless && !ok) fwprintf(stderr, L"%ls: %ls\n", g_ui.stage_text, g_ui.detail_text);
    if (log_file != INVALID_HANDLE_VALUE) CloseHandle(log_file);
    if (lock != INVALID_HANDLE_VALUE) CloseHandle(lock);
    if (g_ui.hwnd) PostMessageW(g_ui.hwnd, WM_APP_DONE, (WPARAM)ok, 0);
    return ok ? 0 : 1;
}

static void nav_validate(void);

// The profile fields' vertical offset: with nothing to report (Ready to Play, no detail), the status lines are left out
// and the fields and the checkbox sit in the middle of the card (rows card.top+78 .. +160 of its 186); otherwise they
// keep their place under the status lines. 0 or s_px(-26).
static int profile_dy(void) {
    int centred;
    EnterCriticalSection(&g_ui.lock);
    centred = !g_ui.busy && !g_ui.has_error && g_ui.progress_pct == 0 && g_ui.detail_text[0] == 0 &&
              wcscmp(g_ui.stage_text, L"Ready to Play") == 0;
    LeaveCriticalSection(&g_ui.lock);
    return centred ? -s_px(26) : 0;
}

// The profile fields at profile_dy (the gamertag box, its button and the dropdowns, created at dy 0)
static void layout_profile_controls(void) {
    if (!g_ui.hwnd) return;
    const int dy = profile_dy(), cx = s_px(28) + s_px(20);
    if (g_ui.edit_profile) MoveWindow(g_ui.edit_profile, cx + s_px(112), s_px(180) + dy, s_px(228), s_px(22), TRUE);
    if (g_ui.btn_prof_menu) MoveWindow(g_ui.btn_prof_menu, cx + s_px(352), s_px(172) + dy, s_px(34), s_px(34), TRUE);
}

static void update_button_states(void) {
    if (!g_ui.hwnd) return;
    BOOL idle = !g_ui.busy;
    BOOL ready_idle = g_ui.ready_to_play && idle;

    // Set up: Play Halo 3: ODST, Import 360 Profile and Import 360 Content. Not yet (first run, or Setup reopened): ODST
    // Disc and Disc Folder... Busy: Cancel at the right (there is no Close button: Esc, B or the title bar's close).
    int pad = s_px(28), bw = s_px(142), bh = s_px(36), gap = s_px(12), y1 = s_px(292);
    int c0 = pad;
    int c3 = pad + (bw + gap) * 3;
    // the disc buttons only until ODST is set up; the buttons shown fill the row from the left
    const BOOL show_disc = !g_ui.ready_to_play;
    int next_x = g_ui.ready_to_play ? c0 + (bw + gap) : c0;
    const int disc_x = next_x;
    if (show_disc) next_x += bw + gap;
    const int folder_x = next_x;
    // Import 360 Profile and Import 360 Content once ODST is set up
    const int import_x = next_x;
    const int import_maps_x = import_x + bw + gap;
    const BOOL show_import = g_ui.ready_to_play && import_x <= c3;
    const BOOL show_import_maps = g_ui.ready_to_play && import_maps_x <= c3;

    if (g_ui.btn_play) {
        MoveWindow(g_ui.btn_play, c0, y1, bw, bh, TRUE);
        ShowWindow(g_ui.btn_play, ready_idle ? SW_SHOW : SW_HIDE);
        EnableWindow(g_ui.btn_play, ready_idle);
    }
    if (g_ui.btn_iso) {
        MoveWindow(g_ui.btn_iso, disc_x, y1, bw, bh, TRUE);
        ShowWindow(g_ui.btn_iso, show_disc ? SW_SHOW : SW_HIDE);
        EnableWindow(g_ui.btn_iso, idle && show_disc);
        InvalidateRect(g_ui.btn_iso, NULL, FALSE);
    }
    if (g_ui.btn_folder) {
        MoveWindow(g_ui.btn_folder, folder_x < c3 ? folder_x : c3, y1, bw, bh, TRUE);
        ShowWindow(g_ui.btn_folder, g_ui.ready_to_play ? SW_HIDE : SW_SHOW);
        EnableWindow(g_ui.btn_folder, idle && !g_ui.ready_to_play);
        InvalidateRect(g_ui.btn_folder, NULL, FALSE);
    }
    if (g_ui.btn_cancel) {
        MoveWindow(g_ui.btn_cancel, c3, y1, bw, bh, TRUE);
        ShowWindow(g_ui.btn_cancel, g_ui.busy ? SW_SHOW : SW_HIDE);
        EnableWindow(g_ui.btn_cancel, g_ui.busy);
    }
    if (g_ui.edit_profile) ShowWindow(g_ui.edit_profile, idle ? SW_SHOW : SW_HIDE);
    layout_profile_controls();
    if (g_ui.btn_import) {
        MoveWindow(g_ui.btn_import, import_x, y1, bw, bh, TRUE);
        ShowWindow(g_ui.btn_import, show_import ? SW_SHOW : SW_HIDE);
        EnableWindow(g_ui.btn_import, idle && show_import);
        InvalidateRect(g_ui.btn_import, NULL, FALSE);
    }
    if (g_ui.btn_import_maps) {
        MoveWindow(g_ui.btn_import_maps, import_maps_x, y1, bw, bh, TRUE);
        ShowWindow(g_ui.btn_import_maps, show_import_maps ? SW_SHOW : SW_HIDE);
        EnableWindow(g_ui.btn_import_maps, idle && show_import_maps);
        InvalidateRect(g_ui.btn_import_maps, NULL, FALSE);
    }
    if (g_ui.btn_prof_menu) {
        ShowWindow(g_ui.btn_prof_menu, idle ? SW_SHOW : SW_HIDE);
        EnableWindow(g_ui.btn_prof_menu, idle && g_cfg.profile_count > 1);
    }
    SetWindowTextW(g_ui.btn_cancel, L"Cancel");
    nav_validate();
    InvalidateRect(g_ui.hwnd, NULL, FALSE);
}

static void start_setup_worker(void) {
    if (g_ui.busy) return;
    InterlockedExchange(&g_ui.cancel_requested, 0);
    g_ui.publishing = 0;
    g_ui.ready_to_play = 0;
    g_ui.busy = 1;
    g_ui.has_error = 0;
    g_ui.progress_pct = 0;
    update_button_states();
    g_ui.worker_thread = CreateThread(NULL, 0, setup_worker_proc, NULL, 0, NULL);
    if (!g_ui.worker_thread) {
        g_ui.busy = 0;
        ui_set_status(0, 1, L"Setup Could Not Start", L"Try selecting your Halo 3: ODST disc again.");
        update_button_states();
    }
}

static void pick_iso_file(HWND hwnd) {
    wchar_t path[PATH_CAP] = {0};
    OPENFILENAMEW ofn;
    ZeroMemory(&ofn, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = hwnd;
    ofn.lpstrFilter = L"Xbox 360 ISO Images (*.iso)\0*.iso\0All Files (*.*)\0*.*\0";
    ofn.lpstrFile = path;
    ofn.nMaxFile = PATH_CAP;
    ofn.lpstrTitle = L"Select your Halo 3: ODST Campaign Disc 1 image (.iso)";
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_HIDEREADONLY | OFN_NOCHANGEDIR;
    if (GetOpenFileNameW(&ofn)) {
        wchar_t reason[256];
        if (!validate_odst_iso(path, reason, 256)) {
            ui_set_status(0, 1, L"Not a Halo 3: ODST Disc Image", reason);
            update_button_states();
            return;
        }
        wcsncpy(g_cfg.iso_path, path, PATH_CAP - 1);
        g_cfg.disc_path[0] = 0;
        g_cfg.reextract = 1;
        start_setup_worker();
    }
}

// The Xbox 360 profile importer (port/tools/import-profile/import_profile.c, built into the launcher)
int import_profile_embedded(const char *folder, const char *profile_folder, int force, const char **report_text);

static void show_import_report(HWND hwnd, const char *text, UINT icon) {
    static wchar_t wide[8192];
    if (!MultiByteToWideChar(CP_ACP, 0, text, -1, wide, (int)(sizeof(wide) / sizeof(wide[0])))) wide[0] = 0;
    MessageBoxW(hwnd, wide, L"Import 360 Profile", icon | MB_OK);
}

// Import 360 Profile: asks for the profile's folder (a copied Content\<XUID> folder, or any folder holding the
// profile package), imports its Halo 3: ODST progress into the profile folder (savegame\profiles), and lists it in the
// gamertag menu.
static void import_360_profile(HWND hwnd) {
    BROWSEINFOW bi;
    ZeroMemory(&bi, sizeof(bi));
    bi.hwndOwner = hwnd;
    bi.lpszTitle = L"Select the Xbox 360 profile folder to import (the folder named with the profile's ID, "
                   L"holding FFFE07D1\\00010000\\<profile>)";
    bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE | BIF_NONEWFOLDERBUTTON;
    PIDLIST_ABSOLUTE pidl = SHBrowseForFolderW(&bi);
    if (!pidl) return;
    wchar_t folder[MAX_PATH] = {0};
    const BOOL have = SHGetPathFromIDListW(pidl, folder);
    CoTaskMemFree(pidl);
    char path[PATH_CAP], data[PATH_CAP];
    BOOL lossy = FALSE, data_lossy = FALSE;
    ensure_dir_recursive(g_cfg.profiles_dir);
    if (!have || !WideCharToMultiByte(CP_ACP, WC_NO_BEST_FIT_CHARS, folder, -1, path, sizeof(path), NULL, &lossy) || lossy ||
        !WideCharToMultiByte(CP_ACP, WC_NO_BEST_FIT_CHARS, g_cfg.profiles_dir, -1, data, sizeof(data), NULL, &data_lossy) ||
        data_lossy) {
        MessageBoxW(hwnd, L"That folder's path cannot be read. Move the profile folder somewhere with a plain name "
                          L"(for example C:\\360 Profile) and try again.",
                    L"Import 360 Profile", MB_ICONERROR | MB_OK);
        return;
    }
    const char *report_text = "";
    int result = import_profile_embedded(path, data, 0, &report_text);
    if (result == 2) { // already imported, with progress here
        if (MessageBoxW(hwnd, L"This profile has already been imported, and it has progress here.\n\n"
                              L"Replace that progress with the Xbox 360 profile's? (The old files are kept as .bak.)",
                        L"Import 360 Profile", MB_ICONQUESTION | MB_YESNO) != IDYES)
            return;
        result = import_profile_embedded(path, data, 1, &report_text);
    }
    show_import_report(hwnd, report_text, result == 0 ? MB_ICONINFORMATION : MB_ICONERROR);
    add_catalog_profiles();
    update_button_states();
}

// The 360 screenshot importer (port/tools/import-variants/import_variants.c, built into the launcher)
int import_variants_embedded(const char *folder, const char *data_folder, unsigned long long owner,
                             const char *builtin_folder, const char **report_text);

// Import 360 Content: asks for a folder, finds the Xbox 360 Halo 3: ODST screenshots in it (saved-game packages
// copied off a console, or the files taken out of them), converts each to this build's byte order and saves it as the
// game saves its own, among the signed-in profile's (the gamertag shown): data\content\<its XUID>\4D530877\00000001.
// Films and clips are listed as left out (one recorded on an Xbox 360 cannot play on PC).
static void import_maps_and_modes(HWND hwnd) {
    wchar_t err[128] = {0};
    if (!commit_selected_profile(err, sizeof(err) / sizeof(err[0]))) {
        wchar_t text[256];
        format_wide(text, 256, L"Choose a gamertag first: %ls.", err);
        MessageBoxW(hwnd, text, L"Import 360 Content", MB_ICONERROR | MB_OK);
        return;
    }
    // the profile the game signs in as (port/sdk/xam/profiles.c): Player 1 the offline XUID, any other gamertag its own
    const unsigned long long owner = gamertag_ieq(g_cfg.profile_name, "Player 1") ? 0xE000000000000001ull
                                                                                 : gamertag_xuid(g_cfg.profile_name);
    wchar_t title[256], wname[64] = {0};
    MultiByteToWideChar(CP_UTF8, 0, g_cfg.profile_name, -1, wname, 63);
    format_wide(title, 256, L"Select the folder holding the Xbox 360 Halo 3: ODST screenshots to import into %ls "
                            L"(a copied Content folder, or any folder of them)", wname);
    BROWSEINFOW bi;
    ZeroMemory(&bi, sizeof(bi));
    bi.hwndOwner = hwnd;
    bi.lpszTitle = title;
    bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE | BIF_NONEWFOLDERBUTTON;
    PIDLIST_ABSOLUTE pidl = SHBrowseForFolderW(&bi);
    if (!pidl) return;
    wchar_t folder[MAX_PATH] = {0};
    const BOOL have = SHGetPathFromIDListW(pidl, folder);
    CoTaskMemFree(pidl);
    char path[PATH_CAP], data[PATH_CAP];
    BOOL lossy = FALSE, data_lossy = FALSE;
    ensure_dir_recursive(g_cfg.data_dir);
    if (!have || !WideCharToMultiByte(CP_ACP, WC_NO_BEST_FIT_CHARS, folder, -1, path, sizeof(path), NULL, &lossy) || lossy ||
        !WideCharToMultiByte(CP_ACP, WC_NO_BEST_FIT_CHARS, g_cfg.data_dir, -1, data, sizeof(data), NULL, &data_lossy) ||
        data_lossy) {
        MessageBoxW(hwnd, L"That folder's path cannot be read. Move the folder somewhere with a plain name "
                          L"(for example C:\\360 Content) and try again.",
                    L"Import 360 Content", MB_ICONERROR | MB_OK);
        return;
    }
    HCURSOR old_cursor = SetCursor(LoadCursorW(NULL, IDC_WAIT));
    const char *report_text = "";
    const int result = import_variants_embedded(path, data, owner, NULL, &report_text);
    SetCursor(old_cursor);
    static wchar_t wide[16384];
    if (!MultiByteToWideChar(CP_ACP, 0, report_text, -1, wide, (int)(sizeof(wide) / sizeof(wide[0])))) wide[0] = 0;
    MessageBoxW(hwnd, wide, L"Import 360 Content",
                (result == 0 ? MB_ICONINFORMATION : MB_ICONWARNING) | MB_OK);
    update_button_states();
}

static void pick_disc_folder(HWND hwnd) {
    BROWSEINFOW bi;
    ZeroMemory(&bi, sizeof(bi));
    bi.hwndOwner = hwnd;
    bi.lpszTitle = L"Select your extracted Halo 3: ODST Campaign Disc 1 folder (containing default.xex and maps\\)";
    bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE | BIF_NONEWFOLDERBUTTON;
    PIDLIST_ABSOLUTE pidl = SHBrowseForFolderW(&bi);
    if (pidl) {
        wchar_t path[PATH_CAP] = {0};
        if (SHGetPathFromIDListW(pidl, path)) {
            wchar_t reason[256];
            if (!validate_odst_disc_dir(g_cfg.disc_path, path, reason, 256)) {
                ui_set_status(0, 1, L"Not a Halo 3: ODST Disc Folder", reason);
                update_button_states();
            } else {
                g_cfg.iso_path[0] = 0;
                g_cfg.reextract = 0;
                start_setup_worker();
            }
        }
        CoTaskMemFree(pidl);
    }
}


// ODST's menu colours (its main menu, as the game draws it): near-black green-grey panels, grey rules, white
// selected text and sage-grey items, the crimson selection bar (COL_G_AMBER: its accent, where Halo 3's was amber)
#define COL_G_BACK_TOP   RGB(8, 9, 8)
#define COL_G_BACK_BOT   RGB(3, 3, 3)
#define COL_G_HEAD_TOP   RGB(14, 17, 15)
#define COL_G_HEAD_BOT   RGB(10, 12, 11)
#define COL_G_CARD_TOP   RGB(11, 14, 12)
#define COL_G_CARD_BOT   RGB(6, 8, 7)
#define COL_G_BORDER     RGB(52, 54, 52)
#define COL_G_RULE       RGB(102, 103, 102)
#define COL_G_BRACKET    RGB(102, 103, 102)
#define COL_G_PANE       RGB(20, 23, 21)
#define COL_G_PANE_BOT   RGB(10, 13, 11)
#define COL_G_FOOTER     RGB(10, 14, 12)
#define COL_G_WHITE      RGB(232, 232, 232)
#define COL_G_HILITE     RGB(224, 224, 224)
#define COL_G_ICE        RGB(124, 136, 126)
#define COL_G_DIM        RGB(70, 76, 71)
#define COL_G_AMBER      RGB(122, 58, 48)
#define COL_G_FIELD      RGB(5, 7, 6)

static COLORREF mix_col(COLORREF a, COLORREF b, float t) {
    if (t < 0.0f) t = 0.0f;
    if (t > 1.0f) t = 1.0f;
    return RGB((int)(GetRValue(a) + (GetRValue(b) - GetRValue(a)) * t + 0.5f),
               (int)(GetGValue(a) + (GetGValue(b) - GetGValue(a)) * t + 0.5f),
               (int)(GetBValue(a) + (GetBValue(b) - GetBValue(a)) * t + 0.5f));
}

static void fill_col(HDC hdc, RECT rc, COLORREF c) {
    HBRUSH b = CreateSolidBrush(c);
    FillRect(hdc, &rc, b);
    DeleteObject(b);
}

static void fill_vgrad(HDC hdc, RECT rc, COLORREF top, COLORREF bottom) {
    const int h = rc.bottom - rc.top;
    for (int y = 0; y < h; y += 2) {
        RECT line = { rc.left, rc.top + y, rc.right, rc.top + (y + 2 < h ? y + 2 : h) };
        fill_col(hdc, line, mix_col(top, bottom, h > 1 ? (float)y / (float)(h - 1) : 0.0f));
    }
}

static void fill_hgrad(HDC hdc, RECT rc, COLORREF left, COLORREF right) {
    const int w = rc.right - rc.left;
    for (int x = 0; x < w; x += 2) {
        RECT col = { rc.left + x, rc.top, rc.left + (x + 2 < w ? x + 2 : w), rc.bottom };
        fill_col(hdc, col, mix_col(left, right, w > 1 ? (float)x / (float)(w - 1) : 0.0f));
    }
}

static void frame_col(HDC hdc, RECT rc, COLORREF c) {
    HBRUSH b = CreateSolidBrush(c);
    FrameRect(hdc, &rc, b);
    DeleteObject(b);
}

// The Guide card's corner brackets (Halo 2's), `len` along each edge
static void draw_brackets(HDC hdc, RECT rc, int len) {
    const int t = s_px(2) > 1 ? s_px(2) : 2, lv = len * 3 / 4;
    RECT parts[8] = {
        { rc.left, rc.top, rc.left + len, rc.top + t }, { rc.left, rc.top, rc.left + t, rc.top + lv },
        { rc.right - len, rc.top, rc.right, rc.top + t }, { rc.right - t, rc.top, rc.right, rc.top + lv },
        { rc.left, rc.bottom - t, rc.left + len, rc.bottom }, { rc.left, rc.bottom - lv, rc.left + t, rc.bottom },
        { rc.right - len, rc.bottom - t, rc.right, rc.bottom }, { rc.right - t, rc.bottom - lv, rc.right, rc.bottom },
    };
    for (int i = 0; i < 8; ++i) fill_col(hdc, parts[i], COL_G_BRACKET);
}

// ODST's selection bar (its menus'): dark at both ends, glowing crimson through the middle, pulsing between its
// peak and trough every 2 seconds from the peak as the row takes the selection
static const struct { float at; COLORREF peak, trough; } k_bar_stops[] = {
    { 0.00f, RGB(12, 10, 9), RGB(10, 9, 8) },    { 0.07f, RGB(21, 15, 13), RGB(17, 12, 11) },
    { 0.20f, RGB(54, 33, 28), RGB(43, 26, 22) }, { 0.35f, RGB(63, 37, 32), RGB(50, 30, 26) },
    { 0.62f, RGB(61, 32, 28), RGB(49, 26, 22) }, { 0.78f, RGB(48, 25, 22), RGB(38, 20, 18) },
    { 0.92f, RGB(18, 11, 10), RGB(14, 9, 8) },   { 1.00f, RGB(11, 9, 8), RGB(9, 7, 6) },
};

static float nav_pulse(void) {
    const DWORD elapsed = GetTickCount() - g_nav_since;
    const float phase = (float)(elapsed % 2000u) / 2000.0f;
    return 0.5f + 0.5f * cosf(phase * 6.28318531f);
}

static void draw_focus_bar(HDC hdc, RECT rc) {
    const float pulse = nav_pulse();
    const int h = rc.bottom - rc.top, edge = h * 3 / 25 > 1 ? h * 3 / 25 : 1;
    const int n = (int)(sizeof(k_bar_stops) / sizeof(k_bar_stops[0]));
    for (int i = 0; i + 1 < n; ++i) {
        const int x0 = rc.left + (int)((rc.right - rc.left) * k_bar_stops[i].at);
        const int x1 = rc.left + (int)((rc.right - rc.left) * k_bar_stops[i + 1].at);
        if (x1 <= x0) continue;
        const COLORREF l = mix_col(k_bar_stops[i].trough, k_bar_stops[i].peak, pulse);
        const COLORREF r = mix_col(k_bar_stops[i + 1].trough, k_bar_stops[i + 1].peak, pulse);
        RECT top = { x0, rc.top, x1, rc.top + edge }, mid = { x0, rc.top + edge, x1, rc.bottom - edge },
             bot = { x0, rc.bottom - edge, x1, rc.bottom };
        fill_hgrad(hdc, top, l, r);
        fill_hgrad(hdc, mid, mix_col(RGB(0, 0, 0), l, 0.965f), mix_col(RGB(0, 0, 0), r, 0.965f));
        fill_hgrad(hdc, bot, l, r);
    }
}

// A controller button's glyph as the Guide's footer shows it (a coloured disc and its letter), or a keyboard key's
// keycap; then its label. Returns the width drawn.
static int glyph_icon_draw(HDC hdc, int cell, int x, int y, int size);

// The Xbox 360 button icons (controller_glyph_icons.h's cells): A B X Y LB RB LT RT, the D-pad's up down left right,
// Start Back, the sticks' clicks, the sticks
enum { GLYPH_A = 0, GLYPH_B = 1, GLYPH_Y = 3, GLYPH_LB = 4, GLYPH_RB = 5, GLYPH_DPAD_LEFT = 10, GLYPH_DPAD_RIGHT = 11 };

// A keyboard key's keycap as the game draws it (port/tools/generate_keycap.py: a rim and a face, each a rounded rect with
// a vertical gradient, and the legend in Halo 3 Body), coloured for the controller button it stands for (A green,
// B red, X blue, Y gold, else silver), centred on cy. Returns its width.
static void fill_round_vgrad(HDC hdc, RECT rc, int radius, COLORREF top, COLORREF bottom, float bottom_at,
                             COLORREF edge) {
    HRGN rgn = CreateRoundRectRgn(rc.left, rc.top, rc.right + 1, rc.bottom + 1, radius * 2, radius * 2);
    SelectClipRgn(hdc, rgn);
    const int h = rc.bottom - rc.top;
    for (int y = 0; y < h; ++y) {
        const float t = h > 1 ? (float)y / (float)(h - 1) / bottom_at : 0.0f;
        RECT line = { rc.left, rc.top + y, rc.right, rc.top + y + 1 };
        fill_col(hdc, line, mix_col(top, bottom, t));
    }
    SelectClipRgn(hdc, NULL);
    HBRUSH br = CreateSolidBrush(edge);
    FrameRgn(hdc, rgn, br, 1, 1);
    DeleteObject(br);
    DeleteObject(rgn);
}

static int draw_keycap(HDC hdc, int x, int cy, const wchar_t *key, const wchar_t *pad) {
    // Upper lip, lower skirt, face highlight, face base, legend (generate_keycap.py's PALETTES)
    static const COLORREF palettes[5][5] = {
        { RGB(0xf2, 0xf6, 0xf8), RGB(0x60, 0x6e, 0x7e), RGB(0xe4, 0xe9, 0xeb), RGB(0xac, 0xb7, 0xc1), RGB(0x25, 0x35, 0x47) },
        { RGB(0x9a, 0xcb, 0x79), RGB(0x28, 0x46, 0x26), RGB(0x44, 0x5f, 0x37), RGB(0x26, 0x3e, 0x24), RGB(0xdb, 0xf7, 0xc5) },
        { RGB(0xf1, 0x84, 0x7b), RGB(0x61, 0x2c, 0x32), RGB(0x80, 0x40, 0x3d), RGB(0x4f, 0x25, 0x29), RGB(0xff, 0xe0, 0xd9) },
        { RGB(0x80, 0xb6, 0xe9), RGB(0x28, 0x46, 0x64), RGB(0x39, 0x5d, 0x84), RGB(0x22, 0x3d, 0x5d), RGB(0xd5, 0xec, 0xff) },
        { RGB(0xef, 0xc6, 0x56), RGB(0x71, 0x50, 0x1d), RGB(0x87, 0x66, 0x22), RGB(0x55, 0x3c, 0x14), RGB(0xff, 0xf1, 0xb7) },
    };
    int p = 0;
    if (pad && pad[0] && !pad[1])
        p = pad[0] == L'A' ? 1 : pad[0] == L'B' ? 2 : pad[0] == L'X' ? 3 : pad[0] == L'Y' ? 4 : 0;
    const COLORREF *c = palettes[p];
    const int h = s_px(24);
    const float k = (float)h / 28.0f;
    HGDIOBJ of = SelectObject(hdc, g_ui.font_key);
    SIZE sz;
    GetTextExtentPoint32W(hdc, key, lstrlenW(key), &sz);
    int w = sz.cx + (int)(13.0f * k + 0.5f);
    if (w < h) w = h;
    const int top = cy - h / 2;
    RECT rim = { x, top + (int)(1.0f * k), x + w, top + h - (int)(1.0f * k) };
    fill_round_vgrad(hdc, rim, (int)(5.5f * k + 0.5f), c[0], c[1], 0.70f, RGB(0x07, 0x0d, 0x14));
    RECT face = { x + (int)(1.75f * k + 0.5f), top + (int)(2.25f * k + 0.5f), x + w - (int)(1.75f * k + 0.5f),
                  top + (int)(24.05f * k + 0.5f) };
    fill_round_vgrad(hdc, face, (int)(4.3f * k + 0.5f), c[2], c[3], 1.0f, c[0]);
    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, c[4]);
    DrawTextW(hdc, key, -1, &face, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    SelectObject(hdc, of);
    return w;
}

static int draw_prompt(HDC hdc, int x, int cy, int cell0, int cell1, const wchar_t *pad, COLORREF pad_col,
                       const wchar_t *key, const wchar_t *label) {
    SIZE sz;
    HGDIOBJ of = SelectObject(hdc, g_ui.font_small);
    int w;
    SetBkMode(hdc, TRANSPARENT);
    const int icon = s_px(24);
    if (g_nav_pad && glyph_icon_draw(hdc, cell0, x, cy - icon / 2, icon)) { // the HD icons
        w = icon;
        if (cell1 >= 0 && glyph_icon_draw(hdc, cell1, x + icon, cy - icon / 2, icon)) w += icon;
    } else if (g_nav_pad) {
        const int d = s_px(18);
        const int wide = lstrlenW(pad) > 1;
        GetTextExtentPoint32W(hdc, pad, lstrlenW(pad), &sz);
        RECT disc = { x, cy - d / 2, x + (wide ? sz.cx + s_px(14) : d), cy + d / 2 };
        HBRUSH br = CreateSolidBrush(pad_col);
        HPEN pen = CreatePen(PS_SOLID, 1, mix_col(pad_col, RGB(255, 255, 255), 0.35f));
        HGDIOBJ ob = SelectObject(hdc, br), op = SelectObject(hdc, pen);
        if (wide) RoundRect(hdc, disc.left, disc.top, disc.right, disc.bottom, d, d);
        else Ellipse(hdc, disc.left, disc.top, disc.right, disc.bottom);
        SelectObject(hdc, ob); SelectObject(hdc, op);
        DeleteObject(br); DeleteObject(pen);
        SetTextColor(hdc, RGB(255, 255, 255));
        DrawTextW(hdc, pad, -1, &disc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        w = disc.right - disc.left;
    } else {
        w = draw_keycap(hdc, x, cy, key, pad);
    }
    SelectObject(hdc, g_ui.font_body);
    GetTextExtentPoint32W(hdc, label, lstrlenW(label), &sz);
    RECT lr = { x + w + s_px(8), cy - s_px(12), x + w + s_px(8) + sz.cx + s_px(4), cy + s_px(12) };
    SetTextColor(hdc, COL_G_WHITE);
    DrawTextW(hdc, label, -1, &lr, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    SelectObject(hdc, of);
    return w + s_px(8) + sz.cx;
}

// A row's selection bar (client coordinates), at profile_dy
static RECT nav_row_rect(int row) {
    const int dy = profile_dy(), cx = s_px(48), card = s_px(90);
    int top = 0, bottom = 0, right = cx + s_px(358);
    switch (row) {
    case NAV_GAMERTAG: top = 78; bottom = 120; right = cx + s_px(392); break;
    case NAV_SKIP: top = 130; bottom = 160; right = cx + s_px(180); break;
    }
    RECT r = { cx - s_px(10), card + s_px(top) + dy, right, card + s_px(bottom) + dy };
    return r;
}

static int nav_rows_shown(void) { return !g_ui.busy; }

// The bottom row's buttons that can be chosen now, left to right; returns how many
static int nav_buttons(HWND out[8]) {
    HWND all[] = { g_ui.btn_play, g_ui.btn_iso, g_ui.btn_folder, g_ui.btn_import, g_ui.btn_import_maps,
                   g_ui.btn_cancel };
    int n = 0;
    for (size_t i = 0; i < sizeof(all) / sizeof(all[0]); ++i)
        if (all[i] && IsWindowVisible(all[i]) && IsWindowEnabled(all[i])) out[n++] = all[i];
    for (int i = 1; i < n; ++i) { // by their place
        HWND h = out[i];
        RECT hr; GetWindowRect(h, &hr);
        int j = i;
        for (; j > 0; --j) {
            RECT pr; GetWindowRect(out[j - 1], &pr);
            if (pr.left <= hr.left) break;
            out[j] = out[j - 1];
        }
        out[j] = h;
    }
    return n;
}

static void nav_invalidate(void) {
    if (!g_ui.hwnd) return;
    if (g_nav == NAV_BUTTONS) {
        if (g_nav_button) InvalidateRect(g_nav_button, NULL, FALSE);
    } else {
        RECT r = nav_row_rect(g_nav);
        InvalidateRect(g_ui.hwnd, &r, FALSE); // (the gamertag's field is clipped out: WS_CLIPCHILDREN)
        if (g_nav == NAV_GAMERTAG && g_ui.btn_prof_menu) InvalidateRect(g_ui.btn_prof_menu, NULL, FALSE);
    }
}

// Selects `row` (and `button`, NAV_BUTTONS); a change restarts the pulse at its peak
static void nav_select(int row, HWND button) {
    if (row != NAV_BUTTONS) button = NULL;
    if (row == g_nav && button == g_nav_button) return;
    nav_invalidate();
    g_nav = row;
    g_nav_button = button;
    g_nav_since = GetTickCount();
    nav_invalidate();
    if (g_ui.hwnd) {
        RECT cr; GetClientRect(g_ui.hwnd, &cr);
        RECT footer = { 0, s_px(340), cr.right, cr.bottom };
        InvalidateRect(g_ui.hwnd, &footer, FALSE);
    }
}

// The button the bottom row selects first: Play Halo 3, else its first
static HWND nav_default_button(void) {
    HWND buttons[8];
    const int n = nav_buttons(buttons);
    if (g_ui.btn_play && IsWindowVisible(g_ui.btn_play) && IsWindowEnabled(g_ui.btn_play)) return g_ui.btn_play;
    return n > 0 ? buttons[0] : NULL;
}

// The selection kept on something that can be chosen (the rows hidden while busy, a button gone)
static void nav_validate(void) {
    HWND buttons[8];
    const int n = nav_buttons(buttons);
    if (g_nav != NAV_BUTTONS && !nav_rows_shown()) g_nav = NAV_BUTTONS;
    if (g_nav == NAV_BUTTONS) {
        int found = 0;
        for (int i = 0; i < n; ++i) found |= buttons[i] == g_nav_button;
        if (!found) {
            g_nav_button = nav_default_button();
            g_nav_since = GetTickCount();
        }
    }
}

// Left / right on a row: the checkbox, the gamertag row's profile, the bottom row's button
static void nav_step(int step) {
    nav_validate();
    if (g_nav == NAV_BUTTONS) {
        HWND buttons[8];
        const int n = nav_buttons(buttons);
        int at = 0;
        for (int i = 0; i < n; ++i) if (buttons[i] == g_nav_button) at = i;
        if (n > 0) nav_select(NAV_BUTTONS, buttons[(at + step + n) % n]);
        return;
    }
    if (g_nav == NAV_SKIP) {
        g_cfg.skip_launcher = !g_cfg.skip_launcher;
        save_launcher_prefs();
        nav_invalidate();
        return;
    }
    if (g_nav == NAV_GAMERTAG) { // the profiles in this data folder, in the order the menu lists them
        if (g_cfg.profile_count < 1) return;
        int at = -1;
        for (int i = 0; i < g_cfg.profile_count; ++i)
            if (gamertag_ieq(g_cfg.profiles[i], g_cfg.profile_name)) at = i;
        at = at < 0 ? 0 : (at + step + g_cfg.profile_count) % g_cfg.profile_count;
        SendMessageW(g_ui.hwnd, WM_COMMAND, MAKEWPARAM(IDM_PROF_BASE + at, 0), 0);
        return;
    }
}

// Up / down: the rows, then the bottom row
static void nav_move(int step) {
    nav_validate();
    if (!nav_rows_shown()) return;
    const int row = (g_nav + step + NAV_ROWS) % NAV_ROWS;
    if (row == NAV_BUTTONS) {
        nav_select(NAV_BUTTONS, nav_default_button());
    } else {
        HWND focus = GetFocus();
        if (focus == g_ui.edit_profile)
            SetFocus(g_ui.hwnd); // the arrows leave the text field
        nav_select(row, NULL);
    }
}

// A / Enter / Space: the selected button, the checkbox, the gamertag's text field
static void nav_choose(void) {
    nav_validate();
    if (g_nav == NAV_BUTTONS) {
        if (g_nav_button && IsWindowEnabled(g_nav_button))
            SendMessageW(g_ui.hwnd, WM_COMMAND, MAKEWPARAM(GetDlgCtrlID(g_nav_button), BN_CLICKED), (LPARAM)g_nav_button);
    } else if (g_nav == NAV_SKIP) {
        nav_step(1);
    } else if (g_nav == NAV_GAMERTAG) {
        if (g_ui.edit_profile) { SetFocus(g_ui.edit_profile); SendMessageW(g_ui.edit_profile, EM_SETSEL, 0, -1); }
    }
}

// The row under the pointer (a hovered row takes the selection), -1 none
static int nav_row_at(POINT pt) {
    if (!nav_rows_shown()) return -1;
    for (int row = 0; row < NAV_BUTTONS; ++row) {
        RECT r = nav_row_rect(row);
        if (PtInRect(&r, pt)) return row;
    }
    return -1;
}

// ---- a controller (XInput, loaded at run time): its D-pad and left stick repeat as Halo 3's menus do ----
typedef struct { DWORD packet; WORD buttons; BYTE lt, rt; SHORT lx, ly, rx, ry; } nav_pad_state;
typedef DWORD(WINAPI *nav_get_state_fn)(DWORD, nav_pad_state *);
static nav_get_state_fn g_nav_get_state;
static WORD  g_nav_pad_prev[4];
static int   g_nav_dir = -1;          // the direction held (0 up, 1 down, 2 left, 3 right), -1 none
static DWORD g_nav_dir_next;          // ... repeats at

static void nav_pad_init(void) {
    HMODULE x = LoadLibraryW(L"xinput1_4.dll");
    if (!x) x = LoadLibraryW(L"xinput9_1_0.dll");
    if (x) g_nav_get_state = (nav_get_state_fn)(void *)GetProcAddress(x, "XInputGetState");
}

static void nav_direction(int dir) {
    if (dir == 0 || dir == 1) nav_move(dir == 0 ? -1 : 1);
    else nav_step(dir == 2 ? -1 : 1);
}

static void nav_pad_poll(void) {
    if (!g_nav_get_state || GetForegroundWindow() != g_ui.hwnd) return;
    int held = -1;
    for (DWORD user = 0; user < 4; ++user) {
        nav_pad_state st;
        if (g_nav_get_state(user, &st) != ERROR_SUCCESS) { g_nav_pad_prev[user] = 0; continue; }
        WORD b = st.buttons;
        if (st.ly > 15000) b |= 0x0001; else if (st.ly < -15000) b |= 0x0002;
        if (st.lx < -15000) b |= 0x0004; else if (st.lx > 15000) b |= 0x0008;
        const WORD pressed = (WORD)(b & ~g_nav_pad_prev[user]);
        g_nav_pad_prev[user] = b;
        if (b && !g_nav_pad) {
            g_nav_pad = 1;
            InvalidateRect(g_ui.hwnd, NULL, FALSE);
        }
        if (held < 0) held = (b & 0x0001) ? 0 : (b & 0x0002) ? 1 : (b & 0x0004) ? 2 : (b & 0x0008) ? 3 : -1;
        if (pressed & 0x1000) nav_choose();                                       // A
        if (pressed & 0x2000) PostMessageW(g_ui.hwnd, WM_CLOSE, 0, 0);            // B
        if ((pressed & 0x0010) && !g_ui.busy && g_ui.ready_to_play)               // Start
            SendMessageW(g_ui.hwnd, WM_COMMAND, MAKEWPARAM(IDC_BTN_PLAY, 0), 0);
    }
    const DWORD now = GetTickCount();
    if (held != g_nav_dir) {
        g_nav_dir = held;
        if (held >= 0) { nav_direction(held); g_nav_dir_next = now + 400; }
    } else if (held >= 0 && (LONG)(now - g_nav_dir_next) >= 0) {
        nav_direction(held);
        g_nav_dir_next = now + 120;
    }
}

static void draw_owner_button(const DRAWITEMSTRUCT *dis) {
    HDC hdc = dis->hDC;
    RECT rc = dis->rcItem;
    int id = (int)dis->CtlID;
    int disabled = (dis->itemState & ODS_DISABLED) != 0;
    int pressed = (dis->itemState & ODS_SELECTED) != 0;
    int selected = !disabled && g_nav == NAV_BUTTONS && g_nav_button == dis->hwndItem;

    if (id == IDC_BTN_PROF_MENU) { // the gamertag's profiles: a mark beside its field
        RECT row = nav_row_rect(NAV_GAMERTAG);
        if (g_nav == NAV_GAMERTAG) { // the row's selection bar runs on under it
            RECT bar = row;
            POINT o = { 0, 0 };
            MapWindowPoints(dis->hwndItem, g_ui.hwnd, &o, 1);
            OffsetRect(&bar, -o.x, -o.y);
            int saved = SaveDC(hdc);
            IntersectClipRect(hdc, rc.left, rc.top, rc.right, rc.bottom);
            draw_focus_bar(hdc, bar);
            RestoreDC(hdc, saved);
        } else {
            fill_col(hdc, rc, COL_G_CARD_TOP);
        }
        RECT box = { rc.left + s_px(2), rc.top + s_px(2), rc.right - s_px(2), rc.bottom - s_px(2) };
        fill_col(hdc, box, disabled ? COL_G_CARD_BOT : (pressed ? COL_G_PANE_BOT : COL_G_PANE));
        frame_col(hdc, box, disabled ? COL_G_CARD_BOT : COL_G_BORDER);
        const COLORREF fg = disabled ? COL_G_DIM : (dis->hwndItem == g_ui.hover_btn ? COL_G_WHITE : COL_G_ICE);
        int cx = (rc.left + rc.right) / 2;
        int cy = (rc.top + rc.bottom) / 2;
        int hw = s_px(5);
        int hh = s_px(3);
        POINT tri[3] = {
            { cx - hw, cy - hh + 1 },
            { cx + hw, cy - hh + 1 },
            { cx,      cy + hh + 1 }
        };
        HBRUSH tbr = CreateSolidBrush(fg);
        HPEN tpen = CreatePen(PS_SOLID, 1, fg);
        HGDIOBJ ob = SelectObject(hdc, tbr);
        HGDIOBJ op = SelectObject(hdc, tpen);
        Polygon(hdc, tri, 3);
        SelectObject(hdc, ob);
        SelectObject(hdc, op);
        DeleteObject(tbr);
        DeleteObject(tpen);
        return;
    }

    // as the Guide's list: a dark pane, the selected one Halo 3's pulsing bar; the labels in capitals
    fill_col(hdc, rc, COL_G_BACK_BOT);
    COLORREF fg;
    if (disabled) {
        fill_col(hdc, rc, COL_G_CARD_BOT);
        frame_col(hdc, rc, RGB(34, 36, 34));
        fg = COL_G_DIM;
    } else if (selected) {
        draw_focus_bar(hdc, rc);
        fg = COL_G_WHITE;
    } else {
        fill_vgrad(hdc, rc, pressed ? COL_G_PANE_BOT : COL_G_PANE, COL_G_PANE_BOT);
        frame_col(hdc, rc, id == IDC_BTN_PLAY ? COL_G_AMBER : COL_G_BORDER);
        fg = COL_G_ICE;
    }
    if (selected) { // its marker, as a Guide row's
        const int cy = (rc.top + rc.bottom) / 2, mx = rc.left + s_px(9), hs = s_px(4);
        POINT tri[3] = { { mx - hs / 2, cy - hs }, { mx - hs / 2, cy + hs }, { mx + hs, cy } };
        HBRUSH tbr = CreateSolidBrush(COL_G_WHITE);
        HPEN tpen = CreatePen(PS_SOLID, 1, COL_G_WHITE);
        HGDIOBJ ob = SelectObject(hdc, tbr), op = SelectObject(hdc, tpen);
        Polygon(hdc, tri, 3);
        SelectObject(hdc, ob); SelectObject(hdc, op);
        DeleteObject(tbr); DeleteObject(tpen);
    }

    wchar_t text[128] = {0};
    GetWindowTextW(dis->hwndItem, text, 127);
    CharUpperW(text);
    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, fg);
    HGDIOBJ old_font = SelectObject(hdc, g_ui.font_body);
    RECT fit = { 0, 0, 0, 0 };
    const int room = rc.right - rc.left - s_px(24);
    DrawTextW(hdc, text, -1, &fit, DT_SINGLELINE | DT_NOPREFIX | DT_CALCRECT);
    if (fit.right - fit.left > room) { // a long label: the small font
        SelectObject(hdc, g_ui.font_small);
        RECT small = { 0, 0, 0, 0 };
        DrawTextW(hdc, text, -1, &small, DT_SINGLELINE | DT_NOPREFIX | DT_CALCRECT);
        if (small.right - small.left > room) { // still too long (Import 360 Content): two lines, centred
            RECT lines = { rc.left + s_px(12), 0, rc.right - s_px(12), 0 };
            DrawTextW(hdc, text, -1, &lines, DT_CENTER | DT_WORDBREAK | DT_NOPREFIX | DT_CALCRECT);
            const int height = lines.bottom - lines.top;
            RECT at = { rc.left + s_px(12), (rc.top + rc.bottom - height) / 2, rc.right - s_px(12), 0 };
            at.bottom = at.top + height;
            DrawTextW(hdc, text, -1, &at, DT_CENTER | DT_WORDBREAK | DT_NOPREFIX);
            SelectObject(hdc, old_font);
            return;
        }
    }
    DrawTextW(hdc, text, -1, &rc, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    SelectObject(hdc, old_font);
}

// ---- GDI+ (gdiplus.dll, loaded at run time): draws the Xbox 360 button icons of the footer's prompts ----
typedef struct { UINT32 version; void *debug_callback; BOOL no_background_thread; BOOL no_external_codecs; } gp_input;
typedef int(WINAPI *gp_startup_fn)(ULONG_PTR *, const gp_input *, void *);
typedef int(WINAPI *gp_path_fn)(const WCHAR *, void **);
typedef int(WINAPI *gp_one_fn)(void *);
typedef int(WINAPI *gp_hdc_fn)(HDC, void **);
typedef int(WINAPI *gp_mode_fn)(void *, int);
typedef int(WINAPI *gp_image_rect_fn)(void *, void *, int, int, int, int);
typedef int(WINAPI *gp_pen_fn)(DWORD, float, int, void **);
typedef int(WINAPI *gp_lines_fn)(void *, void *, const POINT *, int);
typedef int(WINAPI *gp_stream_fn)(void *, void **);
typedef int(WINAPI *gp_image_rect_rect_fn)(void *, void *, int, int, int, int, int, int, int, int, int, void *, void *,
    void *);
typedef void *(WINAPI *sh_mem_stream_fn)(const BYTE *, UINT);
typedef int(WINAPI *gp_fill_fn)(DWORD, void **);
typedef int(WINAPI *gp_fill_rect_fn)(void *, void *, int, int, int, int);
typedef int(WINAPI *gp_size_fn)(void *, UINT *);

static struct {
    int tried, ok;
    gp_path_fn bitmap_from_file;
    gp_one_fn dispose_image, delete_graphics, delete_pen;
    gp_hdc_fn graphics_from_hdc;
    gp_mode_fn interpolation, smoothing, pixel_offset, start_cap, end_cap, line_join;
    gp_image_rect_fn draw_image;
    gp_pen_fn create_pen;
    gp_lines_fn draw_lines;
    gp_stream_fn bitmap_from_stream;
    gp_image_rect_rect_fn draw_image_rect_rect;
    gp_fill_fn create_fill;
    gp_one_fn delete_brush;
    gp_fill_rect_fn fill_rect;
    gp_size_fn image_width, image_height;
    void *glyphs;        // controller_glyph_icons.h's atlas, or NULL
    int glyphs_tried;
} g_gp;

static int gdiplus_init(void) {
    if (g_gp.tried) return g_gp.ok;
    g_gp.tried = 1;
    HMODULE gdip = LoadLibraryW(L"gdiplus.dll");
    if (!gdip) return 0;
#define GP_PROC(field, type, name) g_gp.field = (type)(void *)GetProcAddress(gdip, name); if (!g_gp.field) return 0
    gp_startup_fn startup = (gp_startup_fn)(void *)GetProcAddress(gdip, "GdiplusStartup");
    if (!startup) return 0;
    GP_PROC(bitmap_from_file, gp_path_fn, "GdipCreateBitmapFromFile");
    GP_PROC(dispose_image, gp_one_fn, "GdipDisposeImage");
    GP_PROC(delete_graphics, gp_one_fn, "GdipDeleteGraphics");
    GP_PROC(delete_pen, gp_one_fn, "GdipDeletePen");
    GP_PROC(graphics_from_hdc, gp_hdc_fn, "GdipCreateFromHDC");
    GP_PROC(interpolation, gp_mode_fn, "GdipSetInterpolationMode");
    GP_PROC(smoothing, gp_mode_fn, "GdipSetSmoothingMode");
    GP_PROC(pixel_offset, gp_mode_fn, "GdipSetPixelOffsetMode");
    GP_PROC(start_cap, gp_mode_fn, "GdipSetPenStartCap");
    GP_PROC(end_cap, gp_mode_fn, "GdipSetPenEndCap");
    GP_PROC(line_join, gp_mode_fn, "GdipSetPenLineJoin");
    GP_PROC(draw_image, gp_image_rect_fn, "GdipDrawImageRectI");
    GP_PROC(create_pen, gp_pen_fn, "GdipCreatePen1");
    GP_PROC(draw_lines, gp_lines_fn, "GdipDrawLinesI");
    GP_PROC(bitmap_from_stream, gp_stream_fn, "GdipCreateBitmapFromStream");
    GP_PROC(draw_image_rect_rect, gp_image_rect_rect_fn, "GdipDrawImageRectRectI");
    GP_PROC(create_fill, gp_fill_fn, "GdipCreateSolidFill");
    GP_PROC(delete_brush, gp_one_fn, "GdipDeleteBrush");
    GP_PROC(fill_rect, gp_fill_rect_fn, "GdipFillRectangleI");
    GP_PROC(image_width, gp_size_fn, "GdipGetImageWidth");
    GP_PROC(image_height, gp_size_fn, "GdipGetImageHeight");
#undef GP_PROC
    ULONG_PTR token;
    gp_input input = { 1, NULL, FALSE, FALSE };
    if (startup(&token, &input, NULL) != 0) return 0;
    g_gp.ok = 1;
    return 1;
}

// One of controller_glyph_icons.h's 64x64 cells at (x, y), `size` square; 0 when it cannot be drawn
static int glyph_icon_draw(HDC hdc, int cell, int x, int y, int size) {
    if (cell < 0 || cell > 17 || !gdiplus_init()) return 0;
    if (!g_gp.glyphs_tried) {
        g_gp.glyphs_tried = 1;
        HMODULE shlwapi = LoadLibraryW(L"shlwapi.dll");
        sh_mem_stream_fn mem_stream = shlwapi ? (sh_mem_stream_fn)(void *)GetProcAddress(shlwapi, "SHCreateMemStream") : NULL;
        if (!mem_stream && shlwapi) mem_stream = (sh_mem_stream_fn)(void *)GetProcAddress(shlwapi, (LPCSTR)12);
        IStream *stream = mem_stream ? (IStream *)mem_stream(k_controller_glyph_icons_png,
                                                             (UINT)sizeof(k_controller_glyph_icons_png)) : NULL;
        if (stream) {
            if (g_gp.bitmap_from_stream(stream, &g_gp.glyphs) != 0) g_gp.glyphs = NULL;
            IStream_Release(stream);
        }
    }
    void *graphics = NULL;
    if (!g_gp.glyphs || g_gp.graphics_from_hdc(hdc, &graphics) != 0) return 0;
    g_gp.interpolation(graphics, 7); // high-quality bicubic
    g_gp.pixel_offset(graphics, 4);  // half
    const int ok = g_gp.draw_image_rect_rect(graphics, g_gp.glyphs, x, y, size, size, (cell % 8) * 64, (cell / 8) * 64,
                                             64, 64, 2 /* pixels */, NULL, NULL, NULL) == 0;
    g_gp.delete_graphics(graphics);
    return ok;
}

static void paint_window(HWND hwnd) {
    PAINTSTRUCT ps;
    HDC real_dc = BeginPaint(hwnd, &ps);
    RECT cr;
    GetClientRect(hwnd, &cr);

    HDC hdc = CreateCompatibleDC(real_dc);
    HBITMAP bmp = CreateCompatibleBitmap(real_dc, cr.right, cr.bottom);
    HGDIOBJ old_bmp = SelectObject(hdc, bmp);
    nav_validate();

    // Background: the Guide's backdrop
    fill_vgrad(hdc, cr, COL_G_BACK_TOP, COL_G_BACK_BOT);

    // Header: the Guide card's header band and rule; the ODST icon, the title in capitals
    RECT head = { 0, 0, cr.right, s_px(84) };
    fill_vgrad(hdc, head, COL_G_HEAD_TOP, COL_G_HEAD_BOT);
    RECT head_rule = { 0, s_px(84), cr.right, s_px(85) };
    fill_col(hdc, head_rule, COL_G_RULE);
    RECT top_bar = { 0, 0, cr.right, s_px(3) };
    fill_hgrad(hdc, top_bar, COL_G_AMBER, mix_col(COL_G_AMBER, COL_G_HEAD_TOP, 0.85f));
    int pad = s_px(28);
    int icon_sz = s_px(48);
    if (g_ui.icon_big) {
        DrawIconEx(hdc, pad, s_px(18), g_ui.icon_big, icon_sz, icon_sz, 0, NULL, DI_NORMAL);
    }

    SetBkMode(hdc, TRANSPARENT);
    int tx = pad + icon_sz + s_px(16);
    RECT title_rc = { tx, s_px(18), cr.right - pad, s_px(66) };
    SetTextColor(hdc, COL_G_HILITE);
    HGDIOBJ old_font = SelectObject(hdc, g_ui.font_title);
    DrawTextW(hdc, L"ACCOUNT", -1, &title_rc, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

    // Info / Progress card: the Guide's card, its gradient, border and corner brackets
    RECT card = { pad, s_px(90), cr.right - pad, s_px(276) }; // the status lines, the two rows and the progress bar
    fill_vgrad(hdc, card, COL_G_CARD_TOP, COL_G_CARD_BOT);
    frame_col(hdc, card, COL_G_BORDER);
    draw_brackets(hdc, card, s_px(26));

    int cx = card.left + s_px(20);
    int cw = card.right - s_px(20);

    wchar_t stage[256], detail[512];
    int pct, err, busy;
    EnterCriticalSection(&g_ui.lock);
    wcsncpy(stage, g_ui.stage_text, 255); stage[255] = 0;
    wcsncpy(detail, g_ui.detail_text, 511); detail[511] = 0;
    pct = g_ui.progress_pct;
    err = g_ui.has_error;
    busy = g_ui.busy;
    LeaveCriticalSection(&g_ui.lock);

    const int dy = profile_dy(); // nonzero: nothing to report, the fields centred in the card
    if (dy == 0) {
        RECT stage_rc = { cx, card.top + s_px(18), cw, card.top + s_px(42) };
        SetTextColor(hdc, err ? COL_ERR : (pct == 100 && !busy ? COL_OK : COL_G_HILITE));
        SelectObject(hdc, g_ui.font_bold);
        DrawTextW(hdc, stage, -1, &stage_rc, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

        RECT detail_rc = { cx, card.top + s_px(46), cw, card.top + s_px(76) };
        SetTextColor(hdc, err ? COL_ERR : COL_G_ICE);
        SelectObject(hdc, g_ui.font_body);
        DrawTextW(hdc, detail, -1, &detail_rc, DT_LEFT | DT_WORDBREAK);
    }

    // Progress bar (shown while busy or finished at 100%)
    if (busy || pct > 0) {
        RECT bar_bg = { cx, card.top + s_px(116), cw, card.top + s_px(138) };
        fill_col(hdc, bar_bg, COL_G_FIELD);
        frame_col(hdc, bar_bg, COL_G_BORDER);
        if (pct > 0) {
            int fill_w = ((bar_bg.right - bar_bg.left - 2) * pct) / 100;
            if (fill_w < s_px(8)) fill_w = s_px(8);
            if (bar_bg.left + 1 + fill_w > bar_bg.right - 1) fill_w = (bar_bg.right - bar_bg.left) - 2;
            RECT bar_fill = { bar_bg.left + 1, bar_bg.top + 1, bar_bg.left + 1 + fill_w, bar_bg.bottom - 1 };
            if (pct >= 100) fill_col(hdc, bar_fill, COL_OK);
            else draw_focus_bar(hdc, bar_fill);
        }
        wchar_t pct_buf[32];
        format_wide(pct_buf, 32, L"%d%%", pct);
        RECT pct_rc = { cx, card.top + s_px(144), cw, card.top + s_px(164) };
        SetTextColor(hdc, COL_G_ICE);
        SelectObject(hdc, g_ui.font_small);
        DrawTextW(hdc, pct_buf, -1, &pct_rc, DT_RIGHT | DT_SINGLELINE);
    } else {
        if (g_nav != NAV_BUTTONS) // the selected row's bar, under its label and field
            draw_focus_bar(hdc, nav_row_rect(g_nav));

        // Gamertag label + input border + validation error
        RECT plbl = { cx, card.top + s_px(82) + dy, cx + s_px(100), card.top + s_px(100) + dy };
        SetTextColor(hdc, g_nav == NAV_GAMERTAG ? COL_G_WHITE : COL_G_ICE);
        SelectObject(hdc, g_ui.font_body);
        DrawTextW(hdc, L"GAMERTAG", -1, &plbl, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

        RECT psub = { cx, card.top + s_px(100) + dy, cx + s_px(100), card.top + s_px(116) + dy };
        SetTextColor(hdc, g_nav == NAV_GAMERTAG ? COL_G_HILITE : COL_G_DIM);
        SelectObject(hdc, g_ui.font_small);
        DrawTextW(hdc, L"1-15 chars", -1, &psub, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

        RECT ibox = { cx + s_px(104), card.top + s_px(82) + dy, cx + s_px(348), card.top + s_px(116) + dy };
        fill_col(hdc, ibox, COL_BAR_BG);
        frame_col(hdc, ibox, g_ui.profile_err[0] ? COL_ERR : COL_G_BORDER);

        if (g_ui.profile_err[0]) {
            RECT perr = { cx + s_px(396), card.top + s_px(82) + dy, cw, card.top + s_px(116) + dy };
            SetTextColor(hdc, COL_ERR);
            SelectObject(hdc, g_ui.font_small);
            DrawTextW(hdc, g_ui.profile_err, -1, &perr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        }

        // Skip launcher checkbox
        int cbx = cx, cby = card.top + s_px(136) + dy, cbsz = s_px(18);
        RECT cb_rc = { cbx, cby, cbx + cbsz, cby + cbsz };
        fill_col(hdc, cb_rc, g_cfg.skip_launcher ? COL_G_AMBER : COL_G_FIELD);
        frame_col(hdc, cb_rc, (g_cfg.skip_launcher || g_ui.chk_hover || g_nav == NAV_SKIP) ? COL_G_HILITE : COL_G_BORDER);
        if (g_cfg.skip_launcher) {
            HPEN cpen = CreatePen(PS_SOLID, s_px(2) > 1 ? s_px(2) : 2, RGB(255, 255, 255));
            HGDIOBJ op = SelectObject(hdc, cpen);
            MoveToEx(hdc, cbx + s_px(4), cby + s_px(9), NULL);
            LineTo(hdc, cbx + s_px(7), cby + s_px(13));
            LineTo(hdc, cbx + s_px(14), cby + s_px(5));
            SelectObject(hdc, op);
            DeleteObject(cpen);
        }
        RECT clbl = { cbx + cbsz + s_px(8), cby - s_px(2), cw, cby + cbsz + s_px(2) };
        SetTextColor(hdc, (g_ui.chk_hover || g_nav == NAV_SKIP) ? COL_G_WHITE : COL_G_ICE);
        SelectObject(hdc, g_ui.font_body);
        DrawTextW(hdc, L"Skip account menu", -1, &clbl, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    }

    // Footer: the Guide's, its prompts for the controller or the keys, whichever was used last
    RECT foot = { 0, s_px(340), cr.right, cr.bottom };
    fill_col(hdc, foot, COL_G_FOOTER);
    RECT foot_rule = { 0, s_px(340), cr.right, s_px(341) };
    fill_col(hdc, foot_rule, COL_G_RULE);
    {
        const int fy = (s_px(341) + cr.bottom) / 2;
        int fx = pad;
        fx += draw_prompt(hdc, fx, fy, GLYPH_A, -1, L"A", RGB(84, 160, 56), L"Enter",
                          g_nav == NAV_SKIP ? L"Toggle" : L"Select") + s_px(22);
        fx += draw_prompt(hdc, fx, fy, GLYPH_B, -1, L"B", RGB(196, 48, 40), L"Esc", busy ? L"Cancel" : L"Close") +
              s_px(22);
        if (!busy && g_nav == NAV_GAMERTAG)
            fx += draw_prompt(hdc, fx, fy, GLYPH_DPAD_LEFT, GLYPH_DPAD_RIGHT, L"< >", RGB(70, 76, 71), L"< >",
                              L"Profile") + s_px(22);
    }

    SelectObject(hdc, old_font);
    BitBlt(real_dc, 0, 0, cr.right, cr.bottom, hdc, 0, 0, SRCCOPY);
    SelectObject(hdc, old_bmp);
    DeleteObject(bmp);
    DeleteDC(hdc);
    EndPaint(hwnd, &ps);
}

static RECT skip_checkbox_rect(void) {
    RECT r = { s_px(48), s_px(222) + profile_dy(), s_px(228), s_px(250) + profile_dy() };
    return r;
}

static void show_profile_menu(HWND hwnd) {
    if (g_cfg.profile_count <= 1) return;
    HMENU menu = CreatePopupMenu();
    if (!menu) return;
    for (int i = 0; i < g_cfg.profile_count; ++i) {
        wchar_t wname[64] = {0};
        MultiByteToWideChar(CP_UTF8, 0, g_cfg.profiles[i], -1, wname, 63);
        UINT flags = MF_STRING | (gamertag_ieq(g_cfg.profiles[i], g_cfg.profile_name) ? MF_CHECKED : 0);
        AppendMenuW(menu, flags, (UINT_PTR)(IDM_PROF_BASE + i), wname);
    }
    RECT br;
    GetWindowRect(g_ui.btn_prof_menu, &br);
    TrackPopupMenu(menu, TPM_LEFTALIGN | TPM_TOPALIGN, br.left - s_px(248), br.bottom + s_px(2), 0, hwnd, NULL);
    DestroyMenu(menu);
}

// The launcher's pointer (halo3-odst.rc's odst.cur, as the game's), set by setup_window's class registration.
static HCURSOR g_launcher_cursor;

// Closes the launcher's window: the field being typed in is saved first (its focus taken while every field is whole),
// and the fields' notifications while they are destroyed are ignored (g_ui.closing)
static void close_launcher_window(HWND hwnd) {
    HWND focus = GetFocus();
    if (focus && focus != hwnd && IsChild(hwnd, focus)) SetFocus(hwnd);
    g_ui.closing = 1;
    DestroyWindow(hwnd);
}

static void start_prewarm_then_play(HWND hwnd);
static int g_prewarm_done; // the prewarm ran (run_prewarm)

static LRESULT CALLBACK setup_wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_SETCURSOR: {
        // over the window's buttons and lists too (a child asks its parent first); a text field keeps its I-beam
        wchar_t cls[16];
        if (g_launcher_cursor && LOWORD(lp) == HTCLIENT &&
            (!GetClassNameW((HWND)wp, cls, 16) || lstrcmpiW(cls, L"Edit") != 0)) {
            SetCursor(g_launcher_cursor);
            return TRUE;
        }
        break;
    }
    case WM_ACTIVATE:
        // a profile imported while the launcher was open (by another launcher): list it
        if (LOWORD(wp) != WA_INACTIVE && !g_ui.busy) {
            add_catalog_profiles();
            update_button_states();
        }
        break;
    case WM_PAINT:
        paint_window(hwnd);
        return 0;

    case WM_ERASEBKGND:
        return 1;

    case WM_CTLCOLOREDIT: {
        HDC hdc = (HDC)wp;
        SetTextColor(hdc, COL_TEXT);
        SetBkColor(hdc, COL_BAR_BG);
        return (LRESULT)g_ui.brush_input;
    }

    case WM_DRAWITEM: { // drawn off screen, then shown whole (its gradients and the pulse, drawn on screen, flickered)
        const DRAWITEMSTRUCT *dis = (const DRAWITEMSTRUCT *)lp;
        const int w = dis->rcItem.right - dis->rcItem.left, h = dis->rcItem.bottom - dis->rcItem.top;
        HDC mem = w > 0 && h > 0 ? CreateCompatibleDC(dis->hDC) : NULL;
        HBITMAP bmp = mem ? CreateCompatibleBitmap(dis->hDC, w, h) : NULL;
        if (!bmp) {
            if (mem) DeleteDC(mem);
            draw_owner_button(dis);
            return TRUE;
        }
        HGDIOBJ old = SelectObject(mem, bmp);
        DRAWITEMSTRUCT off = *dis;
        off.hDC = mem;
        OffsetRect(&off.rcItem, -dis->rcItem.left, -dis->rcItem.top);
        draw_owner_button(&off);
        BitBlt(dis->hDC, dis->rcItem.left, dis->rcItem.top, w, h, mem, 0, 0, SRCCOPY);
        SelectObject(mem, old);
        DeleteObject(bmp);
        DeleteDC(mem);
        return TRUE;
    }

    case WM_TIMER:
        if (wp == 7) {
            nav_pad_poll();
            nav_invalidate(); // the selection's pulse
            return 0;
        }
        break;

    case WM_MOUSEMOVE: {
        POINT pt = { (short)LOWORD(lp), (short)HIWORD(lp) };
        static LPARAM last_move = -1;
        if (lp != last_move) { // a real move: the keys' prompts, the row under the pointer selected
            last_move = lp;
            if (g_nav_pad) { g_nav_pad = 0; InvalidateRect(hwnd, NULL, FALSE); }
            const int row = nav_row_at(pt);
            if (row >= 0 && row != g_nav) nav_select(row, NULL);
        }
        RECT cbr = skip_checkbox_rect();
        int ch = (!g_ui.busy && PtInRect(&cbr, pt)) ? 1 : 0;
        if (ch != g_ui.chk_hover) {
            g_ui.chk_hover = ch;
            InvalidateRect(hwnd, &cbr, FALSE);
        }
        HWND child = ChildWindowFromPoint(hwnd, pt);
        if (child == hwnd) child = NULL;
        if (child != g_ui.hover_btn) {
            HWND prev = g_ui.hover_btn;
            g_ui.hover_btn = child;
            if (prev) InvalidateRect(prev, NULL, FALSE);
            if (child) InvalidateRect(child, NULL, FALSE);
        }
        return 0;
    }

    case WM_LBUTTONDOWN: {
        if (!g_ui.busy) {
            POINT pt = { (short)LOWORD(lp), (short)HIWORD(lp) };
            RECT cbr = skip_checkbox_rect();
            if (PtInRect(&cbr, pt)) {
                g_cfg.skip_launcher = !g_cfg.skip_launcher;
                save_launcher_prefs();
                InvalidateRect(hwnd, &cbr, FALSE);
                return 0;
            }
            const int row = nav_row_at(pt);
            if (row >= 0) {
                nav_select(row, NULL);
                if (row != NAV_GAMERTAG && GetFocus() == g_ui.edit_profile) SetFocus(hwnd);
                return 0;
            }
        }
        break;
    }

    case WM_DROPFILES: {
        if (g_ui.busy) return 0;
        HDROP hdrop = (HDROP)wp;
        wchar_t dropped[PATH_CAP] = {0};
        UINT dropped_len = DragQueryFileW(hdrop, 0, NULL, 0);
        if (dropped_len >= PATH_CAP) {
            ui_set_status(0, 1, L"Halo 3: ODST Path Is Too Long", L"Choose a media path shorter than 2048 characters.");
        } else if (DragQueryFileW(hdrop, 0, dropped, PATH_CAP) > 0) {
            wchar_t reason[256];
            if (dir_exists(dropped)) {
                if (validate_odst_disc_dir(g_cfg.disc_path, dropped, reason, 256)) {
                    g_cfg.iso_path[0] = 0;
                    g_cfg.reextract = 0;
                    commit_selected_profile(NULL, 0);
                    start_setup_worker();
                } else {
                    ui_set_status(0, 1, L"Not a Halo 3: ODST Disc Folder", reason);
                    update_button_states();
                }
            } else if (file_exists(dropped)) {
                if (validate_odst_iso(dropped, reason, 256)) {
                    wcsncpy(g_cfg.iso_path, dropped, PATH_CAP - 1);
                    g_cfg.disc_path[0] = 0;
                    g_cfg.reextract = 1;
                    commit_selected_profile(NULL, 0);
                    start_setup_worker();
                } else {
                    ui_set_status(0, 1, L"Not a Halo 3: ODST Disc Image", reason);
                    update_button_states();
                }
            }
        }
        DragFinish(hdrop);
        return 0;
    }

    case WM_COMMAND: {
        int id = LOWORD(wp);
        if (id == IDC_EDIT_PROFILE && HIWORD(wp) == EN_SETFOCUS) {
            nav_select(NAV_GAMERTAG, NULL);
            return 0;
        }
        if (id == IDC_EDIT_PROFILE && HIWORD(wp) == EN_CHANGE) {
            if (g_ui.profile_err[0]) {
                g_ui.profile_err[0] = 0;
                InvalidateRect(hwnd, NULL, FALSE);
            }
            return 0;
        }
        if (id >= IDM_PROF_BASE && id < IDM_PROF_BASE + g_cfg.profile_count) {
            int idx = id - IDM_PROF_BASE;
            snprintf(g_cfg.profile_name, sizeof(g_cfg.profile_name), "%s", g_cfg.profiles[idx]);
            wchar_t wname[64] = {0};
            MultiByteToWideChar(CP_UTF8, 0, g_cfg.profile_name, -1, wname, 63);
            if (g_ui.edit_profile) SetWindowTextW(g_ui.edit_profile, wname);
            g_ui.profile_err[0] = 0;
            save_launcher_prefs();
            InvalidateRect(hwnd, NULL, FALSE);
            if (g_ui.edit_profile) InvalidateRect(g_ui.edit_profile, NULL, TRUE);
            return 0;
        }
        switch (id) {
        case IDC_BTN_PROF_MENU:
            show_profile_menu(hwnd);
            return 0;
        case IDC_BTN_ISO:
            if (!commit_selected_profile(g_ui.profile_err, 128)) { InvalidateRect(hwnd, NULL, FALSE); return 0; }
            g_ui.profile_err[0] = 0;
            pick_iso_file(hwnd);
            return 0;
        case IDC_BTN_FOLDER:
            if (!commit_selected_profile(g_ui.profile_err, 128)) { InvalidateRect(hwnd, NULL, FALSE); return 0; }
            g_ui.profile_err[0] = 0;
            pick_disc_folder(hwnd);
            return 0;
        case IDC_BTN_PLAY:
            if (!commit_selected_profile(g_ui.profile_err, 128)) { InvalidateRect(hwnd, NULL, FALSE); return 0; }
            g_ui.profile_err[0] = 0;
            start_prewarm_then_play(hwnd);
            return 0;
        case IDC_BTN_REBUILD:
            g_cfg.rebuild_shaders = 1;
            start_setup_worker();
            return 0;
        case IDC_BTN_DATA:
            ensure_dir_recursive(g_cfg.data_dir);
            ShellExecuteW(hwnd, L"open", g_cfg.data_dir, NULL, NULL, SW_SHOWNORMAL);
            return 0;
        case IDC_BTN_IMPORT:
            import_360_profile(hwnd);
            return 0;
        case IDC_BTN_IMPORT_MAPS:
            import_maps_and_modes(hwnd);
            return 0;
        case IDC_BTN_CANCEL:
            PostMessageW(hwnd, WM_CLOSE, 0, 0);
            return 0;
        }
        break;
    }

    case WM_APP_PROGRESS:
        layout_profile_controls();
        InvalidateRect(hwnd, NULL, FALSE);
        return 0;

    case WM_APP_DONE:
        if (g_ui.worker_thread) {
            WaitForSingleObject(g_ui.worker_thread, 2000);
            CloseHandle(g_ui.worker_thread);
            g_ui.worker_thread = NULL;
        }
        g_ui.busy = 0;
        if (g_ui.prewarming) { // Play's prewarm: the game next, unless it was cancelled
            g_ui.prewarming = 0;
            if (!InterlockedCompareExchange(&g_ui.cancel_requested, 0, 0)) {
                close_launcher_window(hwnd);
                return 0;
            }
            g_prewarm_done = 0;
            g_ui.launch_after_ui = 0;
            ui_set_status(0, 0, L"Ready to Play", L"");
            update_button_states();
            return 0;
        }
        g_ui.ready_to_play = wp != 0 && check_setup_ready(NULL, 0);
        update_button_states();
        return 0;

    case WM_CLOSE:
        if (g_ui.busy) {
            EnterCriticalSection(&g_ui.lock);
            if (!g_ui.publishing) {
                InterlockedExchange(&g_ui.cancel_requested, 1);
                if (g_ui.active_child) TerminateProcess(g_ui.active_child, 1);
            }
            LeaveCriticalSection(&g_ui.lock);
            return 0;
        }
        close_launcher_window(hwnd);
        return 0;

    case WM_DESTROY:
        g_ui.closing = 1;
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

static WNDPROC g_orig_btn_proc = NULL;

static LRESULT CALLBACK btn_subclass_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_ERASEBKGND) return 1; // WM_DRAWITEM draws all of it
    if (msg == WM_MOUSEMOVE) {
        if (g_nav_pad) { g_nav_pad = 0; InvalidateRect(g_ui.hwnd, NULL, FALSE); }
        if (hwnd != g_ui.btn_prof_menu && IsWindowEnabled(hwnd) && !(g_nav == NAV_BUTTONS && g_nav_button == hwnd))
            nav_select(NAV_BUTTONS, hwnd); // hovering selects, as in the Guide
        if (g_ui.hover_btn != hwnd) {
            HWND prev = g_ui.hover_btn;
            g_ui.hover_btn = hwnd;
            if (prev) InvalidateRect(prev, NULL, FALSE);
            InvalidateRect(hwnd, NULL, FALSE);
            TRACKMOUSEEVENT tme = { sizeof(tme), TME_LEAVE, hwnd, 0 };
            TrackMouseEvent(&tme);
        }
    } else if (msg == WM_MOUSELEAVE) {
        if (g_ui.hover_btn == hwnd) {
            g_ui.hover_btn = NULL;
            InvalidateRect(hwnd, NULL, FALSE);
        }
    }
    return CallWindowProcW(g_orig_btn_proc, hwnd, msg, wp, lp);
}

static HWND make_button(HWND parent, HINSTANCE hInst, int id, const wchar_t *label, int x, int y, int w, int h) {
    HWND b = CreateWindowExW(0, L"BUTTON", label, WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
                             x, y, w, h, parent, (HMENU)(INT_PTR)id, hInst, NULL);
    if (b) {
        WNDPROC prev = (WNDPROC)SetWindowLongPtrW(b, GWLP_WNDPROC, (LONG_PTR)btn_subclass_proc);
        if (!g_orig_btn_proc) g_orig_btn_proc = prev;
    }
    return b;
}

static int run_setup_gui(HINSTANCE hInst, int auto_start) {
    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);

    // Query system DPI
    HDC sc = GetDC(NULL);
    g_ui.dpi = sc ? (UINT)GetDeviceCaps(sc, LOGPIXELSX) : 96;
    if (sc) ReleaseDC(NULL, sc);

    g_ui.brush_input = CreateSolidBrush(COL_BAR_BG);
    g_ui.icon_big = (HICON)LoadImageW(hInst, MAKEINTRESOURCEW(IDI_ODST), IMAGE_ICON,
                                      s_px(48), s_px(48), LR_DEFAULTCOLOR);
    g_ui.icon_small = (HICON)LoadImageW(hInst, MAKEINTRESOURCEW(IDI_ODST), IMAGE_ICON,
                                        s_px(16), s_px(16), LR_DEFAULTCOLOR);

    static const struct { const wchar_t *path, *face; } fonts[] = {
        { L"fonts\\halo3.otf", L"Halo 3 Conduit" },   // halo3.otf's family since v0.10.0 (it was "Halo 3 Display")
        { L"fonts\\D-DIN.ttf", L"D-DIN" },
    };
    wchar_t font_path[PATH_CAP];
    const wchar_t *face = NULL;
    for (size_t i = 0; i < sizeof(fonts) / sizeof(fonts[0]); i++) {
        join_path(font_path, PATH_CAP, g_cfg.bin_dir, fonts[i].path);
        if (AddFontResourceExW(font_path, FR_PRIVATE, NULL) > 0) {
            face = fonts[i].face;
            break;
        }
    }
    int has_private_font = face != NULL;
    if (!face) face = L"Segoe UI";
    join_path(font_path, PATH_CAP, g_cfg.bin_dir, L"fonts\\halo3_body.otf");
    const wchar_t *key_face = AddFontResourceExW(font_path, FR_PRIVATE, NULL) > 0 ? L"Halo 3 Body" : face;

    g_ui.font_title = CreateFontW(-s_px(26), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET,
                                  0, 0, CLEARTYPE_QUALITY, 0, face);
    g_ui.font_sub   = CreateFontW(-s_px(13), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET,
                                  0, 0, CLEARTYPE_QUALITY, 0, face);
    g_ui.font_bold  = CreateFontW(-s_px(16), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET,
                                  0, 0, CLEARTYPE_QUALITY, 0, face);
    g_ui.font_body  = CreateFontW(-s_px(13), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET,
                                  0, 0, CLEARTYPE_QUALITY, 0, face);
    g_ui.font_small = CreateFontW(-s_px(11), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET,
                                  0, 0, CLEARTYPE_QUALITY, 0, face);
    g_ui.font_key   = CreateFontW(-s_px(13), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET,
                                  0, 0, CLEARTYPE_QUALITY, 0, key_face);

    WNDCLASSEXW wc;
    ZeroMemory(&wc, sizeof(wc));
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = setup_wnd_proc;
    wc.hInstance = hInst;
    wc.hIcon = g_ui.icon_big;
    wc.hIconSm = g_ui.icon_small;
    g_launcher_cursor = LoadCursorW(hInst, MAKEINTRESOURCEW(102)); // halo3-odst.rc's odst.cur, the game's pointer
    wc.hCursor = g_launcher_cursor ? g_launcher_cursor : LoadCursorW(NULL, IDC_ARROW);
    wc.lpszClassName = L"Halo3ODSTSetupWindow";
    RegisterClassExW(&wc);

    int cw = s_px(660), ch = s_px(388); // 356, and the Guide's footer of prompts
    DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_CLIPCHILDREN;
    RECT wr = { 0, 0, cw, ch };
    AdjustWindowRectEx(&wr, style, FALSE, 0);
    int ww = wr.right - wr.left;
    int wh = wr.bottom - wr.top;
    int sx = (GetSystemMetrics(SM_CXSCREEN) - ww) / 2;
    int sy = (GetSystemMetrics(SM_CYSCREEN) - wh) / 2;

    HWND hwnd = CreateWindowExW(WS_EX_ACCEPTFILES, L"Halo3ODSTSetupWindow", L"Halo 3: ODST",
                                style, sx, sy, ww, wh, NULL, NULL, hInst, NULL);
    g_ui.hwnd = hwnd;

    // Enable Windows 10/11 dark titlebar if dwmapi.dll is available
    HMODULE dwm = LoadLibraryW(L"dwmapi.dll");
    if (dwm) {
        typedef HRESULT (WINAPI *DwmSetAttrFn)(HWND, DWORD, LPCVOID, DWORD);
        DwmSetAttrFn fn = (DwmSetAttrFn)(void *)GetProcAddress(dwm, "DwmSetWindowAttribute");
        if (fn) {
            BOOL dark = TRUE;
            if (FAILED(fn(hwnd, 20, &dark, sizeof(dark)))) {
                fn(hwnd, 19, &dark, sizeof(dark));
            }
        }
        FreeLibrary(dwm);
    }

    int pad = s_px(28);
    int cx = pad + s_px(20);
    // Gamertag text input + dropdown menu button inside card
    wchar_t wprof[64] = {0};
    MultiByteToWideChar(CP_UTF8, 0, g_cfg.profile_name[0] ? g_cfg.profile_name : "Player 1", -1, wprof, 63);
    g_ui.edit_profile = CreateWindowExW(0, L"EDIT", wprof, WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL,
                                        cx + s_px(112), s_px(180), s_px(228), s_px(22),
                                        hwnd, (HMENU)IDC_EDIT_PROFILE, hInst, NULL);
    if (g_ui.edit_profile) {
        SendMessageW(g_ui.edit_profile, WM_SETFONT, (WPARAM)g_ui.font_body, TRUE);
        SendMessageW(g_ui.edit_profile, EM_SETLIMITTEXT, GAMERTAG_MAX, 0);
    }
    g_ui.btn_prof_menu = make_button(hwnd, hInst, IDC_BTN_PROF_MENU, L"v",
                                     cx + s_px(352), s_px(172), s_px(34), s_px(34));
    if (g_ui.btn_prof_menu) {
        EnableWindow(g_ui.btn_prof_menu, g_cfg.profile_count > 1);
    }
    layout_profile_controls();

    int bw = s_px(142), bh = s_px(36), gap = s_px(12);
    int y1 = s_px(292);
    int c0 = pad;
    int c1 = pad + (bw + gap);
    int c3 = pad + (bw + gap) * 3;

    wchar_t reason[256];
    g_ui.ready_to_play = check_setup_ready(reason, 256);
    if (g_ui.ready_to_play && !auto_start) {
        ui_set_status(0, 0, L"Ready to Play", L"");
    } else {
        ui_set_status(0, 0, L"Halo 3: ODST Setup", reason[0] ? reason : L"Preparing Halo 3: ODST data...");
    }

    // Only these: Play Halo 3: ODST, Import 360 Profile and Import 360 Content, with the media pickers while ODST is not set up yet
    // (update_button_states places and shows them)
    g_ui.btn_play    = make_button(hwnd, hInst, IDC_BTN_PLAY,    L"Play ODST",       c0, y1, bw, bh);
    g_ui.btn_iso     = make_button(hwnd, hInst, IDC_BTN_ISO,     L"ODST Disc",       c0, y1, bw, bh);
    g_ui.btn_folder  = make_button(hwnd, hInst, IDC_BTN_FOLDER,  L"Disc Folder...",  c1, y1, bw, bh);
    g_ui.btn_import  = make_button(hwnd, hInst, IDC_BTN_IMPORT,  L"Import 360 Profile", c1, y1, bw, bh);
    g_ui.btn_import_maps = make_button(hwnd, hInst, IDC_BTN_IMPORT_MAPS, L"Import 360 Content",
                                       c1, y1, bw, bh);
    g_ui.btn_cancel  = make_button(hwnd, hInst, IDC_BTN_CANCEL,  L"Cancel",          c3, y1, bw, bh);

    update_button_states();
    g_nav = NAV_BUTTONS;
    g_nav_button = NULL;
    nav_validate(); // Play ODST selected, else the first button
    nav_pad_init();
    SetTimer(hwnd, 7, 33, NULL);

    ShowWindow(hwnd, SW_SHOW);
    UpdateWindow(hwnd);

    if (auto_start) {
        start_setup_worker();
    }

    MSG m;
    while (GetMessageW(&m, NULL, 0, 0) > 0) {
        if (m.message == WM_KEYDOWN) {
            // the keys as a controller's: the arrows move the selection (left / right type in the gamertag's field),
            // Enter and Space choose, Escape closes (or leaves the field)
            HWND focus = GetFocus();
            const int in_name = focus == g_ui.edit_profile;
            const int in_edit = in_name;
            int used = 1;
            if (g_nav_pad) { g_nav_pad = 0; InvalidateRect(hwnd, NULL, FALSE); }
            switch (m.wParam) {
            case VK_UP: nav_move(-1); break;
            case VK_DOWN: nav_move(1); break;
            case VK_LEFT: case VK_RIGHT:
                if (in_edit) used = 0;
                else nav_step(m.wParam == VK_LEFT ? -1 : 1);
                break;
            case VK_RETURN:
                if (in_name && !g_ui.busy && g_ui.ready_to_play)
                    SendMessageW(hwnd, WM_COMMAND, MAKEWPARAM(IDC_BTN_PLAY, 0), 0);
                else if (in_edit)
                    SetFocus(hwnd);
                else
                    nav_choose();
                break;
            case VK_SPACE:
                if (in_edit) used = 0;
                else nav_choose();
                break;
            case VK_ESCAPE:
                if (in_edit) SetFocus(hwnd);
                else PostMessageW(hwnd, WM_CLOSE, 0, 0);
                break;
            default: used = 0; break;
            }
            if (used) continue;
        }
        TranslateMessage(&m);
        DispatchMessageW(&m);
    }

    if (g_ui.worker_thread) {
        WaitForSingleObject(g_ui.worker_thread, INFINITE);
        CloseHandle(g_ui.worker_thread);
    }
    DeleteObject(g_ui.brush_input);
    DeleteObject(g_ui.font_title);
    DeleteObject(g_ui.font_sub);
    DeleteObject(g_ui.font_bold);
    DeleteObject(g_ui.font_body);
    DeleteObject(g_ui.font_small);
    DeleteObject(g_ui.font_key);
    if (has_private_font) RemoveFontResourceExW(font_path, FR_PRIVATE, NULL);
    if (g_ui.icon_big) DestroyIcon(g_ui.icon_big);
    if (g_ui.icon_small) DestroyIcon(g_ui.icon_small);
    CoUninitialize();
    return g_ui.launch_after_ui;
}

// ---- the startup video: bin\media\startup.mp4, played fullscreen before the game starts ----
// Media Foundation's player (mfplay.dll, loaded at run time so a Windows without Media Foundation still starts the
// game). Any key, click or controller button skips it; a file that cannot be played is skipped silently.
typedef HRESULT(WINAPI *mfp_create_fn)(LPCWSTR, BOOL, MFP_CREATION_OPTIONS, IMFPMediaPlayerCallback *, HWND,
    IMFPMediaPlayer **);
typedef DWORD(WINAPI *xinput_get_state_fn)(DWORD, void *);

typedef struct {
    IMFPMediaPlayerCallback iface;
    volatile LONG done;
} startup_video_callback;

static HRESULT STDMETHODCALLTYPE svc_query_interface(IMFPMediaPlayerCallback *self, REFIID iid, void **out)
{
    (void)iid;
    *out = self; // only the player asks, for IUnknown or IMFPMediaPlayerCallback
    return S_OK;
}
static ULONG STDMETHODCALLTYPE svc_add_ref(IMFPMediaPlayerCallback *self) { (void)self; return 2; }
static ULONG STDMETHODCALLTYPE svc_release(IMFPMediaPlayerCallback *self) { (void)self; return 1; }
static void STDMETHODCALLTYPE svc_on_event(IMFPMediaPlayerCallback *self, MFP_EVENT_HEADER *event)
{
    startup_video_callback *callback = (startup_video_callback *)self;
    if (event->eEventType == MFP_EVENT_TYPE_PLAYBACK_ENDED || event->eEventType == MFP_EVENT_TYPE_ERROR ||
        FAILED(event->hrEvent))
        InterlockedExchange(&callback->done, 1);
}
static IMFPMediaPlayerCallbackVtbl g_startup_video_vtbl = {
    svc_query_interface, svc_add_ref, svc_release, svc_on_event,
};

static IMFPMediaPlayer *g_startup_video_player;
static volatile LONG g_startup_video_skip;

static LRESULT CALLBACK startup_video_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(hwnd, &ps);
        if (g_startup_video_player)
            IMFPMediaPlayer_UpdateVideo(g_startup_video_player);
        else
            FillRect(dc, &ps.rcPaint, (HBRUSH)GetStockObject(BLACK_BRUSH));
        EndPaint(hwnd, &ps);
        return 0;
    }
    case WM_KEYDOWN: case WM_SYSKEYDOWN: case WM_LBUTTONDOWN: case WM_RBUTTONDOWN: case WM_MBUTTONDOWN:
        InterlockedExchange(&g_startup_video_skip, 1);
        return 0;
    case WM_SETCURSOR:
        SetCursor(NULL);
        return TRUE;
    case WM_ERASEBKGND:
        return 1;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

static void play_startup_video(void)
{
    wchar_t path[PATH_CAP];
    if (!join_path(path, PATH_CAP, g_cfg.bin_dir, L"media\\startup.mp4") || !file_exists(path))
        return;
    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED); // Media Foundation's player needs COM (S_FALSE when it is up)
    HMODULE mfplay = LoadLibraryW(L"mfplay.dll");
    mfp_create_fn create = mfplay ? (mfp_create_fn)(void *)GetProcAddress(mfplay, "MFPCreateMediaPlayer") : NULL;
    if (!create)
        return;
    HMODULE xinput = LoadLibraryW(L"xinput1_4.dll");
    if (!xinput)
        xinput = LoadLibraryW(L"xinput9_1_0.dll");
    xinput_get_state_fn get_state = xinput ? (xinput_get_state_fn)(void *)GetProcAddress(xinput, "XInputGetState") : NULL;

    WNDCLASSW wc;
    memset(&wc, 0, sizeof(wc));
    wc.lpfnWndProc = startup_video_proc;
    wc.hInstance = GetModuleHandleW(NULL);
    wc.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH);
    wc.lpszClassName = L"Halo3ODSTStartupVideo";
    RegisterClassW(&wc);
    // the monitor the launcher is on (else the primary)
    MONITORINFO mi;
    mi.cbSize = sizeof(mi);
    HMONITOR monitor = MonitorFromWindow(GetForegroundWindow(), MONITOR_DEFAULTTOPRIMARY);
    if (!GetMonitorInfoW(monitor, &mi))
        SetRect(&mi.rcMonitor, 0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN));
    HWND hwnd = CreateWindowExW(WS_EX_TOPMOST, wc.lpszClassName, L"Halo 3: ODST", WS_POPUP | WS_VISIBLE, mi.rcMonitor.left,
        mi.rcMonitor.top, mi.rcMonitor.right - mi.rcMonitor.left, mi.rcMonitor.bottom - mi.rcMonitor.top, NULL, NULL,
        wc.hInstance, NULL);
    if (!hwnd)
        return;
    SetForegroundWindow(hwnd);
    ShowCursor(FALSE);

    startup_video_callback callback;
    callback.iface.lpVtbl = &g_startup_video_vtbl;
    callback.done = 0;
    g_startup_video_skip = 0;
    if (SUCCEEDED(create(path, TRUE, 0, &callback.iface, hwnd, &g_startup_video_player)) && g_startup_video_player) {
        IMFPMediaPlayer_SetAspectRatioMode(g_startup_video_player, 1 /* MFVideoARMode_PreservePicture */);
        const DWORD started = GetTickCount();
        WORD held = 0xffff; // buttons already down when it starts do not skip it
        while (!callback.done && !g_startup_video_skip && GetTickCount() - started < 60000) {
            MsgWaitForMultipleObjects(0, NULL, FALSE, 16, QS_ALLINPUT);
            MSG msg;
            while (PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE)) {
                TranslateMessage(&msg);
                DispatchMessageW(&msg);
            }
            if (get_state) {
                WORD down = 0;
                for (DWORD pad = 0; pad < 4; pad++) {
                    BYTE state[16]; // XINPUT_STATE: dwPacketNumber, then wButtons
                    if (get_state(pad, state) == ERROR_SUCCESS)
                        down |= (WORD)(state[4] | state[5] << 8);
                }
                if (down & ~held & 0xf030) // A B X Y, Start, Back
                    g_startup_video_skip = 1;
                held = down;
            }
        }
        IMFPMediaPlayer_Stop(g_startup_video_player);
        IMFPMediaPlayer_Shutdown(g_startup_video_player);
        IMFPMediaPlayer_Release(g_startup_video_player);
        g_startup_video_player = NULL;
    }
    ShowCursor(TRUE);
    DestroyWindow(hwnd);
    MSG msg;
    while (PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE))
        DispatchMessageW(&msg);
}

// The game's environment (bin\\halo3-odst.exe reads it, port/sdk/runtime/port_config.c): the data folder, its profiles
// and halo3_odst.ini, the disc, the shader pack, the console's startup movie and the profile to sign in as
static void set_game_environment(void) {
    SetEnvironmentVariableW(L"ODST_DATA", g_cfg.data_dir);
    SetEnvironmentVariableW(L"ODST_PROFILES", g_cfg.profiles_dir);
    SetEnvironmentVariableW(L"ODST_SAVEGAME", g_cfg.save_dir);
    SetEnvironmentVariableW(L"ODST_DISC", g_cfg.disc_path);
    SetEnvironmentVariableW(L"ODST_SHADER_PACK", g_cfg.custom_shader_pack ? g_cfg.shader_pack : NULL);
    // the console's startup animation, which the game plays at the head of its opening movie (bin\\media\\startup.mpg:
    // port/sdk/bink/bink_mpeg.h); without it, the older bin\\media\\startup.mp4 plays in its own window first
    wchar_t startup_movie[PATH_CAP];
    const int in_game_startup = join_path(startup_movie, PATH_CAP, g_cfg.bin_dir, L"media\\startup.mpg") &&
                                file_exists(startup_movie);
    SetEnvironmentVariableW(L"ODST_STARTUP_MOVIE", in_game_startup ? startup_movie : NULL);
    wchar_t wprof[64] = {0};
    MultiByteToWideChar(CP_UTF8, 0, g_cfg.profile_name, -1, wprof, 63);
    SetEnvironmentVariableW(L"ODST_PROFILE_NAME", NULL);
    SetEnvironmentVariableW(L"ODST_STARTUP_PROFILE", wprof); // made by the game if it is new (port/sdk/xam/profiles.c)
    if (g_cfg.profile_name[0] && !gamertag_ieq(g_cfg.profile_name, "Player 1")) {
        SetEnvironmentVariableW(L"ODST_GAMERTAG", wprof);
    } else if (!g_cfg.profile_from_cli) {
        SetEnvironmentVariableW(L"ODST_GAMERTAG", NULL);
    }
    wchar_t tmp[64];
    if (GetEnvironmentVariableW(L"ODST_VULKAN", tmp, 64) == 0)
        SetEnvironmentVariableW(L"ODST_VULKAN", L"1");
    if (GetEnvironmentVariableW(L"PORT_STUB_CONTINUE", tmp, 64) == 0)
        SetEnvironmentVariableW(L"PORT_STUB_CONTINUE", L"1");
}

// The game's pipeline prewarm (ODST_PREWARM_ONLY=1: port/sdk/runtime/desktop_prewarm.c builds this device's Vulkan
// pipelines into its cache, reporting "PREWARM <done> <total>", and exits) before each start, as Aaron's launcher does

static void run_prewarm(void) {
    wchar_t exe[PATH_CAP], error[128] = {0};
    if (g_prewarm_done || !join_path(exe, PATH_CAP, g_cfg.bin_dir, L"halo3-odst.exe") || !file_exists(exe)) return;
    set_game_environment();
    if (SetEnvironmentVariableW(L"ODST_PREWARM_ONLY", L"1")) {
        const wchar_t *argv[] = { exe, NULL };
        run_tool_with_progress(argv, NULL, 0, 100, L"Optimizing Shaders", error, 128);
        SetEnvironmentVariableW(L"ODST_PREWARM_ONLY", NULL);
    }
    g_prewarm_done = 1;
}

static DWORD WINAPI prewarm_worker_proc(LPVOID param) {
    (void)param;
    run_prewarm();
    if (g_ui.hwnd) PostMessageW(g_ui.hwnd, WM_APP_DONE, 2, 0);
    return 0;
}

// Play: the prewarm in the window (its progress shown), then the window closes and the game starts
static void start_prewarm_then_play(HWND hwnd) {
    g_ui.launch_after_ui = 1;
    if (g_ui.busy) return;
    InterlockedExchange(&g_ui.cancel_requested, 0);
    g_ui.publishing = 0;
    g_ui.busy = 1;
    g_ui.prewarming = 1;
    ui_set_status(0, 0, L"Optimizing Shaders", L"Preparing graphics for this device...");
    update_button_states();
    g_ui.worker_thread = CreateThread(NULL, 0, prewarm_worker_proc, NULL, 0, NULL);
    if (!g_ui.worker_thread) {
        g_ui.busy = g_ui.prewarming = 0;
        close_launcher_window(hwnd);
    }
}

// Road to Recon (port/sdk/online/xlive_offline.cpp): the game writes the Vidmaster achievements a profile has unlocked
// to Halo 3's savegame folder, which Halo 3's launcher notes (HKCU\Software\Halo 3 PC\SaveFolder; DataFolder, its data
// folder, for a Halo 3 build from before the savegame folder) as it starts Halo 3: passed on as ODST_HALO3_SAVEGAME and
// ODST_HALO3_DATA, unless set already.
static void pass_halo3_data_folder(void) {
    static const struct { const wchar_t *value, *variable; } k_notes[] = {
        { L"SaveFolder", L"ODST_HALO3_SAVEGAME" },
        { L"DataFolder", L"ODST_HALO3_DATA" },
    };
    for (int i = 0; i < 2; i++) {
        if (GetEnvironmentVariableW(k_notes[i].variable, NULL, 0) != 0)
            continue;
        wchar_t folder[PATH_CAP];
        DWORD size = sizeof(folder);
        if (RegGetValueW(HKEY_CURRENT_USER, L"Software\\Halo 3 PC", k_notes[i].value, RRF_RT_REG_SZ, NULL, folder,
                         &size) == ERROR_SUCCESS && dir_exists(folder))
            SetEnvironmentVariableW(k_notes[i].variable, folder);
    }
}

static int launch_game(void) {
    ensure_dir_recursive(g_cfg.data_dir);
    ensure_dir_recursive(g_cfg.profiles_dir);
    pass_halo3_data_folder();

    wchar_t game_exe[PATH_CAP];
    join_path(game_exe, PATH_CAP, g_cfg.bin_dir, L"halo3-odst.exe");
    if (!file_exists(game_exe)) {
        MessageBoxW(NULL, L"bin\\halo3-odst.exe was not found next to Halo3ODST.exe.", L"Halo 3: ODST - Missing Binary",
                    MB_ICONERROR);
        return 1;
    }
    run_prewarm(); // (done already when Play was chosen in the window)
    set_game_environment();
    // the console's own startup first, then the game's: in the game when it has bin\\media\\startup.mpg
    wchar_t startup_movie[PATH_CAP];
    if (GetEnvironmentVariableW(L"ODST_STARTUP_MOVIE", startup_movie, PATH_CAP) == 0)
        play_startup_video();

    wchar_t cmd[CMD_CAP];
    const wchar_t *argv[] = { game_exe, NULL };
    if (!build_command_line(cmd, CMD_CAP, argv)) return 1;

    STARTUPINFOW si;
    ZeroMemory(&si, sizeof(si));
    si.cb = sizeof(si);
    HANDLE log_file = INVALID_HANDLE_VALUE;
    DWORD flags = 0;

    wchar_t log_path[PATH_CAP];
    log_path[0] = 0;

    if (!g_cfg.headless) {
        join_path(log_path, PATH_CAP, g_cfg.data_dir, L"halo3-odst.log");
        // Preserve the previous session's log before truncating so a relaunch never wipes a crash trace.
        if (file_exists(log_path)) {
            wchar_t prev_path[PATH_CAP];
            if (join_path(prev_path, PATH_CAP, g_cfg.data_dir, L"halo3-odst.prev.log"))
                MoveFileExW(log_path, prev_path, MOVEFILE_REPLACE_EXISTING);
        }
        SECURITY_ATTRIBUTES sa = { sizeof(sa), NULL, TRUE };
        log_file = CreateFileW(log_path, GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, &sa,
                               CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
        if (log_file != INVALID_HANDLE_VALUE) {
            // No STARTF_USESHOWWINDOW: Windows would apply its wShowWindow to the game's first ShowWindow call
            // and hide the game window. CREATE_NO_WINDOW alone keeps a console from appearing.
            si.dwFlags = STARTF_USESTDHANDLES;
            si.hStdOutput = log_file;
            si.hStdError = log_file;
            si.hStdInput = GetStdHandle(STD_INPUT_HANDLE);
        }
        flags = CREATE_NO_WINDOW;
    }

    ULONGLONG t0 = GetTickCount64();
    PROCESS_INFORMATION pi;
    ZeroMemory(&pi, sizeof(pi));
    if (!CreateProcessW(game_exe, cmd, NULL, NULL, (log_file != INVALID_HANDLE_VALUE),
                        flags, NULL, g_cfg.here_dir, &si, &pi)) {
        DWORD err = GetLastError();
        if (log_file != INVALID_HANDLE_VALUE) CloseHandle(log_file);
        wchar_t msg[512];
        format_wide(msg, 512, L"Failed to start Halo 3: ODST (Windows error %lu).", err);
        MessageBoxW(NULL, msg, L"Halo 3: ODST - Launch Failed", MB_ICONERROR);
        return 1;
    }

    WaitForSingleObject(pi.hProcess, INFINITE);
    DWORD exit_code = 0;
    GetExitCodeProcess(pi.hProcess, &exit_code);
    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);
    if (log_file != INVALID_HANDLE_VALUE) CloseHandle(log_file);

    int saved_crash_log = 0;
    if (!g_cfg.headless && exit_code != 0 && log_path[0] && file_exists(log_path)) {
        wchar_t crash_path[PATH_CAP];
        if (join_path(crash_path, PATH_CAP, g_cfg.data_dir, L"halo3-odst-crash.log")) {
            // Do not let a manual Task Manager kill (exit_code == 1) overwrite an existing real crash log.
            int is_real_crash = (exit_code == 6 || exit_code == 8 || (exit_code & 0xC0000000u) == 0xC0000000u);
            if (is_real_crash || !file_exists(crash_path)) {
                if (CopyFileW(log_path, crash_path, FALSE))
                    saved_crash_log = 1;
            }
        }
    }

    ULONGLONG elapsed = GetTickCount64() - t0;
    if (!g_cfg.headless && exit_code != 0 && elapsed < 5000) {
        wchar_t msg[PATH_CAP + 256];
        format_wide(msg, PATH_CAP + 256,
                   L"Halo 3: ODST exited immediately (code %lu).\n\n"
                   L"If this is your first launch, ensure your GPU drivers support Vulkan 1.3.\n\n"
                   L"Log file:\n%ls\\%ls",
                   exit_code, g_cfg.data_dir,
                   saved_crash_log ? L"halo3-odst-crash.log" : L"halo3-odst.log");
        MessageBoxW(NULL, msg, L"Halo 3: ODST - Launch Error", MB_ICONERROR);
    }
    return (int)exit_code;
}

// "Halo 3 ODST.iso" beside Halo3ODST.exe (else in the data folder): the disc image setup takes on its own when no disc
// is set up yet, so the launcher needs no picking. 1 with its path in `out` when it is there and is ODST's Disc 1.
static int find_named_iso(wchar_t out[PATH_CAP]) {
    const wchar_t *folders[] = { g_cfg.here_dir, g_cfg.data_dir };
    for (size_t i = 0; i < sizeof(folders) / sizeof(folders[0]); ++i) {
        wchar_t path[PATH_CAP];
        if (folders[i][0] && join_path(path, PATH_CAP, folders[i], L"Halo 3 ODST.iso") && file_exists(path) &&
            validate_odst_iso(path, NULL, 0)) {
            wcscpy(out, path);
            return 1;
        }
    }
    return 0;
}

static int init_defaults(void) {
    ZeroMemory(&g_cfg, sizeof(g_cfg));
    wchar_t self[PATH_CAP];
    DWORD len = GetModuleFileNameW(NULL, self, PATH_CAP);
    if (!len || len >= PATH_CAP) return 0;
    parent_dir(self, g_cfg.here_dir, PATH_CAP);
    if (!join_path(g_cfg.bin_dir, PATH_CAP, g_cfg.here_dir, L"bin")) return 0;

    wchar_t f[PATH_CAP];
    join_path(f, PATH_CAP, g_cfg.here_dir, L"VERSION");
    read_small_text_file(f, g_cfg.local_version, 128);
    if (!g_cfg.local_version[0]) wcscpy(g_cfg.local_version, L"unknown");

    join_path(f, PATH_CAP, g_cfg.here_dir, L"SHADER_ABI");
    read_small_text_file(f, g_cfg.shader_abi, 64);

    // always portable: data and halo3_odst.ini in .\data, the save data (profiles, saved games) in .\savegame, next to
    // Halo3ODST.exe (ODST_DATA, ODST_SAVEGAME, ODST_PROFILES and ODST_CONFIG still override)
    g_cfg.portable_mode = 1;

    len = GetEnvironmentVariableW(L"ODST_DATA", g_cfg.data_dir, PATH_CAP);
    if (len >= PATH_CAP) return 0;
    if (!len && !join_path(g_cfg.data_dir, PATH_CAP, g_cfg.here_dir, L"data"))
        return 0;
    len = GetEnvironmentVariableW(L"ODST_PROFILES", g_cfg.profiles_dir, PATH_CAP);
    if (len >= PATH_CAP) return 0;
    len = GetEnvironmentVariableW(L"ODST_SAVEGAME", g_cfg.save_dir, PATH_CAP);
    if (len >= PATH_CAP) return 0;
    if (!len && !join_path(g_cfg.save_dir, PATH_CAP, g_cfg.here_dir, L"savegame"))
        return 0;

    if (GetEnvironmentVariableW(L"ODST_DISC", g_cfg.disc_path, PATH_CAP) >= PATH_CAP) return 0;
    len = GetEnvironmentVariableW(L"ODST_SHADER_PACK", g_cfg.shader_pack, PATH_CAP);
    if (len >= PATH_CAP) return 0;
    g_cfg.custom_shader_pack = len != 0;

    wchar_t win_env[16] = {0};
    if (GetEnvironmentVariableW(L"ODST_WINDOW", win_env, 16) > 0 && wcscmp(win_env, L"0") == 0) {
        g_cfg.headless = 1;
    }

    SYSTEM_INFO si;
    GetSystemInfo(&si);
    g_cfg.jobs = (int)(si.dwNumberOfProcessors ? si.dwNumberOfProcessors : 8);
    return 1;
}

static int parse_args(int argc, wchar_t **argv) {
    for (int i = 1; i < argc; ++i) {
        const wchar_t *a = argv[i];
        const wchar_t *v = (i + 1 < argc) ? argv[i + 1] : NULL;
        if (_wcsicmp(a, L"--help") == 0 || _wcsicmp(a, L"-h") == 0) {
            print_help();
            return 100;
        } else if (_wcsicmp(a, L"--version") == 0) {
            print_version();
            return 100;
        } else if (_wcsicmp(a, L"--setup") == 0) {
            g_cfg.force_setup = 1;
        } else if (_wcsicmp(a, L"--iso") == 0 && v) {
            if (!absolute_path(g_cfg.iso_path, v)) goto path_error;
            i++;
        } else if (_wcsicmp(a, L"--disc") == 0 && v) {
            if (!absolute_path(g_cfg.disc_path, v)) goto path_error;
            i++;
        } else if (_wcsicmp(a, L"--data") == 0 && v) {
            if (!absolute_path(g_cfg.data_dir, v)) goto path_error;
            i++;
#ifndef ODST_RELEASE_BUILD
        } else if (_wcsicmp(a, L"--shader-pack") == 0 && v) {
            if (!absolute_path(g_cfg.shader_pack, v)) goto path_error;
            g_cfg.custom_shader_pack = 1;
            i++;
#endif
        } else if (_wcsicmp(a, L"--dlc") == 0 && v) {
            if (!SetEnvironmentVariableW(L"ODST_DLC", v)) goto path_error;
            i++;
        } else if (_wcsicmp(a, L"--config") == 0 && v) {
            if (!SetEnvironmentVariableW(L"ODST_CONFIG", v)) goto path_error;
            i++;
        } else if (_wcsicmp(a, L"--res") == 0 && v) { SetEnvironmentVariableW(L"ODST_RES", v); i++;
        } else if (_wcsicmp(a, L"--window-mode") == 0 && v) { SetEnvironmentVariableW(L"ODST_WINDOW_MODE", v); i++;
        } else if (_wcsicmp(a, L"--renderer") == 0 && v) { SetEnvironmentVariableW(L"ODST_RENDERER", v); i++;
#ifndef ODST_RELEASE_BUILD
        } else if (_wcsicmp(a, L"--scale") == 0 && v) { SetEnvironmentVariableW(L"ODST_RES_SCALE", v); i++;
#endif
        } else if (_wcsicmp(a, L"--fps") == 0 && v) { SetEnvironmentVariableW(L"ODST_FPS", v); i++;
#ifndef ODST_RELEASE_BUILD
        } else if (_wcsicmp(a, L"--interpolate") == 0 && v) { SetEnvironmentVariableW(L"ODST_INTERPOLATE", v); i++;
        } else if (_wcsicmp(a, L"--no-interpolate") == 0) { SetEnvironmentVariableW(L"ODST_INTERPOLATE", L"0");
#endif
        } else if (_wcsicmp(a, L"--vsync") == 0 && v) { SetEnvironmentVariableW(L"ODST_VSYNC", v); i++;
#ifndef ODST_RELEASE_BUILD
        } else if (_wcsicmp(a, L"--gamma") == 0 && v) { SetEnvironmentVariableW(L"ODST_DISPLAY_GAMMA", v); i++;
        } else if (_wcsicmp(a, L"--gpu") == 0 && v) { SetEnvironmentVariableW(L"ODST_VULKAN_DEVICE", v); i++;
#endif
        } else if (_wcsicmp(a, L"--hd-text") == 0 && v) {
#ifndef ODST_RELEASE_BUILD
            if (_wcsicmp(v, L"sdf") == 0) {
                SetEnvironmentVariableW(L"ODST_GUIDE_HD_TEXT", L"sdf");
            } else
#endif
            {
                SetEnvironmentVariableW(L"ODST_HD_TEXT", v);
                SetEnvironmentVariableW(L"ODST_GUIDE_HD_TEXT", v);
            }
            i++;
#ifndef ODST_RELEASE_BUILD
        } else if (_wcsicmp(a, L"--raw-mouse") == 0) { SetEnvironmentVariableW(L"ODST_RAW_MOUSE", L"1");
        } else if (_wcsicmp(a, L"--mouse-capture") == 0) { SetEnvironmentVariableW(L"ODST_MOUSE_CAPTURE", L"1");
#endif
        } else if (_wcsicmp(a, L"--mouse-sens") == 0 && v) { SetEnvironmentVariableW(L"ODST_MOUSE_SENS", v); i++;
#ifndef ODST_RELEASE_BUILD
        } else if (_wcsicmp(a, L"--players") == 0 && v) { SetEnvironmentVariableW(L"ODST_LOCAL_PLAYERS", v); i++;
        } else if (_wcsicmp(a, L"--guests") == 0 && v) { SetEnvironmentVariableW(L"ODST_LOCAL_GUESTS", v); i++;
        } else if (_wcsicmp(a, L"--coop-4p") == 0) { SetEnvironmentVariableW(L"ODST_COOP_4P", L"1");
#endif
        } else if ((_wcsicmp(a, L"--gamertag") == 0 || _wcsicmp(a, L"--profile") == 0) && v) {
            SetEnvironmentVariableW(L"ODST_PROFILE_NAME", v);
            SetEnvironmentVariableW(L"ODST_GAMERTAG", v);
            WideCharToMultiByte(CP_UTF8, 0, v, -1, g_cfg.profile_name, sizeof(g_cfg.profile_name), NULL, NULL);
            g_cfg.profile_from_cli = 1;
            i++;
#ifndef ODST_RELEASE_BUILD
        } else if (_wcsicmp(a, L"--guide") == 0 && v) { SetEnvironmentVariableW(L"ODST_GUIDE", v); i++;
        } else if (_wcsicmp(a, L"--guide-render") == 0 && v) { SetEnvironmentVariableW(L"ODST_GUIDE_RENDER", v); i++;
        } else if (_wcsicmp(a, L"--audio-backend") == 0 && v) { SetEnvironmentVariableW(L"ODST_AUDIO_BACKEND", v); i++;
        } else if (_wcsicmp(a, L"--audio-channels") == 0 && v) { SetEnvironmentVariableW(L"ODST_AUDIO_CHANNELS", v); i++;
        } else if (_wcsicmp(a, L"--no-audio") == 0) { SetEnvironmentVariableW(L"ODST_NO_AUDIO", L"1");
#endif
        } else if (_wcsicmp(a, L"--voice") == 0) { SetEnvironmentVariableW(L"ODST_VOICE", L"1");
        } else if (_wcsicmp(a, L"--no-voice") == 0) { SetEnvironmentVariableW(L"ODST_VOICE", L"0");
#ifndef ODST_RELEASE_BUILD
        } else if (_wcsicmp(a, L"--lan") == 0) { SetEnvironmentVariableW(L"ODST_LAN", L"1");
        } else if (_wcsicmp(a, L"--lan-port") == 0 && v) { SetEnvironmentVariableW(L"ODST_LAN_PORT", v); i++;
        } else if (_wcsicmp(a, L"--lan-addr") == 0 && v) { SetEnvironmentVariableW(L"ODST_LAN_ADDRESS", v); i++;
        } else if (_wcsicmp(a, L"--lan-slots") == 0 && v) { SetEnvironmentVariableW(L"ODST_LAN_SLOTS", v); i++;
        } else if (_wcsicmp(a, L"--lan-peer") == 0 && v) { SetEnvironmentVariableW(L"ODST_LAN_PEER", v); i++;
#endif
#ifndef ODST_RELEASE_BUILD
        } else if (_wcsicmp(a, L"--map") == 0 && v) { SetEnvironmentVariableW(L"ODST_PROBE_MAP", v); i++;
        } else if (_wcsicmp(a, L"--frame-stats") == 0 && v) { SetEnvironmentVariableW(L"ODST_FRAME_STATS", v); i++;
#endif
        } else if (_wcsicmp(a, L"--reextract") == 0) { g_cfg.reextract = 1;
        } else if (_wcsicmp(a, L"--rebuild-shaders") == 0) { g_cfg.rebuild_shaders = 1;
        } else if ((_wcsicmp(a, L"-j") == 0 || _wcsicmp(a, L"--jobs") == 0) && v) {
            int j = _wtoi(v);
            if (j > 0) g_cfg.jobs = j;
            i++;
        } else if (a[0] != L'-') {
            if (dir_exists(a)) {
                if (!absolute_path(g_cfg.disc_path, a))
                    goto path_error;
            } else if (file_exists(a)) {
                if (!absolute_path(g_cfg.iso_path, a))
                    goto path_error;
            } else {
                wchar_t msg[PATH_CAP + 64];
                format_wide(msg, PATH_CAP + 64, L"Path not found:\n%ls", a);
                MessageBoxW(NULL, msg, L"Halo 3: ODST - Path Not Found", MB_ICONERROR);
                return 1;
            }
        }
    }

    if (!absolute_path(g_cfg.data_dir, g_cfg.data_dir) ||
        (g_cfg.disc_path[0] && !absolute_path(g_cfg.disc_path, g_cfg.disc_path)))
        goto path_error;
    if (!absolute_path(g_cfg.save_dir, g_cfg.save_dir))
        goto path_error;
    // the save data in savegame beside data (profiles, and their content packages: saved games, films, screenshots,
    // variants); that of an earlier build moved from data once. What cannot be moved is used where it is.
    if (!g_cfg.profiles_dir[0]) {
        const wchar_t *base = move_save_folder(L"profiles") ? g_cfg.save_dir : g_cfg.data_dir;
        if (!join_path(g_cfg.profiles_dir, PATH_CAP, base, L"profiles"))
            goto path_error;
    }
    if (!move_save_folder(L"content"))
        wcscpy(g_cfg.save_dir, g_cfg.data_dir);
    if (!game_path_supported(g_cfg.save_dir, 64))
        goto game_path_error;
    if (!absolute_path(g_cfg.profiles_dir, g_cfg.profiles_dir) || !game_path_supported(g_cfg.profiles_dir, 64))
        goto game_path_error;
    if (!game_path_supported(g_cfg.data_dir, sizeof("\\shaders\\odst_shaders.abi6.pack") - 1))
        goto game_path_error;
    if (g_cfg.custom_shader_pack) {
        if (!absolute_path(g_cfg.shader_pack, g_cfg.shader_pack)) goto path_error;
        if (!game_path_supported(g_cfg.shader_pack, 0)) goto game_path_error;
    } else if (!join_path(g_cfg.shader_pack, PATH_CAP, g_cfg.data_dir, L"shaders\\odst_shaders.pack")) {
        goto path_error;
    }
    if (g_cfg.portable_mode && GetEnvironmentVariableW(L"ODST_CONFIG", NULL, 0) == 0) {
        wchar_t portable_cfg[PATH_CAP];
        if (!join_path(portable_cfg, PATH_CAP, g_cfg.data_dir, L"halo3_odst.ini") ||
            !SetEnvironmentVariableW(L"ODST_CONFIG", portable_cfg))
            goto path_error;
    }
    const wchar_t *relative_vars[] = { L"ODST_DLC", L"ODST_CONFIG" };
    for (size_t i = 0; i < sizeof(relative_vars) / sizeof(relative_vars[0]); ++i) {
        wchar_t path[PATH_CAP];
        DWORD len = GetEnvironmentVariableW(relative_vars[i], path, PATH_CAP);
        if (len >= PATH_CAP) goto path_error;
        if (len && !(i == 1 && wcscmp(path, L"0") == 0) &&
            (!absolute_path(path, path) || !SetEnvironmentVariableW(relative_vars[i], path)))
            goto path_error;
    }
    return 0;

path_error:
    MessageBoxW(NULL, L"An ODST path could not be resolved within the launcher’s path limit.",
                L"Halo 3: ODST - Path Error", MB_ICONERROR);
    return 1;

game_path_error:
    MessageBoxW(NULL, L"The game data or shader pack path is too long or uses characters outside the Windows system code page.",
                L"Halo 3: ODST - Path Error", MB_ICONERROR);
    return 1;
}

int WINAPI WinMain(HINSTANCE hInst, HINSTANCE hPrev, LPSTR lpCmdLine, int nCmdShow) {
    (void)hPrev; (void)lpCmdLine; (void)nCmdShow;

    if (!init_defaults()) {
        MessageBoxW(NULL, L"The installation path or an ODST environment path is too long.",
                    L"Halo 3: ODST - Path Error", MB_ICONERROR);
        return 1;
    }

    int argc = 0;
    LPWSTR *argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    int pr = parse_args(argc, argv);
    if (argv) LocalFree(argv);
    if (pr == 100) return 0;
    if (pr != 0) return pr;

    load_launcher_prefs();
    // The setup and prewarm workers report through g_ui.lock on every path: the window's, the headless one and
    // "Skip launcher"'s (which opens no window but still runs the prewarm). It lives as long as the process.
    InitializeCriticalSection(&g_ui.lock);

    // Hold Shift on launch to reopen launcher even when "Skip launcher" is checked
    if (!g_cfg.headless && (GetAsyncKeyState(VK_SHIFT) & 0x8000) != 0) {
        g_cfg.force_setup = 1;
    }


    int ready = check_setup_ready(NULL, 0);
    // no disc set up yet: "Halo 3 ODST.iso" beside the launcher is taken as the disc image
    if (!ready && !g_cfg.iso_path[0] && !select_setup_disc() && find_named_iso(g_cfg.iso_path)) {
        g_cfg.disc_path[0] = 0;
        g_cfg.reextract = 1;
    }

    if (g_cfg.headless) {
        if (!ready) {
            DWORD rc = setup_worker_proc(NULL);
            if (rc != 0) return (int)rc;
        }
        return launch_game();
    }

    if (!ready || g_cfg.force_setup || !g_cfg.skip_launcher) {
        // Auto-start setup if we already have an ISO or valid disc
        int auto_start = 0;
        if (!ready) auto_start = g_cfg.iso_path[0] || select_setup_disc();
        if (!run_setup_gui(hInst, auto_start)) {
            return 0;
        }
        if (!check_setup_ready(NULL, 0)) {
            return 1;
        }
    }

    return launch_game();
}
