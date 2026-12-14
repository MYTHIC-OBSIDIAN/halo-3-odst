// port/sdk/runtime (Windows host): the environment, folders and files port_config.c asks about (config_host.h).
#include "config_host.h"
#include "../kernel/win32_host.h"

__declspec(dllimport) char *__cdecl getenv(const char *name);
__declspec(dllimport) int __cdecl _putenv(const char *assignment);

PORT_HOST_IMPORT(unsigned long, GetCurrentDirectoryA, 8, (unsigned long size, char *buffer));
PORT_HOST_IMPORT(unsigned long, GetFileAttributesA, 4, (const char *name));

#define CONFIG_FILE_ATTRIBUTE_DIRECTORY 0x10ul
#define CONFIG_INVALID_FILE_ATTRIBUTES 0xfffffffful

static unsigned long length_of(const char *text)
{
    unsigned long n = 0;
    while (text[n] != 0)
        n++;
    return n;
}

const char *port_config_host_getenv(const char *name)
{
    return getenv(name);
}

// msvcrt's _putenv keeps the CRT's copy of the environment (getenv) and the process's (SetEnvironmentVariable) in
// step. The "NAME=value" strings live in a pool that is never freed: whether the CRT copies the string has differed
// between its versions, and the variables are set once, at start-up.
int port_config_host_setenv(const char *name, const char *value)
{
    static char pool[16384];
    static unsigned long used;
    const unsigned long name_length = length_of(name), value_length = length_of(value);
    const unsigned long need = name_length + 1 + value_length + 1;
    if (need > sizeof(pool) - used)
        return 0;
    char *assignment = pool + used;
    __builtin_memcpy(assignment, name, name_length);
    assignment[name_length] = '=';
    __builtin_memcpy(assignment + name_length + 1, value, value_length + 1);
    used += need;
    // "NAME=" alone would remove the variable: an empty value is left unset instead (every reader takes "" as unset)
    return value_length == 0 || _putenv(assignment) == 0;
}

int port_config_host_config_directory(char *path, unsigned long size)
{
    const char *base = getenv("APPDATA");
    if (base == 0 || base[0] == 0)
        return 0;
    static const char suffix[] = "\\halo3-odst";
    const unsigned long length = length_of(base);
    if (length + sizeof(suffix) > size)
        return 0;
    __builtin_memcpy(path, base, length);
    __builtin_memcpy(path + length, suffix, sizeof(suffix));
    return 1;
}

int port_config_host_current_directory(char *path, unsigned long size)
{
    const unsigned long n = host_GetCurrentDirectoryA(size, path);
    return n != 0 && n < size;
}

int port_config_host_display(void)
{
    return 1;
}

PORT_HOST_IMPORT(void *, LoadLibraryA, 4, (const char *name));
PORT_HOST_IMPORT(void *, GetProcAddress, 8, (void *module, const char *name));
PORT_HOST_IMPORT(int, FreeLibrary, 4, (void *module));

// DEVMODEW from wingdi.h. The runtime is freestanding, as in window_windows.c.
typedef struct {
    unsigned short device_name[32], spec_version, driver_version, size, driver_extra;
    unsigned int fields;
    unsigned char printer_or_display[16];
    short color, duplex, y_resolution, tt_option, collate;
    unsigned short form_name[32], log_pixels;
    unsigned int bits_per_pixel, width, height, display_flags, frequency;
    unsigned int icm_method, icm_intent, media_type, dither_type, reserved[2], panning_width, panning_height;
} config_devmode;
_Static_assert(sizeof(config_devmode) == 220 && __builtin_offsetof(config_devmode, frequency) == 184, "DEVMODEW ABI");

// DISPLAY_DEVICEW from winuser.h.
typedef struct {
    unsigned int size;
    unsigned short name[32], description[128];
    unsigned int flags;
    unsigned short id[128], key[128];
} config_display_device;

void port_config_host_display_mode(port_display_mode *mode)
{
    void *user32 = host_LoadLibraryA("user32.dll");
    if (!user32)
        return;
    typedef int (__stdcall *enum_settings_fn)(const unsigned short *, unsigned int, config_devmode *);
    enum_settings_fn settings = (enum_settings_fn)host_GetProcAddress(user32, "EnumDisplaySettingsW");
    typedef int (__stdcall *enum_devices_fn)(const unsigned short *, unsigned int, config_display_device *, unsigned int);
    enum_devices_fn devices = (enum_devices_fn)host_GetProcAddress(user32, "EnumDisplayDevicesW");
    config_display_device device = { .size = sizeof(device) };
    const unsigned short *primary = 0; // default display if the driver doesn't identify a primary
    for (unsigned int i = 0; devices && devices(0, i, &device, 0); ++i) {
        if (device.flags & 4) { // DISPLAY_DEVICE_PRIMARY_DEVICE
            primary = device.name;
            break;
        }
    }
    config_devmode dm = { .size = sizeof(dm) };
    // EnumDisplaySettingsW always returns physical pixels, regardless of process DPI awareness.
    if (settings && settings(primary, 0xffffffffu, &dm) && dm.width && dm.height) { // ENUM_CURRENT_SETTINGS
        mode->width = dm.width;
        mode->height = dm.height;
        mode->hz = dm.frequency > 1 ? dm.frequency : 0; // 0 and 1 mean the driver's default frequency
        for (unsigned int i = 0; settings(primary, i, &dm); ++i) {
            if (dm.width == mode->width && dm.height == mode->height && dm.frequency > 1 && dm.frequency > mode->hz)
                mode->hz = dm.frequency;
        }
    }
    host_FreeLibrary(user32);
}

PORT_HOST_IMPORT(void *, LoadLibraryA, 4, (const char *name));
PORT_HOST_IMPORT(void *, GetProcAddress, 8, (void *module, const char *name));

// user32's EnumDisplaySettingsA for the primary display's current mode (ENUM_CURRENT_SETTINGS): DEVMODEA's
// dmPelsWidth and dmPelsHeight, the mode's pixels whatever the desktop's scaling
int port_config_host_display_size(unsigned long *width, unsigned long *height)
{
    void *user32 = host_LoadLibraryA("user32.dll");
    if (user32 == 0)
        return 0;
    int(__stdcall *enum_settings)(const char *, unsigned long, void *);
    *(void **)&enum_settings = host_GetProcAddress(user32, "EnumDisplaySettingsA");
    if (enum_settings == 0)
        return 0;
    unsigned char mode[156] = { 0 }; // DEVMODEA
    mode[36] = 156;                  // dmSize
    if (!enum_settings(0, 0xfffffffful, mode))
        return 0;
    unsigned int w, h;
    __builtin_memcpy(&w, mode + 108, 4); // dmPelsWidth
    __builtin_memcpy(&h, mode + 112, 4); // dmPelsHeight
    if (w == 0 || h == 0)
        return 0;
    *width = w;
    *height = h;
    return 1;
}

int port_config_host_file_exists(const char *path)
{
    const unsigned long attributes = host_GetFileAttributesA(path);
    return attributes != CONFIG_INVALID_FILE_ATTRIBUTES && (attributes & CONFIG_FILE_ATTRIBUTE_DIRECTORY) == 0;
}

int port_config_host_absolute(const char *path)
{
    const int letter = (path[0] >= 'A' && path[0] <= 'Z') || (path[0] >= 'a' && path[0] <= 'z');
    return path[0] == '\\' || path[0] == '/' || (letter && path[1] == ':');
}
