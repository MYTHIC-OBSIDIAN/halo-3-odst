// port/tools/import-variants: imports Xbox 360 Halo 3: ODST screenshots into a profile of the port's data folder, as
// the game itself would have saved them there. (The Halo 3 port's tool, which also imports maps and game types; ODST
// keeps neither.)
//
// What it finds, anywhere under the folder it is given (a copied console drive, a profile's Content folder, a folder
// of downloads):
//   - saved-game STFS packages of Halo 3: ODST ("CON " files, title 4D530877, content type 1: a console's
//     Content\<XUID>\4D530877\00000001\<file name>), and the screenshot each holds (screen.shot). Films and clips
//     (feature.film, snippet.clip) are listed as left out: a clip, and a film that saved the game state, hold the
//     360's game state (its memory, which this 64-bit build cannot load), and the rest replay the console's inputs,
//     which the PC's arithmetic (no fused multiply-add) does not reproduce exactly. Halo 3's own saved games (title
//     4D5307E6: Disc 2's maps, game types, films and screenshots) belong to the Halo 3 port and are left alone;
//   - loose blf files holding a screenshot (one taken out of a package, or a file share download).
// A console writes those files big-endian; the port's game reads them in its own byte order (little-endian) and
// refuses one that needs swapping (src/blamlibxbox/saved_game_files.cpp), so each is converted field by field by the
// layouts the game declares:
//   _blf   the byte-order mark;  _eof   the file's size;
//   chdr   s_saved_game_content_header: two words, then s_saved_game_item_metadata_packed (0xf8 bytes)
//          (include/saved_games/saved_game_item_metadata_packed.h);
//   scnc   the screenshot's camera (s_saved_film_screenshot_camera_chunk, src/blamlibxbox/saved_film.cpp: version 2,
//          written by ODST and read by nothing the port runs): its longs swapped, the camera as 32-bit words;
//   scnd   a screenshot (s_saved_film_screenshot_data_chunk): the JPEG's size, a long (swapped, as the port's game
//          writes its own: saved_film_encode_screenshot_header), then the JPEG itself.
// Every chunk header is swapped as well (its type is a long to the game). A file already in the port's byte order
// is copied as it is.
//
// Each screenshot becomes a package of the profile's, as content.c keeps them (port/sdk/kernel/content.c):
//   <data>/content/<owner XUID>/4D530877/00000001/<file name in lower case>/screen.shot
//   <data>/content/<owner XUID>/4D530877/00000001/<file name in lower case>.header
// The file name is the console package's own (screenshot...) when it has one of the game's names, else a new one
// made as the game makes them (content_catalogue_build_new_saved_game_file_type_container_name). The display name is
// the package's, else the screenshot's own name. A screenshot whose package is already there is left alone.
//
// Built with IMPORT_VARIANTS_EMBED it is the launcher's (Halo3ODST.exe's) Import 360 Content button
// (import_variants_embedded); otherwise a command-line tool:
//   import-variants <folder | file> <data folder> <owner XUID, 16 hex digits>
#define _FILE_OFFSET_BITS 64
#include <errno.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>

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
__declspec(dllimport) int __stdcall MoveFileExA(const char *from, const char *to, unsigned long flags);
#else
#include <dirent.h>
#include <unistd.h>
#define PATH_SEP '/'
#define fseek64 fseeko
#define ftell64 ftello
#define mkdir_one(p) mkdir(p, 0755)
#define stat64_t struct stat
#define stat64_fn stat
#endif

#define PATH_CAP 1024
#define ODST_TITLE_ID 0x4D530877u
#define HALO3_TITLE_ID 0x4D5307E6u // Disc 2's saved games: the Halo 3 port's
#define SAVEDGAME_CONTENT_TYPE 1u
#define MAX_DEPTH 12
#define MAX_SHOT_FILE (16u * 1024u * 1024u) // a screenshot: its JPEG (the console's a few hundred KB) and 345 bytes

