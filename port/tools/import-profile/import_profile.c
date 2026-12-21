// port/tools/import-profile: imports an Xbox 360 profile's Halo 3: ODST progress into the port's profile folder.
// (The Halo 3 port's tool, for ODST's title and its profile layout.)
//
// A console keeps a profile as an STFS package (content type 0x00010000, FFFE07D1\00010000\<XUID> on its drive)
// whose files are XDBF databases (GPDs), one per title played. ODST's (4D530877.gpd) holds what the game kept:
//   - setting 0x63E83FFF (XPROFILE_TITLE_SPECIFIC1): the retail game's 0x390-byte version 23 block. The port reads
//     the 0x130-byte s_storage_block_version15 (src/interfacelibxbox/c_player_profile_storage.cpp, Halo 3's layout)
//     plus a sidecar, odst-campaign.bin (s_odst_campaign_sidecar there and in src/blamlibxbox/game.cpp), so version 23
//     is split between the two (convert_version23): version 23 is version 15 with the insertion completion widened
//     to nine bits a map, five-character service tags, and ODST's personal bests and Resume Campaign record after
//     it. The console wrote it big-endian; the port's game reads it in host order, so each field is swapped by its
//     size (k_block_fields below);
//   - its achievements: each earned one's id, flags and when (FILETIME).
// The port keeps a local profile in its profile folder (ODST_PROFILES: the launcher's savegame\profiles) as
// <XUID>/profile.txt (its offline XUID, derived from the gamertag, and the gamertag: port/sdk/xam/profiles.c), a line
// of catalog.txt (the mirror older builds read), and two files under <XUID>/4D530877/ (port/sdk/online/
// xlive_offline.cpp): profile_settings.bin ("H3PS") and achievements.bin ("H3AC"), plus <XUID>/odst-campaign.bin
// (insertion points, Resume Campaign, personal bests) and <XUID>/odst-progression.bin (the audio logs found and heard).
// This tool writes all six.
//
// Usage: import-profile <profile package | folder holding one> [profile folder] [--gamertag NAME] [--force]
//
// Built with IMPORT_PROFILE_EMBED it is the launcher's (Halo3ODST.exe's) Import 360 Profile button, which asks for the
// profile's folder (a copied Content\<XUID> folder, or any folder holding the profile package), imports it into the
// profile folder and says what it did (import_profile_embedded).
#define _FILE_OFFSET_BITS 64
#include <errno.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "../../sdk/kernel/stfs.h"

#ifdef _WIN32
#include <direct.h>
#include <io.h>
#define PATH_SEP '\\'
#define fseek64 _fseeki64
#define ftell64 _ftelli64
#define mkdir_one(p) _mkdir(p)
#define stat64_t struct __stat64
#define stat64_fn _stat64
#ifdef IMPORT_PROFILE_GUI
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shlobj.h>
#else
__declspec(dllimport) unsigned long __stdcall GetModuleFileNameA(void *module, char *filename, unsigned long size);
__declspec(dllimport) int __stdcall MoveFileExA(const char *from, const char *to, unsigned long flags);
#endif
static int str_ieq(const char *a, const char *b) { return _stricmp(a, b) == 0; }
#else
#include <dirent.h>
#include <strings.h>
#include <unistd.h>
#define PATH_SEP '/'
#define fseek64 fseeko
#define ftell64 ftello
#define mkdir_one(p) mkdir((p), 0755)
#define stat64_t struct stat
#define stat64_fn stat
static int str_ieq(const char *a, const char *b) { return strcasecmp(a, b) == 0; }
#endif

#define PATH_CAP 1024

// Everything the import says, kept for the caller to print (the tool) or show (the app).
static char g_report[8192];
static size_t g_report_length;

static void report(const char *format, ...)
{
    if (g_report_length >= sizeof(g_report) - 1)
        return;
    va_list args;
    va_start(args, format);
    const int n = vsnprintf(g_report + g_report_length, sizeof(g_report) - g_report_length, format, args);
    va_end(args);
    if (n > 0)
        g_report_length += (size_t)n < sizeof(g_report) - g_report_length ? (size_t)n : sizeof(g_report) - 1 - g_report_length;
}

#define IMPORT_OK 0
#define IMPORT_FAILED 1
#define IMPORT_EXISTS 2 // the profile already has progress: --force replaces it
#define IMPORT_HELP 100
#define ODST_TITLE_ID 0x4D530877u
#define ODST_TITLE_TEXT "4D530877"
#define PROFILE_CONTENT_TYPE 0x00010000u
#define GAMERTAG_MAX 15
#define CATALOG_HEADER "H3PROFILES 1\n"
#define CATALOG_CREATED_MAX 60 // PORT_PROFILE_CATALOG_MAX - PORT_PROFILE_BUILTIN (port/sdk/xam/xam_profile.h)
#define ACHIEVEMENTS_MAX 128   // k_achievement_record_capacity (xlive_offline.cpp)

#define SETTING_TITLE_SPECIFIC1 0x63E83FFFu
#define XUSER_DATA_TYPE_BINARY 6
#define BLOCK_SIZE 0x130u
#define BLOCK_VERSION 15u
#define BLOCK23_SIZE 0x390u
#define BLOCK23_VERSION 23u
#define SIDECAR_SIZE 0x228u
#define PROGRESSION_SIZE 0x84u
#define ACHIEVED 0x00020000u
#define ACHIEVED_ONLINE 0x00010000u

// ---- SHA-1, for the STFS reader's hash checks (port/sdk/kernel/stfs.c calls XeCryptSha) ----

typedef struct {
    uint32_t h[5];
    uint64_t length;
    unsigned char block[64];
    unsigned used;
} sha1_state;

static uint32_t rol(uint32_t v, unsigned n) { return v << n | v >> (32 - n); }