#define IMPORT_OK 0
#define IMPORT_FAILED 1

#if !defined(IMPORT_VARIANTS_EMBED) // (in the launcher, import_profile.c's XeCryptSha serves both)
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
#endif

// ---- what the import says ----

static char g_report[16384];
static size_t g_report_length;
static unsigned g_imported, g_already, g_failed, g_builtin;
static unsigned g_imported_maps, g_imported_types, g_imported_shots, g_films, g_halo3;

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

// ---- files ----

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

static const char *base_name(const char *path)
{
    const char *name = path;
    for (const char *p = path; *p; p++)
        if (*p == '\\' || *p == '/') name = p + 1;
    return name;
}

// ---- byte order ----

static void swap_n(unsigned char *p, unsigned size)
{
    for (unsigned i = 0; i < size / 2; i++) {
        const unsigned char t = p[i];
        p[i] = p[size - 1 - i];
        p[size - 1 - i] = t;
    }
}

static uint32_t get_be32(const unsigned char *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }
static uint32_t get_le32(const unsigned char *p) { return (uint32_t)p[3] << 24 | (uint32_t)p[2] << 16 | (uint32_t)p[1] << 8 | p[0]; }
static void put_le32(unsigned char *p, uint32_t v) { p[0] = (unsigned char)v; p[1] = (unsigned char)(v >> 8); p[2] = (unsigned char)(v >> 16); p[3] = (unsigned char)(v >> 24); }

// Swaps the fields `format` describes at buf + off (as Python's struct: Q 8 bytes, i I f 4, h H 2, b B 1 (left), s raw
// bytes; a count before a code repeats it, or sizes the s). Returns the offset after them.
static size_t swap_format(unsigned char *buf, size_t off, const char *format)
{
    for (const char *f = format; *f; f++) {
        unsigned count = 0;
        while (*f >= '0' && *f <= '9') count = count * 10 + (unsigned)(*f++ - '0');
        if (!count) count = 1;
        unsigned size = 0;
        switch (*f) {
        case 'Q': size = 8; break;
        case 'i': case 'I': case 'f': size = 4; break;
        case 'h': case 'H': size = 2; break;
        case 'b': case 'B': size = 1; break;
        case 's': off += count; continue;
        default: continue;
        }
        for (unsigned k = 0; k < count; k++, off += size)
            if (size > 1) swap_n(buf + off, size);
    }
    return off;
}

// s_saved_game_item_metadata_packed, 0xf8 bytes: unique id, name (16 UTF-16 units), description, author, file type,
// author online and 3 padding bytes, author id, size, date, length, campaign id, map id, engine type, difficulty,
// insertion point, survival, game id
#define METADATA_FORMAT "Q16H128s16siB3sQQQiiiiiHhQ"
#define METADATA_SIZE 0xf8u

// ---- a blf file ----

typedef struct {
    int is_map;              // a map variant
    int is_shot;             // a screenshot (neither: a game variant)
    int engine;              // a game variant's engine type
    const char *file_name;   // the file's name in its package (sandbox.map, variant.*)
    const char *prefix;      // its packages' names' prefix
    uint16_t name[16];       // the variant's name (its metadata), host order
} variant_kind;

// Converts the console's (big-endian) blf file in place to the port's byte order. Returns 1 for a map or game variant
// or a screenshot, 0 for anything else (a film or clip, not a blf file), with why in *why.
static int convert_blf(unsigned char *buf, size_t size, variant_kind *kind, const char **why)
{
    memset(kind, 0, sizeof(*kind));
    size_t off = 0, metadata = 0;
    int has_blf = 0;
    while (off + 12 <= size) {
        unsigned char *h = buf + off;
        const uint32_t type = get_be32(h), chunk = get_be32(h + 4);
        const unsigned major = (unsigned)h[8] << 8 | h[9];
        if (chunk < 12 || off + chunk > size) { *why = "a damaged blf file"; return 0; }
        unsigned char *body = h + 12;
        const size_t body_size = chunk - 12;
        if (!has_blf && type != 0x5f626c66u) { *why = "not a blf file"; return 0; } // '_blf'
        switch (type) {
        case 0x5f626c66u: // '_blf'
            if (body_size < 2 || body[0] != 0xff || body[1] != 0xfe) { *why = "not a big-endian blf file"; return 0; }
            swap_n(body, 2);
            has_blf = 1;
            break;
        case 0x63686472u: // 'chdr'
            if (major != 9 || body_size < 4 + METADATA_SIZE) { *why = "an unknown content header"; return 0; }
            swap_format(body, 0, "HH");
            metadata = (size_t)(body + 4 - buf);
            swap_format(buf, metadata, METADATA_FORMAT);
            break;
        case 0x73636e63u: // 'scnc': the screenshot's camera (ODST's version 2)
            if (body_size % 4 != 0) { *why = "a damaged screenshot"; return 0; }
            for (size_t w = 0; w < body_size; w += 4) swap_n(body + w, 4);
            break;
        case 0x6d617076u: // 'mapv'
            *why = "a Halo 3 map: import it into the Halo 3 port";
            return 0;
        case 0x6d707672u: // 'mpvr'
            *why = "a game type: ODST keeps none (a Halo 3 one goes into the Halo 3 port)";
            return 0;
        case 0x73636e64u: // 'scnd'
            if (major != 1 || body_size < 4 || get_be32(body) != body_size - 4) { *why = "a damaged screenshot"; return 0; }
            swap_n(body, 4); // the JPEG's size; the JPEG is bytes
            kind->is_shot = 1;
            kind->file_name = "screen.shot";
            kind->prefix = "screenshot";
            break;
        case 0x5f656f66u: // '_eof'
            if (body_size >= 4) swap_n(body, 4);
            break;
        case 0x666c6d68u: // 'flmh'
            *why = "a film or clip: one recorded on an Xbox 360 cannot play on PC";
            return 0;
        default:
            *why = "not a map, game type or screenshot";
            return 0;
        }
        swap_format(h, 0, "IIhh"); // the chunk header (its type a long, as the game reads it)
        off += chunk;
        if (type == 0x5f656f66u) break;
    }
    if (!kind->file_name || !metadata) { *why = "not a map, game type or screenshot"; return 0; }
    for (int i = 0; i < 16; i++) kind->name[i] = (uint16_t)(buf[metadata + 8 + 2 * i] | buf[metadata + 9 + 2 * i] << 8);
    return 1;
}

// A file already in the port's byte order: its kind (the chunk types read as little-endian longs).
static int peek_native_blf(const unsigned char *buf, size_t size, variant_kind *kind)
{
    memset(kind, 0, sizeof(*kind));
    size_t off = 0, metadata = 0;
    while (off + 12 <= size) {
        const uint32_t type = get_le32(buf + off), chunk = get_le32(buf + off + 4);
        if (chunk < 12 || off + chunk > size) return 0;
        if (off == 0 && type != 0x5f626c66u) return 0;
        if (type == 0x63686472u && chunk >= 16 + METADATA_SIZE) metadata = off + 16;
        else if (type == 0x6d617076u) return 0; // a Halo 3 map
        else if (type == 0x73636e64u) { kind->is_shot = 1; kind->file_name = "screen.shot"; kind->prefix = "screenshot"; }
        else if (type == 0x6d707672u) return 0; // a game type
        else if (type == 0x5f656f66u) break;
        off += chunk;
    }
    if (!kind->file_name || !metadata) return 0;
    for (int i = 0; i < 16; i++) kind->name[i] = (uint16_t)(buf[metadata + 8 + 2 * i] | buf[metadata + 9 + 2 * i] << 8);
    return 1;
}

static const char *kind_label(const variant_kind *kind)
{
    return kind->is_map ? "map" : kind->is_shot ? "screenshot" : "game type";
}

// ---- the profile's package ----