static void sha1_block(sha1_state *s, const unsigned char *p)
{
    uint32_t w[80];
    for (int i = 0; i < 16; i++)
        w[i] = (uint32_t)p[4 * i] << 24 | (uint32_t)p[4 * i + 1] << 16 | (uint32_t)p[4 * i + 2] << 8 | p[4 * i + 3];
    for (int i = 16; i < 80; i++)
        w[i] = rol(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);
    uint32_t a = s->h[0], b = s->h[1], c = s->h[2], d = s->h[3], e = s->h[4];
    for (int i = 0; i < 80; i++) {
        uint32_t f, k;
        if (i < 20) { f = (b & c) | (~b & d); k = 0x5A827999u; }
        else if (i < 40) { f = b ^ c ^ d; k = 0x6ED9EBA1u; }
        else if (i < 60) { f = (b & c) | (b & d) | (c & d); k = 0x8F1BBCDCu; }
        else { f = b ^ c ^ d; k = 0xCA62C1D6u; }
        const uint32_t t = rol(a, 5) + f + e + k + w[i];
        e = d; d = c; c = rol(b, 30); b = a; a = t;
    }
    s->h[0] += a; s->h[1] += b; s->h[2] += c; s->h[3] += d; s->h[4] += e;
}

static void sha1_update(sha1_state *s, const void *data, unsigned size)
{
    const unsigned char *p = (const unsigned char *)data;
    s->length += size;
    while (size > 0) {
        unsigned n = 64 - s->used;
        if (n > size) n = size;
        memcpy(s->block + s->used, p, n);
        s->used += n; p += n; size -= n;
        if (s->used == 64) { sha1_block(s, s->block); s->used = 0; }
    }
}

void XeCryptSha(const void *in1, unsigned int size1, const void *in2, unsigned int size2, const void *in3,
    unsigned int size3, unsigned char *out, unsigned int out_size)
{
    sha1_state s = { { 0x67452301u, 0xEFCDAB89u, 0x98BADCFEu, 0x10325476u, 0xC3D2E1F0u }, 0, { 0 }, 0 };
    if (in1) sha1_update(&s, in1, size1);
    if (in2) sha1_update(&s, in2, size2);
    if (in3) sha1_update(&s, in3, size3);
    const uint64_t bits = s.length * 8;
    const unsigned char pad = 0x80, zero = 0;
    sha1_update(&s, &pad, 1);
    while (s.used != 56) sha1_update(&s, &zero, 1);
    unsigned char length[8];
    for (int i = 0; i < 8; i++) length[i] = (unsigned char)(bits >> (56 - 8 * i));
    sha1_update(&s, length, 8);
    unsigned char digest[20];
    for (int i = 0; i < 20; i++) digest[i] = (unsigned char)(s.h[i / 4] >> (24 - 8 * (i % 4)));
    memcpy(out, digest, out_size < 20 ? out_size : 20);
}

// ---- the profile's Account file: its gamertag ----
//
// 404 bytes: a 16-byte HMAC-SHA1 (truncated), then the account (an 8-byte confounder and 380 bytes of
// XAMACCOUNTINFO) RC4-encrypted with HMAC-SHA1(key, that HMAC). The key is the retail consoles' published one; the
// HMAC over the decrypted bytes checks it. The gamertag: 16 UTF-16BE units at byte 8 of the account.

static const unsigned char k_account_key[16] = { 0xE1, 0xBC, 0x15, 0x9C, 0x73, 0xB1, 0xEA, 0xE9,
                                                 0xAB, 0x31, 0x70, 0xF3, 0xAD, 0x47, 0xEB, 0xF3 };

static void hmac_sha1(const unsigned char key[16], const void *data, unsigned size, unsigned char out[20])
{
    unsigned char ipad[64], opad[64], inner[20];
    memset(ipad, 0x36, sizeof(ipad));
    memset(opad, 0x5c, sizeof(opad));
    for (int i = 0; i < 16; i++) { ipad[i] ^= key[i]; opad[i] ^= key[i]; }
    XeCryptSha(ipad, 64, data, size, 0, 0, inner, 20);
    XeCryptSha(opad, 64, inner, 20, 0, 0, out, 20);
}

static void rc4(const unsigned char *key, unsigned key_size, unsigned char *data, unsigned size)
{
    unsigned char S[256];
    for (int i = 0; i < 256; i++) S[i] = (unsigned char)i;
    for (unsigned i = 0, j = 0; i < 256; i++) {
        j = (j + S[i] + key[i % key_size]) & 255;
        const unsigned char t = S[i]; S[i] = S[j]; S[j] = t;
    }
    for (unsigned n = 0, i = 0, j = 0; n < size; n++) {
        i = (i + 1) & 255; j = (j + S[i]) & 255;
        const unsigned char t = S[i]; S[i] = S[j]; S[j] = t;
        data[n] ^= S[(S[i] + S[j]) & 255];
    }
}

// The gamertag (ASCII; '?' for anything else) into `out`; 0 when the file does not check out.
static int account_gamertag(const unsigned char *file, unsigned size, char out[17])
{
    if (size != 404) return 0;
    unsigned char key[20], data[388], check[20];
    hmac_sha1(k_account_key, file, 16, key);
    memcpy(data, file + 16, sizeof(data));
    rc4(key, 16, data, sizeof(data));
    hmac_sha1(k_account_key, data, sizeof(data), check);
    if (memcmp(check, file, 16) != 0) return 0;
    int n = 0;
    for (; n < 16; n++) {
        const unsigned c = (unsigned)data[16 + 2 * n] << 8 | data[16 + 2 * n + 1];
        if (c == 0) break;
        out[n] = c < 0x80 ? (char)c : '?';
    }
    out[n] = 0;
    return n > 0;
}

// ---- small helpers ----

static uint32_t be32(const unsigned char *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }
static uint32_t be16(const unsigned char *p) { return (uint32_t)p[0] << 8 | p[1]; }
static uint64_t be64(const unsigned char *p) { return (uint64_t)be32(p) << 32 | be32(p + 4); }
static void put32(unsigned char *p, uint32_t v) { p[0] = (unsigned char)v; p[1] = (unsigned char)(v >> 8); p[2] = (unsigned char)(v >> 16); p[3] = (unsigned char)(v >> 24); }
static void put16(unsigned char *p, uint32_t v) { p[0] = (unsigned char)v; p[1] = (unsigned char)(v >> 8); }
static void put64(unsigned char *p, uint64_t v) { put32(p, (uint32_t)v); put32(p + 4, (uint32_t)(v >> 32)); }
static void put_be32(unsigned char *p, uint32_t v) { p[0] = (unsigned char)(v >> 24); p[1] = (unsigned char)(v >> 16); p[2] = (unsigned char)(v >> 8); p[3] = (unsigned char)v; }