static uint32_t fnv1a(const unsigned char *data, size_t size)
{
    uint32_t hash = 0x811c9dc5u;
    for (size_t i = 0; i < size; i++) hash = (hash ^ data[i]) * 0x01000193u;
    return hash;
}

// content.c's host name: the file name in lower case, every byte but a-z 0-9 _ - and an inner . as %XX
static void host_name(const char *file_name, char *out)
{
    size_t n = 0;
    for (size_t i = 0; file_name[i]; i++) {
        unsigned char c = (unsigned char)file_name[i];
        if (c >= 'A' && c <= 'Z') c = (unsigned char)(c - 'A' + 'a');
        if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == '-' || (c == '.' && i > 0))
            out[n++] = (char)c;
        else
            n += (size_t)sprintf(out + n, "%%%02X", c);
    }
    out[n] = 0;
}

// Whether `name` is a package name the game gives this kind of variant: its prefix and then hex digits, at most 42
// characters.
static int is_container_name(const char *name, const char *prefix)
{
    const size_t n = strlen(name), p = strlen(prefix);
    if (n > 42 || n <= p || strncmp(name, prefix, p) != 0) return 0;
    for (size_t i = p; i < n; i++)
        if (!((name[i] >= '0' && name[i] <= '9') || (name[i] >= 'A' && name[i] <= 'F') || (name[i] >= 'a' && name[i] <= 'f')))
            return 0;
    return 1;
}

static unsigned long g_name_counter;

// Writes the converted file as a package of the owner's. Returns 1 imported, 2 already there, 0 failed.
static int save_package(const char *type_dir, unsigned long long owner, const char *package_name,
                        const uint16_t *display_name, const variant_kind *kind, const unsigned char *data, size_t size,
                        const char *source)
{
    char file_name[48];
    if (package_name && is_container_name(package_name, kind->prefix)) {
        snprintf(file_name, sizeof(file_name), "%s", package_name);
    } else {
        // as the game names a new one: its prefix, the time (16 hex digits) and a counter
        snprintf(file_name, sizeof(file_name), "%s%016llX%lX", kind->prefix, (unsigned long long)time(NULL),
                 ++g_name_counter);
    }
    char host[48 * 3 + 1], directory[PATH_CAP], file[PATH_CAP], header[PATH_CAP];
    host_name(file_name, host);
    if (!join(directory, type_dir, host) || !join(file, directory, kind->file_name) ||
        snprintf(header, sizeof(header), "%s.header", directory) >= (int)sizeof(header)) {
        report("  %s: the path is too long\n", source);
        return 0;
    }
    char display[129];
    {
        size_t n = 0;
        for (int i = 0; i < 128 && display_name[i]; i++) display[n++] = display_name[i] < 0x80 ? (char)display_name[i] : '?';
        display[n] = 0;
    }
    if (is_dir(directory)) {
        report("  %s  (%s): already in this profile\n", display, kind_label(kind));
        return 2;
    }
    unsigned char bytes[336];
    memset(bytes, 0, sizeof(bytes));
    put_le32(bytes + 0, 0x48433348u); // "H3CH"
    put_le32(bytes + 4, 1);
    put_le32(bytes + 12, (uint32_t)owner);
    put_le32(bytes + 16, (uint32_t)(owner >> 32));
    put_le32(bytes + 20, HALO3_TITLE_ID);
    put_le32(bytes + 24, SAVEDGAME_CONTENT_TYPE);
    memcpy(bytes + 28, file_name, strlen(file_name));
    for (int i = 0; i < 128 && display_name[i]; i++) {
        bytes[72 + 2 * i] = (unsigned char)display_name[i];
        bytes[73 + 2 * i] = (unsigned char)(display_name[i] >> 8);
    }
    put_le32(bytes + 8, fnv1a(bytes + 12, sizeof(bytes) - 12));
    if (make_dirs(directory) != 0 || write_file_atomic(file, data, size) != 0 ||
        write_file_atomic(header, bytes, sizeof(bytes)) != 0) {
        report("  %s: could not write %s\n", source, directory);
        remove(file);
        return 0;
    }
    report("  %s  (%s)\n", display, kind_label(kind));
    return 1;
}

// ---- the built-in items (bin\builtin: content.c's package folders, each with its .header) ----

#define BUILTIN_MAX 64
static struct { char file_name[43]; uint16_t display_name[129]; } g_builtins[BUILTIN_MAX];
static unsigned g_builtin_count;

// The .header files in `folder` (its packages); with `keep`, the built-in list is read from them as well.
static unsigned scan_headers(const char *folder, int keep)
{
    unsigned found = 0;
    if (!folder || !folder[0]) return 0;
#ifdef _WIN32
    char pattern[PATH_CAP];
    if (!join(pattern, folder, "*.header")) return 0;
    struct _finddata_t fd;
    intptr_t h = _findfirst(pattern, &fd);
    if (h == -1) return 0;
    do {
        const char *name = fd.name;
#else
    DIR *d = opendir(folder);
    if (!d) return 0;
    struct dirent *e;
    while ((e = readdir(d)) != NULL) {
        const char *name = e->d_name;
        const size_t n = strlen(name);
        if (n < 8 || strcmp(name + n - 7, ".header") != 0) continue;
#endif
        char path[PATH_CAP];
        unsigned char bytes[336];
        found++;
        FILE *f = keep && join(path, folder, name) ? fopen(path, "rb") : NULL;
        if (f) {
            if (fread(bytes, 1, sizeof(bytes), f) == sizeof(bytes) && get_le32(bytes) == 0x48433348u &&
                g_builtin_count < BUILTIN_MAX) {
                memcpy(g_builtins[g_builtin_count].file_name, bytes + 28, 42);
                g_builtins[g_builtin_count].file_name[42] = 0;
                for (int i = 0; i < 128; i++)
                    g_builtins[g_builtin_count].display_name[i] = (uint16_t)(bytes[72 + 2 * i] | bytes[73 + 2 * i] << 8);
                g_builtins[g_builtin_count].display_name[128] = 0;
                g_builtin_count++;
            }
            fclose(f);
        }
#ifdef _WIN32
    } while (_findnext(h, &fd) == 0);
    _findclose(h);
#else
    }
    closedir(d);
#endif
    return found;
}

static void load_builtins(const char *folder)
{
    g_builtin_count = 0;
    scan_headers(folder, 1);
}

static uint16_t fold(uint16_t c) { return c >= 'A' && c <= 'Z' ? (uint16_t)(c - 'A' + 'a') : c; }

// Two names alike, letter case and spaces at either end ignored
static int same_name(const uint16_t *a, int a_max, const uint16_t *b, int b_max)
{
    int a0 = 0, a1 = 0, b0 = 0, b1 = 0;
    while (a1 < a_max && a[a1]) a1++;
    while (b1 < b_max && b[b1]) b1++;
    while (a0 < a1 && a[a0] == ' ') a0++;
    while (a1 > a0 && a[a1 - 1] == ' ') a1--;
    while (b0 < b1 && b[b0] == ' ') b0++;
    while (b1 > b0 && b[b1 - 1] == ' ') b1--;
    if (a1 - a0 != b1 - b0 || a1 == a0) return 0;
    for (int i = 0; i < a1 - a0; i++)
        if (fold(a[a0 + i]) != fold(b[b0 + i])) return 0;
    return 1;
}

// Whether the game already gives every profile this item: a built-in one of the same file name or name
static int is_builtin(const char *package_name, const uint16_t *display_name, const uint16_t *own_name)
{
    for (unsigned i = 0; i < g_builtin_count; i++) {
        if (package_name) {
            int same = 1;
            for (int k = 0; same && (package_name[k] || g_builtins[i].file_name[k]); k++)
                same = fold((uint16_t)(unsigned char)package_name[k]) ==
                       fold((uint16_t)(unsigned char)g_builtins[i].file_name[k]);
            if (same) return 1;
        }
        if (display_name && same_name(display_name, 128, g_builtins[i].display_name, 128)) return 1;
        if (own_name && same_name(own_name, 16, g_builtins[i].display_name, 128)) return 1;
    }
    return 0;
}