static uint32_t fnv1a32(const unsigned char *p, size_t n)
{
    uint32_t h = 0x811c9dc5u;
    for (size_t i = 0; i < n; i++) h = (h ^ p[i]) * 0x01000193u;
    return h;
}

static uint64_t gamertag_xuid(const char *gamertag) // port/sdk/xam/profiles.c
{
    uint64_t h = 0xcbf29ce484222325ull;
    for (const char *s = gamertag; *s; s++) h = (h ^ (unsigned char)*s) * 0x100000001b3ull;
    return 0xE000000000000000ull | (h & 0x0000ffffffffffffull) | 2;
}

static int gamertag_valid(const char *g) // port_profile_gamertag_valid
{
    if (!((g[0] >= 'a' && g[0] <= 'z') || (g[0] >= 'A' && g[0] <= 'Z'))) return 0;
    size_t n = 0;
    for (; g[n]; n++) {
        const char c = g[n];
        const int ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9');
        if (n >= GAMERTAG_MAX || !(ok || (c == ' ' && g[n - 1] != ' '))) return 0;
    }
    return g[n - 1] != ' ';
}

static int is_dir(const char *path)
{
    stat64_t st;
    return stat64_fn(path, &st) == 0 && (st.st_mode & S_IFMT) == S_IFDIR;
}

static int is_file(const char *path)
{
    stat64_t st;
    return stat64_fn(path, &st) == 0 && (st.st_mode & S_IFMT) == S_IFREG;
}

static int join(char *out, const char *a, const char *b)
{
    const size_t n = strlen(a);
    const int sep = n > 0 && a[n - 1] != '\\' && a[n - 1] != '/';
    const char separator[2] = { sep ? PATH_SEP : 0, 0 };
    const int r = snprintf(out, PATH_CAP, "%s%s%s", a, separator, b);
    return r > 0 && r < PATH_CAP;
}

static int make_dirs(const char *path)
{
    char work[PATH_CAP];
    if (strlen(path) >= sizeof(work)) return -1;
    strcpy(work, path);
    for (char *p = work + 1; ; p++) {
        if (*p == '\\' || *p == '/' || *p == 0) {
            const char saved = *p;
            *p = 0;
            if (!(p - work == 2 && work[1] == ':') && !is_dir(work) && mkdir_one(work) != 0 && errno != EEXIST)
                return -1;
            *p = saved;
            if (saved == 0) break;
        }
    }
    return 0;
}

// Writes the file through a temporary beside it, so a failure never leaves half a file.
static int write_file_atomic(const char *path, const void *data, size_t size)
{
    char tmp[PATH_CAP];
    if (snprintf(tmp, sizeof(tmp), "%s.tmp", path) >= (int)sizeof(tmp)) return -1;
    FILE *f = fopen(tmp, "wb");
    if (!f) return -1;
    const int ok = fwrite(data, 1, size, f) == size && fflush(f) == 0;
    if (fclose(f) != 0 || !ok) { remove(tmp); return -1; }
#ifdef _WIN32
    if (!MoveFileExA(tmp, path, 1 /* MOVEFILE_REPLACE_EXISTING */)) { remove(tmp); return -1; }
#else
    if (rename(tmp, path) != 0) { remove(tmp); return -1; }
#endif
    return 0;
}

static unsigned char *read_whole(const char *path, size_t *size, size_t cap)
{
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    fseek64(f, 0, SEEK_END);
    const long long n = ftell64(f);
    fseek64(f, 0, SEEK_SET);
    if (n < 0 || (size_t)n > cap) { fclose(f); return NULL; }
    unsigned char *buf = (unsigned char *)malloc((size_t)n + 1);
    if (!buf || fread(buf, 1, (size_t)n, f) != (size_t)n) { free(buf); fclose(f); return NULL; }
    fclose(f);
    buf[n] = 0;
    *size = (size_t)n;
    return buf;
}

// ---- the profile folder: ODST_PROFILES, else ODST_SAVEGAME's profiles, else savegame\profiles beside Halo3ODST.exe ----

static int default_data_dir(char *out)
{
    const char *profiles = getenv("ODST_PROFILES");
    if (profiles && profiles[0]) return snprintf(out, PATH_CAP, "%s", profiles) < PATH_CAP;
    const char *save = getenv("ODST_SAVEGAME");
    if (save && save[0]) return snprintf(out, PATH_CAP, "%s%cprofiles", save, PATH_SEP) < PATH_CAP;
#ifdef _WIN32
    char dir[PATH_CAP];
    unsigned long len = GetModuleFileNameA(NULL, dir, (unsigned long)sizeof(dir));
    if (len == 0 || len >= sizeof(dir)) return 0;
    while (len > 0 && dir[len - 1] != '\\' && dir[len - 1] != '/') len--;
    if (len == 0) return 0;
    dir[len - 1] = 0;
    char *name = strrchr(dir, '\\');
    if (!name) name = strrchr(dir, '/');
    if (name && str_ieq(name + 1, "bin")) {
        char launcher[PATH_CAP];
        const int m = snprintf(launcher, sizeof(launcher), "%.*s\\Halo3ODST.exe", (int)(name - dir), dir);
        if (m > 0 && m < (int)sizeof(launcher) && is_file(launcher)) *name = 0;
    }
    return snprintf(out, PATH_CAP, "%s\\savegame\\profiles", dir) < PATH_CAP;
#else
    const char *xdg = getenv("XDG_DATA_HOME");
    if (xdg && xdg[0]) return snprintf(out, PATH_CAP, "%s/halo-profiles", xdg) < PATH_CAP;
    const char *home = getenv("HOME");
    if (!home || !home[0]) return 0;
    return snprintf(out, PATH_CAP, "%s/.local/share/halo-profiles", home) < PATH_CAP;
#endif
}

// ---- finding the profile package ----

static int is_profile_package(const char *path)
{
    unsigned char header[PORT_STFS_PEEK_SIZE];
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    const size_t n = fread(header, 1, sizeof(header), f);
    fclose(f);
    port_stfs_summary summary;
    return n == sizeof(header) && port_stfs_peek(header, sizeof(header), &summary) == 0 &&
           summary.content_type == PROFILE_CONTENT_TYPE;
}