// One variant file's bytes (`data`, which this converts in place): imports it. `display_name` NULL: the variant's own.
static void import_blf(const char *type_dir, unsigned long long owner, const char *package_name,
                       const uint16_t *display_name, unsigned char *data, size_t size, const char *source, int quiet)
{
    variant_kind kind;
    const char *why = "";
    if (size >= 4 && memcmp(data, "flb_", 4) == 0) {
        if (!peek_native_blf(data, size, &kind)) {
            if (!quiet) report("  %s: skipped (not an ODST screenshot)\n", source);
            return;
        }
    } else if (!convert_blf(data, size, &kind, &why)) {
        if (!quiet) { report("  %s: skipped (%s)\n", source, why); g_failed++; }
        return;
    }
    uint16_t name[129];
    memset(name, 0, sizeof(name));
    const uint16_t *from = display_name && display_name[0] ? display_name : kind.name;
    for (int i = 0; i < 128 && from[i] && (from != kind.name || i < 16); i++) name[i] = from[i];
    if (!name[0]) { const char *u = "Untitled"; for (int i = 0; u[i]; i++) name[i] = (uint16_t)u[i]; }
    if (is_builtin(package_name, display_name, kind.name)) {
        char shown[129];
        size_t n = 0;
        for (int i = 0; i < 128 && name[i]; i++) shown[n++] = name[i] < 0x80 ? (char)name[i] : '?';
        shown[n] = 0;
        report("  %s  (%s): built in, not imported\n", shown, kind_label(&kind));
        g_builtin++;
        return;
    }
    const int r = save_package(type_dir, owner, package_name, name, &kind, data, size, source);
    if (r == 1) {
        g_imported++;
        if (kind.is_map) g_imported_maps++;
        else if (kind.is_shot) g_imported_shots++;
        else g_imported_types++;
    }
    else if (r == 2) g_already++;
    else g_failed++;
}

// ---- STFS packages ----

static unsigned long package_read(void *context, unsigned long long offset, void *buffer, unsigned long size)
{
    FILE *f = (FILE *)context;
    if (fseek64(f, (long long)offset, SEEK_SET) != 0) return 38;
    return fread(buffer, 1, size, f) == size ? 0 : 38; // ERROR_HANDLE_EOF
}

static port_stfs g_package;

static int is_variant_file_name(const char *name)
{
    return strcmp(name, "screen.shot") == 0;
}

static int is_film_file_name(const char *name)
{
    return strcmp(name, "feature.film") == 0 || strcmp(name, "snippet.clip") == 0;
}

static void import_package(const char *path, const char *type_dir, unsigned long long owner)
{
    FILE *f = fopen(path, "rb");
    if (!f) return;
    fseek64(f, 0, SEEK_END);
    const long long size = ftell64(f);
    const unsigned long err = port_stfs_open(&g_package, package_read, f, (unsigned long long)size, 1);
    if (err != 0) {
        report("  %s: skipped (a damaged package, error %lu)\n", base_name(path), err);
        g_failed++;
        fclose(f);
        return;
    }
    for (unsigned long e = 0; e < g_package.entry_count; e++) {
        const port_stfs_entry *entry = &g_package.entries[e];
        if (entry->directory || entry->parent != PORT_STFS_ROOT) continue;
        if (is_film_file_name(entry->name)) {
            char display[129];
            size_t n = 0;
            for (int i = 0; i < 128 && g_package.summary.display_name[i]; i++)
                display[n++] = g_package.summary.display_name[i] < 0x80 ? (char)g_package.summary.display_name[i] : '?';
            display[n] = 0;
            report("  %s  (%s): left out (one recorded on an Xbox 360 cannot play on PC)\n", n ? display : base_name(path),
                   entry->name[0] == 'f' ? "film" : "clip");
            g_films++;
            continue;
        }
        if (!is_variant_file_name(entry->name)) continue;
        if (entry->size == 0 || entry->size > MAX_SHOT_FILE)
            continue;
        unsigned char *data = (unsigned char *)malloc(entry->size);
        unsigned int done = 0;
        if (data && port_stfs_read(&g_package, e, 0, data, entry->size, &done) == 0 && done == entry->size)
            import_blf(type_dir, owner, base_name(path), g_package.summary.display_name, data, entry->size,
                       base_name(path), 0);
        else {
            report("  %s: skipped (could not read %s)\n", base_name(path), entry->name);
            g_failed++;
        }
        free(data);
    }
    fclose(f);
}

// ---- the folder ----

static void import_file(const char *path, const char *type_dir, unsigned long long owner)
{
    unsigned char head[PORT_STFS_PEEK_SIZE];
    FILE *f = fopen(path, "rb");
    if (!f) return;
    const size_t n = fread(head, 1, sizeof(head), f);
    port_stfs_summary summary;
    if (n == sizeof(head) && port_stfs_peek(head, sizeof(head), &summary) == 0) {
        fclose(f);
        if (summary.title_id == ODST_TITLE_ID && summary.content_type == SAVEDGAME_CONTENT_TYPE)
            import_package(path, type_dir, owner);
        else if (summary.title_id == HALO3_TITLE_ID && summary.content_type == SAVEDGAME_CONTENT_TYPE)
            g_halo3++;
        return;
    }
    if (n < 4 || (memcmp(head, "_blf", 4) != 0 && memcmp(head, "flb_", 4) != 0)) { fclose(f); return; }
    fseek64(f, 0, SEEK_END);
    const long long size = ftell64(f);
    if (size <= 0 || size > (long long)MAX_SHOT_FILE) { fclose(f); return; }
    unsigned char *data = (unsigned char *)malloc((size_t)size);
    fseek64(f, 0, SEEK_SET);
    if (data && fread(data, 1, (size_t)size, f) == (size_t)size)
        import_blf(type_dir, owner, NULL, NULL, data, (size_t)size, base_name(path), 1);
    free(data);
    fclose(f);
}

static void walk(const char *dir, const char *type_dir, unsigned long long owner, int depth)
{
#ifdef _WIN32
    char pattern[PATH_CAP];
    if (!join(pattern, dir, "*")) return;
    struct _finddata_t fd;
    intptr_t h = _findfirst(pattern, &fd);
    if (h == -1) return;
    do {
        const char *name = fd.name;
#else
    DIR *d = opendir(dir);
    if (!d) return;
    struct dirent *e;
    while ((e = readdir(d)) != NULL) {
        const char *name = e->d_name;
#endif
        if (strcmp(name, ".") == 0 || strcmp(name, "..") == 0) continue;
        char child[PATH_CAP];
        if (!join(child, dir, name)) continue;
        if (is_file(child)) import_file(child, type_dir, owner);
        else if (depth > 0 && is_dir(child)) walk(child, type_dir, owner, depth - 1);
#ifdef _WIN32
    } while (_findnext(h, &fd) == 0);
    _findclose(h);
#else
    }
    closedir(d);
#endif
}