// A folder: the package in <folder>/FFFE07D1/00010000/, or <folder>/<XUID>/FFFE07D1/00010000/ (a copied Content
// folder or one profile's folder of it), or the only profile package directly in <folder>.
static int find_in_dir(const char *dir, char *out, int depth)
{
#ifdef _WIN32
    char pattern[PATH_CAP];
    if (!join(pattern, dir, "*")) return 0;
    struct _finddata_t fd;
    intptr_t h = _findfirst(pattern, &fd);
    if (h == -1) return 0;
    int found = 0;
    do {
        const char *name = fd.name;
#else
    DIR *d = opendir(dir);
    if (!d) return 0;
    int found = 0;
    struct dirent *e;
    while (!found && (e = readdir(d)) != NULL) {
        const char *name = e->d_name;
#endif
        if (strcmp(name, ".") == 0 || strcmp(name, "..") == 0) continue;
        char child[PATH_CAP];
        if (!join(child, dir, name)) continue;
        if (is_file(child) && is_profile_package(child)) { strcpy(out, child); found = 1; }
        else if (depth > 0 && is_dir(child)) found = find_in_dir(child, out, depth - 1);
#ifdef _WIN32
    } while (!found && _findnext(h, &fd) == 0);
    _findclose(h);
#else
    }
    closedir(d);
#endif
    return found;
}

// ---- reading the GPD ----

typedef struct {
    const unsigned char *data;
    size_t size;
    uint32_t table_entries, used, free_entries;
    size_t base;
} xdbf;

static int xdbf_open(xdbf *x, const unsigned char *data, size_t size)
{
    if (size < 24 || be32(data) != 0x58444246u) return 0; // "XDBF"
    x->data = data; x->size = size;
    x->table_entries = be32(data + 8); x->used = be32(data + 12); x->free_entries = be32(data + 16);
    if (x->used > x->table_entries || x->table_entries > 0x10000 || x->free_entries > 0x10000) return 0;
    x->base = 24 + (size_t)x->table_entries * 18 + (size_t)x->free_entries * 8;
    return x->base <= size;
}

// Entry i's namespace, id and bytes; 0 when it is out of bounds.
static int xdbf_entry(const xdbf *x, uint32_t i, uint32_t *ns, uint64_t *id, const unsigned char **bytes, uint32_t *length)
{
    const unsigned char *e = x->data + 24 + (size_t)i * 18;
    *ns = be16(e); *id = be64(e + 2);
    const uint32_t offset = be32(e + 10);
    *length = be32(e + 14);
    if (offset > x->size - x->base || *length > x->size - x->base - offset) return 0;
    *bytes = x->data + x->base + offset;
    return 1;
}

// s_storage_block_version15's multi-byte fields (offset, size), checked against the layout's own asserts
// (emblem_info at 0xcc, voice_output_setting at 0xe8, unknown_setting_c4 at 0x128, 0x130 bytes).
static const struct { uint16_t offset, size, count; } k_block_fields[] = {
    { 0x000, 4, 1 },  // version
    { 0x00c, 4, 7 },  // unknown_setting_20..30, look_sensitivity, (0x24) last_campaign_map_played_absolute_index
    { 0x068, 8, 2 },  // last_campaign_played_time[2]
    { 0x078, 4, 1 },  // campaign_map_unlocked
    { 0x09c, 4, 2 },  // primary_skulls_found, secondary_skulls_found
    { 0x0a4, 2, 2 },  // unknown_setting_98, unknown_setting_9a
    { 0x0a8, 4, 4 },  // last hopper, custom map, variant game engine, variant played
    { 0x0bc, 4, 4 },  // primary/secondary/tertiary change colors, player_model_choice
    { 0x0d2, 2, 1 },  // emblem_info.pad
    { 0x0d4, 2, 8 },  // service_tag_validated[4], desired_service_tag[4] (UTF-16)
    { 0x0e8, 4, 4 },  // voice_output_setting, voice_mask, unknown_setting_104, unknown_setting_108
    { 0x100, 4, 8 },  // training_data
    { 0x124, 4, 3 },  // campaign_difficulty, unknown_setting_c4, reserved
};

static void swap_block(unsigned char *b)
{
    for (size_t f = 0; f < sizeof(k_block_fields) / sizeof(k_block_fields[0]); f++)
        for (unsigned c = 0; c < k_block_fields[f].count; c++) {
            unsigned char *p = b + k_block_fields[f].offset + c * k_block_fields[f].size;
            for (unsigned i = 0; i < k_block_fields[f].size / 2u; i++) {
                const unsigned char t = p[i];
                p[i] = p[k_block_fields[f].size - 1 - i];
                p[k_block_fields[f].size - 1 - i] = t;
            }
        }
}

// ---- ODST's version 23 block ----
//
// Version 23 (0x390 bytes, big-endian), as the console's block lays it out against version 15:
//   0x000-0x07b  version 15's first 0x7c bytes (controls, camera, look, last map, maps_completed[2][32],
//                last_campaign_played_time[2], campaign_map_unlocked)
//   0x07c        insertion completion: nine bits a map for 32 maps (288 bits as nine big-endian words, bit
//                map * 9 + insertion). Version 15 keeps insertions 0-3 (campaign_map_completion, a byte a map);
//                the sidecar keeps the rest (insertion_completion).
//   0x0a0-0x0d7  version 15's 0x09c-0x0d3 (skulls through emblem_info)
//   0x0d8, 0x0e2 service_tag_validated[5], desired_service_tag[5] (version 15: [4] each, the port keeping a
//                fourth character in the reserved word)
//   0x0ec-0x133  version 15's 0x0e4-0x12b (the service tag flags through unknown_setting_c4)
//   0x134        personal bests (game.cpp's game_update_campaign_personal_bests): each record keeps the map and score;
//                the co-op ones add the player count, the Firefight ones the insertion (a short, padded):
//                0x134 campaign solo { map, score }, 0x13c campaign co-op { map, score, players },
//                0x148 Firefight solo { map, insertion, score }, 0x154 Firefight co-op { map, insertion, score, players }
//   0x168        the Resume Campaign record: the sidecar's s_odst_campaign_resume (0x1a0 bytes)
//   0x308        two words, then 0x310: the campaign progression's 32 words, the values the profile keeps across
//                playthroughs (the gpdt's integer and boolean regions: the audio logs unlocked and heard). The port
//                keeps them in <XUID>/odst-progression.bin (src/blamlibxbox/game.cpp), version 1 then the words.