static int import_run(const char *source, const char *data_folder, unsigned long long owner, const char *builtin_folder)
{
    g_imported = g_already = g_failed = g_builtin = 0;
    g_imported_maps = g_imported_types = g_imported_shots = g_films = g_halo3 = 0;
    load_builtins(builtin_folder);
    char content[PATH_CAP], type_dir[PATH_CAP], owner_text[17], tail[64];
    snprintf(owner_text, sizeof(owner_text), "%016llX", owner);
    snprintf(tail, sizeof(tail), "%s%c%08X%c%08X", owner_text, PATH_SEP, ODST_TITLE_ID, PATH_SEP, SAVEDGAME_CONTENT_TYPE);
    if (!join(content, data_folder, "content") || !join(type_dir, content, tail)) {
        report("The data folder's path is too long.\n");
        return IMPORT_FAILED;
    }
    if (is_dir(source)) walk(source, type_dir, owner, MAX_DEPTH);
    else if (is_file(source)) import_file(source, type_dir, owner);
    else { report("%s cannot be read.\n", source); return IMPORT_FAILED; }

    // the summary first
    char details[sizeof(g_report)];
    memcpy(details, g_report, g_report_length + 1);
    g_report_length = 0;
    g_report[0] = 0;
    if (!g_imported && !g_already && !g_failed && !g_builtin && !g_films) {
        report("No Halo 3: ODST screenshots were found in that folder.\n\nLook for the console's saved games in "
               "Content\\<profile ID>\\4D530877\\00000001 on its drive or USB stick.\n");
        if (g_halo3)
            report("\n%u Halo 3 saved game%s (Disc 2's maps, game types, films and screenshots) %s left alone: import "
                   "them into the Halo 3 port.\n", g_halo3, g_halo3 == 1 ? "" : "s", g_halo3 == 1 ? "was" : "were");
    } else {
        report("Imported %u screenshot%s.", g_imported_shots, g_imported_shots == 1 ? "" : "s");
        if (g_already) report(" %u %s already there.", g_already, g_already == 1 ? "was" : "were");
        if (g_builtin) report(" %u %s built in and left out.", g_builtin, g_builtin == 1 ? "is" : "are");
        if (g_failed) report(" %u could not be imported.", g_failed);
        if (g_films)
            report(" %u film%s and clip%s left out: one recorded on an Xbox 360 cannot play on PC.", g_films,
                   g_films == 1 ? "" : "s", g_films == 1 ? "" : "s");
        if (g_halo3)
            report(" %u Halo 3 saved game%s left alone: import %s into the Halo 3 port.", g_halo3,
                   g_halo3 == 1 ? "" : "s", g_halo3 == 1 ? "it" : "them");
        // the game lists a profile's saved games (its own, then the built-in ones) up to 2032 items, keeping the rest
        // of its 2048 for downloadable content (include/saved_games/saved_game_item_limit.h,
        // tu/blamlibxbox/content_catalogue_tasks.cpp)
        const unsigned total = scan_headers(type_dir, 0) + g_builtin_count;
        if (total > 2032)
            report("\n\nThis profile now has %u saved items (films, clips and screenshots). The game lists 2032 of them; "
                   "delete some in game to see the rest.", total);
        report("\n\n%s", details);
    }
    return g_imported || g_already || g_builtin ? IMPORT_OK : IMPORT_FAILED;
}

#if defined(IMPORT_VARIANTS_EMBED)
// Imports the ODST screenshots under `folder` into the profile `owner` (its XUID) of `data_folder` (`builtin_folder`:
// NULL, ODST has no built-in saved games). Returns IMPORT_OK (0) when it imported or found
// something, IMPORT_FAILED (1) otherwise, with what it did in *report_text (valid until the next call).
int import_variants_embedded(const char *folder, const char *data_folder, unsigned long long owner,
                             const char *builtin_folder, const char **report_text)
{
    g_report_length = 0;
    g_report[0] = 0;
    const int result = import_run(folder, data_folder, owner, builtin_folder);
    *report_text = g_report;
    return result;
}
#else
int main(int argc, char **argv)
{
    if (argc != 4 && argc != 5) {
        fprintf(stderr, "Usage: %s <folder | file> <data folder> <owner XUID, 16 hex digits> [built-in folder]\n", argv[0]);
        return 1;
    }
    const unsigned long long owner = strtoull(argv[3], NULL, 16);
    const int result = import_run(argv[1], argv[2], owner, argc == 5 ? argv[4] : NULL);
    fputs(g_report, result == IMPORT_OK ? stdout : stderr);
    return result;
}
#endif