static void swap_armaments(unsigned char *out, const unsigned char *in) // s_campaign_armaments: 4 x 0x1e bytes
{
    for (unsigned p = 0; p < 4; p++) {
        const unsigned char *a = in + 0x1e * p;
        unsigned char *b = out + 0x1e * p;
        b[0] = a[0]; // valid
        b[1] = 0;
        for (unsigned w = 0; w < 12; w++) put16(b + 2 + 2 * w, be16(a + 2 + 2 * w)); // three weapons' rounds
        memcpy(b + 26, a + 26, 4); // grenade_counts
    }
}

// The version 23 block `v` into a version 15 block (big-endian, like the console's: swap_block makes it host order)
// and the sidecar (host order, s_odst_campaign_sidecar). Returns how many maps have an insertion point unlocked.
static unsigned convert_version23(const unsigned char *v, unsigned char block[BLOCK_SIZE], unsigned char sidecar[SIDECAR_SIZE])
{
    memset(block, 0, BLOCK_SIZE);
    memset(sidecar, 0, SIDECAR_SIZE);
    memcpy(block, v, 0x7c);
    put_be32(block, BLOCK_VERSION);
    put32(sidecar, 1);
    unsigned maps = 0;
    for (unsigned m = 0; m < 32; m++) {
        unsigned bits = 0;
        for (unsigned i = 0; i < 9; i++) {
            const unsigned bit = m * 9 + i;
            if (be32(v + 0x7c + 4 * (bit >> 5)) >> (bit & 31) & 1) bits |= 1u << i;
        }
        block[0x7c + m] = (unsigned char)(bits & 0xf);
        put16(sidecar + 4 + 2 * m, bits);
        maps += bits != 0;
    }
    memcpy(block + 0x9c, v + 0xa0, 0x38);
    memcpy(block + 0xd4, v + 0xd8, 6); // three characters of each tag, terminated by the zeroed fourth
    memcpy(block + 0xdc, v + 0xe2, 6);
    memcpy(block + 0xe4, v + 0xec, 0x48);
    // the fourth characters go in the reserved word (swapped as one long: validated in its low half)
    put_be32(block + 0x12c, be16(v + 0xe2 + 6) << 16 | be16(v + 0xd8 + 6));

    // the Resume Campaign record
    const unsigned char *r = v + 0x168;
    unsigned char *s = sidecar + 0x48;
    put64(s, be64(r));                   // timestamp
    put32(s + 0x08, be32(r + 0x08));     // campaign_id
    put32(s + 0x0c, be32(r + 0x0c));     // map_id
    put16(s + 0x10, be16(r + 0x10));     // insertion_point
    swap_armaments(s + 0x12, r + 0x12);
    for (unsigned w = 0; w < 32; w++) put32(s + 0x8c + 4 * w, be32(r + 0x8c + 4 * w)); // progression
    swap_armaments(s + 0x10c, r + 0x10c); // hub_return
    put32(s + 0x10c + 0x78, be32(r + 0x10c + 0x78));
    memcpy(s + 0x10c + 0x7c, r + 0x10c + 0x7c, 4);
    for (unsigned w = 0; w < 4; w++) put32(s + 0x18c + 4 * w, be32(r + 0x18c + 4 * w)); // difficulty..skulls

    // the personal bests: campaign[2] then firefight[2], { score, map_id, player_count, insertion_point }
    static const struct { uint16_t map, score, players, insertion; } k_bests[4] = {
        { 0x134, 0x138, 0, 0 }, { 0x13c, 0x140, 0x144, 0 }, { 0x148, 0x150, 0, 0x14c }, { 0x154, 0x15c, 0x160, 0x158 },
    };
    for (unsigned k = 0; k < 4; k++) {
        unsigned char *b = sidecar + 0x1e8 + 0x10 * k;
        put32(b, be32(v + k_bests[k].score));
        put32(b + 4, be32(v + k_bests[k].map));
        put32(b + 8, k_bests[k].players ? be32(v + k_bests[k].players) : 0);
        put16(b + 12, k_bests[k].insertion ? be16(v + k_bests[k].insertion) : 0xffff);
    }
    return maps;
}

// ---- reading the package ----

static unsigned long package_read(void *context, unsigned long long offset, void *buffer, unsigned long size)
{
    FILE *f = (FILE *)context;
    if (fseek64(f, (long long)offset, SEEK_SET) != 0) return 38;
    return fread(buffer, 1, size, f) == size ? 0 : 38; // ERROR_HANDLE_EOF
}

static port_stfs g_package;

static void usage(const char *self)
{
    report(
        "Halo 3: ODST Xbox 360 profile importer\n"
        "Copies an Xbox 360 profile's Halo 3: ODST progress (campaign and insertion points, Resume Campaign,\n"
        "personal bests, skulls, controls, emblem, service tag, achievements) into the port's profile folder as\n"
        "a local profile with the same gamertag.\n\n"
        "Usage:\n"
        "  %s <profile file | folder> [profile folder] [--gamertag NAME] [--force]\n\n"
        "  profile file   the profile package from the console: Content\\<XUID>\\FFFE07D1\\00010000\\<XUID>\n"
        "  folder         a folder holding one (a copied Content or <XUID> folder)\n"
        "  profile folder default: $ODST_PROFILES, else $ODST_SAVEGAME/profiles, else savegame\\profiles beside\n"
        "                 Halo3ODST.exe (Windows) or ~/.local/share/halo-profiles (Linux)\n"
        "  --gamertag     the port profile's name (default: the profile's gamertag)\n"
        "  --force        replace that profile's progress if it already has some (the old files are\n"
        "                 kept as .bak)\n",
        self);
}

static int import_run(int argc, char **argv)
{
    const char *source = NULL, *data_arg = NULL, *gamertag_arg = NULL;
    int force = 0;
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--help") == 0 || strcmp(argv[i], "-h") == 0) { usage(argv[0]); return IMPORT_HELP; }
        else if (strcmp(argv[i], "--force") == 0) force = 1;
        else if (strcmp(argv[i], "--gamertag") == 0 && i + 1 < argc) gamertag_arg = argv[++i];
        else if (!source) source = argv[i];
        else if (!data_arg) data_arg = argv[i];
        else { usage(argv[0]); return 1; }
    }
    if (!source) { usage(argv[0]); return 1; }

    char package_path[PATH_CAP];
    if (is_dir(source)) {
        char probe[PATH_CAP];
        if (!(join(probe, source, "FFFE07D1") && is_dir(probe) && find_in_dir(probe, package_path, 2)) &&
            !find_in_dir(source, package_path, 3)) {
            report("error: no Xbox 360 profile package found in %s\n", source);
            return 1;
        }
    } else if (snprintf(package_path, sizeof(package_path), "%s", source) >= (int)sizeof(package_path)) {
        report("error: path too long\n");
        return 1;
    }

    FILE *f = fopen(package_path, "rb");
    if (!f) { report("error: cannot open %s: %s\n", package_path, strerror(errno)); return 1; }
    fseek64(f, 0, SEEK_END);
    const long long package_size = ftell64(f);
    unsigned long err = port_stfs_open(&g_package, package_read, f, (unsigned long long)package_size, 1);
    if (err != 0) {
        report("error: %s is not a readable STFS package (error %lu%s)\n", package_path, err,
            err == 1392 ? ": a hash does not match, the file is damaged" : "");
        fclose(f);
        return 1;
    }
    if (g_package.summary.content_type != PROFILE_CONTENT_TYPE) {
        report("error: %s is not a profile (content type %08lX)\n", package_path, g_package.summary.content_type);
        fclose(f);
        return 1;
    }

    // the gamertag: the profile's own (its Account file), unless one is given
    char gamertag[64] = { 0 };
    if (gamertag_arg) {
        snprintf(gamertag, sizeof(gamertag), "%s", gamertag_arg);
    } else {
        const long account = port_stfs_find(&g_package, "Account");
        unsigned char file[404];
        unsigned int got = 0;
        char tag[17];
        if (account < 0 || g_package.entries[account].size != sizeof(file) ||
            port_stfs_read(&g_package, (unsigned long)account, 0, file, sizeof(file), &got) != 0 ||
            got != sizeof(file) || !account_gamertag(file, sizeof(file), tag)) {
            report("error: cannot read the profile's gamertag; give one with --gamertag\n");
            fclose(f);
            return 1;
        }
        snprintf(gamertag, sizeof(gamertag), "%s", tag);
    }
    if (!gamertag_valid(gamertag)) {
        report("error: the gamertag \"%s\" is not one the port accepts (a letter, then letters, digits and\n"
                        "single spaces, at most 15); choose one with --gamertag\n", gamertag);
        fclose(f);
        return 1;
    }
    for (int n = 1; n <= 4; n++) {
        char builtin[16];
        snprintf(builtin, sizeof(builtin), "Player %d", n);
        if (str_ieq(gamertag, builtin)) {
            report("error: \"%s\" is a built-in profile's name; choose another with --gamertag\n", gamertag);
            fclose(f);
            return 1;
        }
    }

    // ODST's GPD
    const long entry = port_stfs_find(&g_package, ODST_TITLE_TEXT ".gpd");
    if (entry < 0) {
        report("error: this profile has never played Halo 3: ODST (no " ODST_TITLE_TEXT ".gpd)\n");
        fclose(f);
        return 1;
    }
    const unsigned long gpd_size = g_package.entries[entry].size;
    unsigned char *gpd = (unsigned char *)malloc(gpd_size ? gpd_size : 1);
    unsigned int done = 0;
    if (!gpd || port_stfs_read(&g_package, (unsigned long)entry, 0, gpd, gpd_size, &done) != 0 || done != gpd_size) {
        report("error: cannot read " ODST_TITLE_TEXT ".gpd from the profile\n");
        fclose(f);
        return 1;
    }
    fclose(f);

    xdbf x;
    if (!xdbf_open(&x, gpd, gpd_size)) { report("error: " ODST_TITLE_TEXT ".gpd is not an XDBF database\n"); return 1; }

    unsigned char block[BLOCK_SIZE], sidecar[SIDECAR_SIZE], progression[PROGRESSION_SIZE];
    int have_block = 0, have_sidecar = 0;
    unsigned insertion_maps = 0;
    unsigned char achievements[ACHIEVEMENTS_MAX * 16];
    uint32_t achievement_count = 0, online_count = 0, cred = 0;
    for (uint32_t i = 0; i < x.used; i++) {
        uint32_t ns, length;
        uint64_t id;
        const unsigned char *b;
        if (!xdbf_entry(&x, i, &ns, &id, &b, &length)) { report("error: " ODST_TITLE_TEXT ".gpd is damaged\n"); return 1; }
        if ((id >> 32) != 0) continue; // the sync list and sync data entries
        if (ns == 3 && id == SETTING_TITLE_SPECIFIC1 && length >= 24 && b[8] == XUSER_DATA_TYPE_BINARY) {
            const uint32_t size = be32(b + 16);
            if (size == BLOCK_SIZE && length >= 24 + size && be32(b + 24) == BLOCK_VERSION) {
                memcpy(block, b + 24, BLOCK_SIZE);
                have_block = 1;
            } else if (size == BLOCK23_SIZE && length >= 24 + size && be32(b + 24) == BLOCK23_VERSION) {
                insertion_maps = convert_version23(b + 24, block, sidecar);
                put32(progression, 1);
                for (unsigned w = 0; w < 32; w++)
                    put32(progression + 4 + 4 * w, be32(b + 24 + 0x310 + 4 * w));
                have_block = have_sidecar = 1;
            } else {
                report("warning: ODST's saved settings are not the version this build reads (%u bytes, "
                                "version %u); campaign progress and controls are not imported\n",
                    size, length >= 28 ? be32(b + 24) : 0);
            }
        } else if (ns == 1 && length >= 28) {
            const uint32_t flags = be32(b + 16);
            if ((flags & ACHIEVED) == 0) continue;
            if (achievement_count == ACHIEVEMENTS_MAX) break;
            unsigned char *r = achievements + 16 * achievement_count++;
            const uint64_t when = be64(b + 20);
            put32(r, be32(b + 4));
            put32(r + 4, flags & (ACHIEVED | ACHIEVED_ONLINE));
            put32(r + 8, (uint32_t)when);
            put32(r + 12, (uint32_t)(when >> 32));
            online_count += (flags & ACHIEVED_ONLINE) != 0;
            cred += be32(b + 12);
        }
    }
    free(gpd);
    if (!have_block && achievement_count == 0) {
        report("error: the profile holds no Halo 3: ODST progress to import\n");
        return 1;
    }

    // where it goes
    char data_dir[PATH_CAP];
    if (data_arg) snprintf(data_dir, sizeof(data_dir), "%s", data_arg);
    else if (!default_data_dir(data_dir)) { report("error: no profile folder; pass one\n"); return 1; }
    const uint64_t xuid = gamertag_xuid(gamertag);
    char xuid_hex[17];
    snprintf(xuid_hex, sizeof(xuid_hex), "%016llX", (unsigned long long)xuid);

    char profiles_dir[PATH_CAP], identity_dir[PATH_CAP], identity_path[PATH_CAP], profile_dir[PATH_CAP],
        catalog_path[PATH_CAP], settings_path[PATH_CAP], achievements_path[PATH_CAP], sidecar_path[PATH_CAP],
        progression_path[PATH_CAP];
    snprintf(profiles_dir, sizeof(profiles_dir), "%s", data_dir); // the profile folder itself
    if (!join(identity_dir, profiles_dir, xuid_hex) || !join(identity_path, identity_dir, "profile.txt") ||
        !join(profile_dir, identity_dir, ODST_TITLE_TEXT) ||
        !join(catalog_path, profiles_dir, "catalog.txt") || !join(settings_path, profile_dir, "profile_settings.bin") ||
        !join(achievements_path, profile_dir, "achievements.bin") ||
        !join(sidecar_path, identity_dir, "odst-campaign.bin") ||
        !join(progression_path, identity_dir, "odst-progression.bin")) {
        report("error: path too long\n");
        return 1;
    }

    // the catalog: the profile's line, added when it is not there
    size_t catalog_size = 0;
    unsigned char *catalog = read_whole(catalog_path, &catalog_size, 1 << 16);
    const size_t header_len = sizeof(CATALOG_HEADER) - 1;
    int listed = 0, lines = 0;
    if (catalog) {
        if (catalog_size < header_len || memcmp(catalog, CATALOG_HEADER, header_len) != 0) {
            report("error: %s is not a catalog this tool understands; not changed\n", catalog_path);
            return 1;
        }
        for (size_t at = header_len; at < catalog_size;) {
            const char *line = (const char *)catalog + at;
            const char *end = memchr(line, '\n', catalog_size - at);
            if (!end || end - line < 18) { report("error: %s is damaged; not changed\n", catalog_path); return 1; }
            char name[32] = { 0 };
            snprintf(name, sizeof(name), "%.*s", (int)(end - line - 17), line + 17);
            int match_xuid = 1;
            for (int k = 0; k < 16; k++) {
                char a = line[k], c = xuid_hex[k];
                if (a >= 'a' && a <= 'f') a = (char)(a - 'a' + 'A');
                if (a != c) { match_xuid = 0; break; }
            }
            if (match_xuid) listed = 1;
            else if (str_ieq(name, gamertag)) {
                report("error: the data folder already has a profile named \"%s\" with another XUID; "
                                "choose another name with --gamertag\n", gamertag);
                return 1;
            }
            lines++;
            at = (size_t)(end - (const char *)catalog) + 1;
        }
    }
    if (!listed && lines >= CATALOG_CREATED_MAX) {
        report("error: the data folder already has the most profiles the port lists (%d)\n", CATALOG_CREATED_MAX);
        return 1;
    }

    // existing progress for that profile
    if (is_file(settings_path) || is_file(achievements_path) || is_file(sidecar_path) || is_file(progression_path)) {
        if (!force) {
            report("error: the profile \"%s\" already has progress in %s\n"
                            "       pass --force to replace it (the old files are kept as .bak)\n", gamertag, profile_dir);
            return IMPORT_EXISTS;
        }
        const char *paths[4] = { settings_path, achievements_path, sidecar_path, progression_path };
        for (int k = 0; k < 4; k++) {
            char bak[PATH_CAP];
            if (is_file(paths[k]) && snprintf(bak, sizeof(bak), "%s.bak", paths[k]) < (int)sizeof(bak)) {
                remove(bak);
                if (rename(paths[k], bak) != 0) { report("error: cannot back up %s\n", paths[k]); return 1; }
            }
        }
    }

    if (make_dirs(profile_dir) != 0) { report("error: cannot create %s\n", profile_dir); return 1; }

    // profile_settings.bin: one record, TITLE_SPECIFIC1 (xlive_offline.cpp's format)
    if (have_block) {
        swap_block(block);
        unsigned char file[24 + 12 + BLOCK_SIZE];
        memset(file, 0, sizeof(file));
        unsigned char *rec = file + 24;
        put32(rec, SETTING_TITLE_SPECIFIC1);
        rec[4] = XUSER_DATA_TYPE_BINARY;
        put32(rec + 8, BLOCK_SIZE);
        memcpy(rec + 12, block, BLOCK_SIZE);
        put32(file, 0x53503348u); // "H3PS"
        put32(file + 4, 1);
        put32(file + 8, 1);
        put32(file + 12, 12 + BLOCK_SIZE);
        put32(file + 16, fnv1a32(rec, 12 + BLOCK_SIZE));
        if (write_file_atomic(settings_path, file, sizeof(file)) != 0) {
            report("error: cannot write %s\n", settings_path);
            return 1;
        }
    }

    // odst-campaign.bin: the sidecar, read and written whole by the game (no header)
    if (have_sidecar && write_file_atomic(sidecar_path, sidecar, SIDECAR_SIZE) != 0) {
        report("error: cannot write %s\n", sidecar_path);
        return 1;
    }
    // odst-progression.bin: the progression words the game merges into a local campaign (src/blamlibxbox/game.cpp)
    if (have_sidecar && write_file_atomic(progression_path, progression, PROGRESSION_SIZE) != 0) {
        report("error: cannot write %s\n", progression_path);
        return 1;
    }

    // achievements.bin
    if (achievement_count) {
        unsigned char file[24 + sizeof(achievements)];
        memset(file, 0, 24);
        memcpy(file + 24, achievements, 16 * achievement_count);
        put32(file, 0x43413348u); // "H3AC"
        put32(file + 4, 1);
        put32(file + 8, achievement_count);
        put32(file + 12, 16 * achievement_count);
        put32(file + 16, fnv1a32(file + 24, 16 * achievement_count));
        if (write_file_atomic(achievements_path, file, 24 + 16 * achievement_count) != 0) {
            report("error: cannot write %s\n", achievements_path);
            return 1;
        }
    }

    // the profile's identity (profile.txt, profiles.c's "H3PROFILE 1"), then the catalog line, last: the profile
    // appears once its files are in place
    if (!is_file(identity_path)) {
        char identity[96];
        const int n = snprintf(identity, sizeof(identity), "H3PROFILE 1\nxuid %s\ngamertag %s\n", xuid_hex, gamertag);
        if (n <= 0 || n >= (int)sizeof(identity) || write_file_atomic(identity_path, identity, (size_t)n) != 0) {
            report("error: cannot write %s\n", identity_path);
            return 1;
        }
    }
    if (!listed) {
        const size_t old = catalog ? catalog_size : 0;
        unsigned char *text = (unsigned char *)malloc(old + header_len + 64);
        size_t n = 0;
        if (!text) return 1;
        if (catalog) { memcpy(text, catalog, old); n = old; }
        else { memcpy(text, CATALOG_HEADER, header_len); n = header_len; }
        n += (size_t)sprintf((char *)text + n, "%s %s\n", xuid_hex, gamertag);
        if (make_dirs(profiles_dir) != 0 || write_file_atomic(catalog_path, text, n) != 0) {
            report("error: cannot write %s\n", catalog_path);
            return 1;
        }
        free(text);
    }
    free(catalog);

    report("Imported \"%s\" into %s\n", gamertag, profile_dir);
    report("  campaign progress, skulls, controls, emblem, service tag: %s\n", have_block ? "yes" : "no");
    if (have_sidecar)
        report("  insertion points (%u levels), Resume Campaign, personal bests, audio logs: yes\n", insertion_maps);
    report("  achievements: %u earned (%u online), %u gamerscore\n", achievement_count, online_count, cred);
    report("Sign in as \"%s\" in the game to use it.\n", gamertag);
    return 0;
}

#if defined(IMPORT_PROFILE_EMBED)
// ---- in the launcher (Halo3ODST.exe's Import 360 Profile button: port/packaging/launcher_windows.c) ----

// Imports the profile in `folder` (a package or the folder holding one) into the profile folder `data_folder`
// (savegame\profiles); with `force`, replacing
// progress it already has there. Returns IMPORT_OK (0), IMPORT_FAILED (1) or IMPORT_EXISTS (2), with what the import
// said in *report_text (valid until the next call).
int import_profile_embedded(const char *folder, const char *data_folder, int force, const char **report_text)
{
    char self[] = "Import 360 Profile", force_flag[] = "--force";
    char source[PATH_CAP], data[PATH_CAP];
    snprintf(source, sizeof(source), "%s", folder);
    snprintf(data, sizeof(data), "%s", data_folder);
    char *args[4] = { self, source, data, force ? force_flag : 0 };
    g_report_length = 0;
    g_report[0] = 0;
    const int result = import_run(force ? 4 : 3, args);
    *report_text = g_report;
    return result;
}
#elif !defined(IMPORT_PROFILE_GUI)
int main(int argc, char **argv)
{
    const int result = import_run(argc, argv);
    fputs(g_report, result == IMPORT_OK || result == IMPORT_HELP ? stdout : stderr);
    return result == IMPORT_HELP ? 0 : result;
}
#else
// ---- Import 360 Profile.exe (windows.h and shlobj.h are included above) ----

static void show_report(UINT icon)
{
    wchar_t text[sizeof(g_report)];
    if (!MultiByteToWideChar(CP_ACP, 0, g_report, -1, text, (int)(sizeof(text) / sizeof(text[0]))))
        text[0] = 0;
    MessageBoxW(NULL, text, L"Import 360 Profile", icon | MB_OK);
}

int WINAPI WinMain(HINSTANCE instance, HINSTANCE previous, LPSTR command_line, int show)
{
    (void)instance; (void)previous; (void)command_line; (void)show;
    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    BROWSEINFOW browse;
    ZeroMemory(&browse, sizeof(browse));
    browse.lpszTitle = L"Select the Xbox 360 profile folder to import (the folder named with the profile's ID, "
                       L"holding FFFE07D1\\00010000\\<profile>)";
    browse.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE | BIF_NONEWFOLDERBUTTON;
    PIDLIST_ABSOLUTE chosen = SHBrowseForFolderW(&browse);
    if (!chosen)
        return 0;
    wchar_t folder[MAX_PATH] = { 0 };
    const BOOL have = SHGetPathFromIDListW(chosen, folder);
    CoTaskMemFree(chosen);
    char path[PATH_CAP];
    BOOL lossy = FALSE;
    if (!have || !WideCharToMultiByte(CP_ACP, WC_NO_BEST_FIT_CHARS, folder, -1, path, sizeof(path), NULL, &lossy) ||
        lossy) {
        MessageBoxW(NULL, L"That folder's path cannot be read. Move the profile folder somewhere with a plain name "
                          L"(for example C:\\360 Profile) and try again.",
            L"Import 360 Profile", MB_ICONERROR | MB_OK);
        return 1;
    }
    char self[] = "Import 360 Profile", force[] = "--force";
    char *args[3] = { self, path, 0 };
    int result = import_run(2, args);
    if (result == IMPORT_EXISTS) {
        g_report_length = 0;
        g_report[0] = 0;
        if (MessageBoxW(NULL, L"This profile has already been imported, and it has progress here.\n\n"
                              L"Replace that progress with the Xbox 360 profile's? (The old files are kept as .bak.)",
                L"Import 360 Profile", MB_ICONQUESTION | MB_YESNO) != IDYES)
            return 0;
        args[2] = force;
        result = import_run(3, args);
    }
    show_report(result == IMPORT_OK ? MB_ICONINFORMATION : MB_ICONERROR);
    return result == IMPORT_OK ? 0 : 1;
}
#endif
