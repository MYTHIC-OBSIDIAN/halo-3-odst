// interfacelibxbox/gui_screen_alpha_motd.obj: from the records 0x4d66d8 0x4d6760 0x4d68c0 0x4d6950 0x4d6a38 0x4d6ac0 0x4d6af8 0x4d6b80
// @flags /TP /O2 /Oc
#include "shell/shell.h"
#include "memory/tls_globals.h"
#include "interface/gui_widget.h"
#include "interface/c_gui_text_widget.h"
#include "interface/user_interface_messages.h"
#include "bink/bink_playback.h"
#include "interface/gui_screens/start_menu/panes/game_editor/start_menu_game_editor.h"

#include "bink/bink_playback_types.h"

#include "interface/user_interface_window_manager.h"



#include "interface/c_gui_screen_widget.h"
#include "game/game_engine_scoring_globals.h"

#include "interface/gui_screens/alpha/gui_screen_alpha_legal.h"
#include "interface/gui_screens/dialog/gui_screen_dialog.h"
#include "interface/gui_screens/start_menu/start_menu_string_ids.h"
#include "interface/user_interface.h"
#include "tag_files/string_ids.h"

#include "interface/gui_screens/alpha/gui_screen_alpha_motd.h"
#if !defined(_XBOX) || defined(__clang__)
#include "port_release_notes.h"
#include "port_start_menu_settings.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_shared_globals.h"
#include "interface/group_widget_definition.h"
#include "interface/text_widget_definition.h"
#include "interface/bitmap_widget_definition.h"
#include "interface/gui_custom_bitmap_widget.h"
#include "tag_files/tag_groups.h"
#include <new>
#include <string.h>
extern const s_tag_block *port_get_screen_widget_groups(long name);
extern "C" const void *port_odst_motd_icon_png(const char *version, unsigned int *out_size);
#endif


// @address 0x4d66d8 ?start_timeout@c_gui_screen_alpha_legal@@QAAXXZ
void c_gui_screen_alpha_legal::start_timeout()
{
    m_timeout_time = GetTickCount() + 2000;
    m_bink_active = bink_globals.active && bink_globals.enabled;
    if (m_bink_active) {
        g_window_manager.m_fade_in = true;
        g_window_manager.m_fade = 1.0f;
    }
}

// @address 0x4d6760 ?update@c_gui_screen_alpha_legal@@UAAXK@Z
void c_gui_screen_alpha_legal::update(unsigned long current_milliseconds)
{
    long now = GetTickCount();
    c_gui_screen_widget::update(current_milliseconds);
    long zero = 0;
    unsigned long motion_active = bink_globals.active != 0 && bink_globals.enabled != 0;
    if ((unsigned char)motion_active != 0) {
        m_timeout_time = now + 2000;
        m_bink_active = 1;
    } else if (m_bink_active != 0) {
        g_window_manager.m_fade_in = false;
        m_bink_active = zero;
    }
    if (now >= m_timeout_time) {
        c_gui_widget *spinner = get_child_widget(_gui_group_widget, _string_id_in_progress);
        if (spinner != 0)
            spinner->set_visible(false);
        gui_screen_widget_set_display_group(this, _display_group_type_button_key, _gui_dialog_string_default_button_key);
    } else {
        c_gui_widget *spinner = get_child_widget(_gui_group_widget, _string_id_in_progress);
        if (spinner != 0)
            spinner->set_visible(true);
        gui_screen_widget_set_display_group(this, _display_group_type_button_key, _start_menu_string_empty);
    }
    if (m_dismissed != 0) {
        unsigned long scale_ready = g_window_manager.m_fade == 1.0f;
        if ((unsigned char)scale_ready != 0) {
            transition_out_with_transition_type(0, _screen_transition_normal);
            m_dismissed = zero;
            g_eula_accepted = 1;
        }
    }
}

// @address 0x4d68c0 ?handle_controller_input_message@c_gui_screen_alpha_legal@@UAA_NPBVc_controller_input_message@@@Z
bool c_gui_screen_alpha_legal::handle_controller_input_message(const c_controller_input_message *message)
{
    bool handled = false;
    long now = (long)GetTickCount();
    if (!m_dismissed && message->get_event_type() == 13 &&
        (unsigned long)message->get_component() < 2 && now >= m_timeout_time) {
        handled = true;
        g_window_manager.m_fade_in = true;
        m_dismissed = true;
    }
    if (!handled)
        handled = c_gui_screen_widget::handle_controller_input_message(message);
    return handled;
}


static __forceinline void gui_screen_alpha_motd_ascii_to_wchar(const char *source, wchar_t *destination, long maximum_count)
{
    const char *read = source;
    wchar_t *write = destination;
    long remaining = maximum_count;
    while (remaining > 0) {
        unsigned char character = (unsigned char)*read;
        if (remaining == 1)
            *write = 0;
        else if (character <= 127)
            *write = (wchar_t)(signed char)*read;
        else
            *write = 0x25a1;
        if (*read == 0)
            break;
        ++write;
        ++read;
        --remaining;
    }
}

#if !defined(_XBOX) || defined(__clang__)
struct s_screen_widget_definition
{
    s_core_widget_definition core;
    s_gui_tag_reference string_list;
    s_gui_tag_reference parent_screen;
    long initial_button_key_name;
    s_tag_block datasources, groups, button_keys;
    s_gui_tag_reference sound_overrides;
    char script_name[32];
    short script_index;
};

namespace {

struct s_motd_procedural_def
{
    s_screen_widget_definition screen;
    s_group_widget_block group;
    s_text_widget_block texts[12];
    s_bitmap_widget_block bitmaps[13];
};

static const s_bitmap_widget_block *motd_donor_bitmap(long screen_name, long group_index, long bitmap_index)
{
    const s_tag_block *groups = port_get_screen_widget_groups(screen_name);
    if (!groups || group_index < 0 || group_index >= groups->count)
        return 0;
    const s_group_widget_block *gblock = &((const s_group_widget_block *)(void *)groups->address)[group_index];
    const s_group_widget_definition *gdef = &gblock->definition;
    if (gdef->bitmap_widgets.count == 0 && gblock->group_widget_template.index != NONE)
        gdef = TAG_GET('grup', s_group_widget_definition, gblock->group_widget_template.index);
    if (!gdef || bitmap_index < 0 || bitmap_index >= gdef->bitmap_widgets.count)
        return 0;
    return &((const s_bitmap_widget_block *)(void *)gdef->bitmap_widgets.address)[bitmap_index];
}

static long motd_text_color_name(long index)
{
    const s_user_interface_shared_globals *shared = user_interface_shared_tag_globals_try_and_get();
    if (shared && index >= 0 && index < shared->text_colors.count())
        return shared->text_colors[index].name;
    return NONE;
}

static void motd_init_text(s_text_widget_block *dst, long flags, long name, short layer,
    short left, short top, short right, short bottom, long color_index, short font,
    const s_gui_tag_reference *anim)
{
    memset(dst, 0, sizeof(*dst));
    dst->text_widget_template.group = 'txt3';
    dst->text_widget_template.index = NONE;
    dst->definition.core.flags = flags;
    dst->definition.core.name = name;
    dst->definition.core.font = layer;
    dst->definition.core.bounds[0].top = top;
    dst->definition.core.bounds[0].left = left;
    dst->definition.core.bounds[0].bottom = bottom;
    dst->definition.core.bounds[0].right = right;
    dst->definition.core.bounds[1] = dst->definition.core.bounds[0];
    if (anim)
        dst->definition.core.animation = *anim;
    else {
        dst->definition.core.animation.group = 'wacd';
        dst->definition.core.animation.index = NONE;
    }
    dst->definition.string_id = NONE;
    dst->definition.string_list = NONE;
    dst->definition.color_name = motd_text_color_name(color_index);
    dst->definition.font = font;
}

static void motd_init_bitmap(s_bitmap_widget_block *dst, const s_bitmap_widget_block *donor,
    const s_gui_tag_reference *anim_override, long flags, long name, short layer,
    short left, short top, short right, short bottom, unsigned short blend)
{
    memset(dst, 0, sizeof(*dst));
    dst->bitmap_widget_template.group = 'bmp3';
    dst->bitmap_widget_template.index = NONE;
    dst->definition.core.animation.group = 'wacd';
    dst->definition.core.animation.index = NONE;
    dst->definition.bitmap.group = 'bitm';
    dst->definition.bitmap.index = NONE;
    dst->definition.shader.group_tag = 'shad';
    dst->definition.shader.index = NONE;
    if (donor) {
        dst->bitmap_widget_template = donor->bitmap_widget_template;
        dst->definition.core.animation = donor->definition.core.animation;
        dst->definition.bitmap = donor->definition.bitmap;
        dst->definition.shader = donor->definition.shader;
        if (dst->definition.bitmap.index == NONE && donor->bitmap_widget_template.index != NONE) {
            const s_bitmap_widget_definition *tpl = TAG_GET('bmp3', s_bitmap_widget_definition, donor->bitmap_widget_template.index);
            if (tpl) {
                dst->definition.bitmap = tpl->bitmap;
                if (dst->definition.core.animation.index == NONE)
                    dst->definition.core.animation = tpl->core.animation;
                dst->bitmap_widget_template.index = NONE;
            }
        }
    }
    if (anim_override)
        dst->definition.core.animation = *anim_override;
    dst->definition.core.flags = flags;
    dst->definition.core.name = name;
    dst->definition.core.font = layer;
    dst->definition.core.bounds[0].top = top;
    dst->definition.core.bounds[0].left = left;
    dst->definition.core.bounds[0].bottom = bottom;
    dst->definition.core.bounds[0].right = right;
    dst->definition.core.bounds[1] = dst->definition.core.bounds[0];
    dst->definition.blend_method = blend;
}

} // namespace

// Procedural motd_popup screen borrowing native mainmenu.map bitmaps and animations so it renders
// with genuine ODST chrome and an embedded Superintendent icon in the left artwork slot.
void c_gui_screen_alpha_motd::reload_assets()
{
    delete_all_children();
    memset(&m_core_definition, 0, sizeof(m_core_definition));
    m_core_definition.name = _string_id_alpha_motd;
    m_core_definition.animation_definition_index = NONE;
    m_core_definition.string_list_index = NONE;
    m_core_definition.initial_button_key_name = NONE;
    m_core_definition.sound_override_index = NONE;
    m_core_definition.script_index = NONE;
    clear_display_groups();

    static union {
        unsigned long long align;
        unsigned char bytes[sizeof(s_motd_procedural_def)];
    } s_def_storage;
    s_motd_procedural_def *def = (s_motd_procedural_def *)s_def_storage.bytes;
    memset(def, 0, sizeof(*def));

    // Screen definition (widescreen -640..640 x -360..360, flags = 8).
    def->screen.core.flags = 8;
    def->screen.core.name = _string_id_alpha_motd;
    def->screen.core.bounds[0].top = -360;
    def->screen.core.bounds[0].left = -640;
    def->screen.core.bounds[0].bottom = 360;
    def->screen.core.bounds[0].right = 640;
    def->screen.core.bounds[1].top = -267;
    def->screen.core.bounds[1].left = -449;
    def->screen.core.bounds[1].bottom = 0;
    def->screen.core.bounds[1].right = 348;
    def->screen.core.animation.group = 'wacd';
    def->screen.core.animation.index = NONE;
    def->screen.string_list.group = 'unic';
    def->screen.string_list.index = NONE;
    def->screen.parent_screen.group = 'scn3';
    def->screen.parent_screen.index = NONE;
    def->screen.initial_button_key_name = NONE;
    def->screen.sound_overrides.group = 'uise';
    def->screen.sound_overrides.index = NONE;
    def->screen.groups.count = 1;
    def->screen.groups.address = &def->group;

    // Group 0 (flags = 0: loaded automatically on initialization; bit 8 suppresses auto-load).
    def->group.group_widget_template.group_tag = 'grup';
    def->group.group_widget_template.index = NONE;
    def->group.definition.core.flags = 0;
    def->group.definition.core.animation.group = 'wacd';
    def->group.definition.core.animation.index = NONE;
    const long note_count_raw = (long)(sizeof(k_port_release_notes) / sizeof(k_port_release_notes[0]));
    const long note_count = note_count_raw > 4 ? 4 : note_count_raw;

    def->group.definition.text_widgets.count = 4 + note_count * 2;
    def->group.definition.text_widgets.address = def->texts;
    def->group.definition.bitmap_widgets.count = 10;
    def->group.definition.bitmap_widgets.address = def->bitmaps;

    const s_bitmap_widget_block *start_bmp0 = motd_donor_bitmap(_start_menu_string_start_menu, 0, 0);
    const s_bitmap_widget_block *start_bmp1 = motd_donor_bitmap(_start_menu_string_start_menu, 0, 1);
    const s_bitmap_widget_block *start_bmp2 = motd_donor_bitmap(_start_menu_string_start_menu, 0, 2);
    const s_gui_tag_reference *fade_anim = start_bmp0 ? &start_bmp0->definition.core.animation : 0;

    // 4 fixed text widgets (title, subtitle, continue prompt, wait prompt) + per-section bold heading & body widgets.
    motd_init_text(&def->texts[0], 0x48, _string_id_title,          20, 249,  98, 1060, 200, 3, 2, fade_anim);
    motd_init_text(&def->texts[1], 0x48, _start_menu_string_header, 20, 529, 165, 1015, 228, 3, 4, fade_anim);
    motd_init_text(&def->texts[2], 0x10, 0x10048,                   20, 529, 613, 1025, 645, 3, 1, fade_anim);
    motd_init_text(&def->texts[3], 0x10, 0x105a9,                   20, 529, 613, 1025, 645, 3, 1, fade_anim);
    for (long i = 0; i < note_count; ++i) {
        const short y = (short)(214 + i * 90);
        motd_init_text(&def->texts[4 + i * 2],     0x48,   0x7f010000 + i, 20, 529, y,            1085, (short)(y + 24), 3, 1, fade_anim);
        motd_init_text(&def->texts[4 + i * 2 + 1], 0x4008, 0x7f010100 + i, 20, 529, (short)(y + 21), 1085, (short)(y + 84), 2, 1, fade_anim);
    }

    // 9 native mainmenu.map bitmap widgets + alpha-blended Superintendent icon slot (270x270, 1:1 aspect).
    motd_init_bitmap(&def->bitmaps[0],  start_bmp0, 0, 0x08, 0, -5, 203, 140, 1220, 643, 3);
    motd_init_bitmap(&def->bitmaps[1],  0, fade_anim, 0x00, 0x10325, 2, 222, 256, 492, 526, 3);
    motd_init_bitmap(&def->bitmaps[2],  start_bmp2, 0, 0x08, 0, -22, -180, -64, 1250, 1000, 3);
    motd_init_bitmap(&def->bitmaps[3],  start_bmp2, 0, 0x18, 0, -23, -180, -64, 1250, 1000, 3);
    motd_init_bitmap(&def->bitmaps[4],  start_bmp2, 0, 0x18, 0, 5, 511, 160, 1220, 586, 3);
    motd_init_bitmap(&def->bitmaps[5],  motd_donor_bitmap(_string_id_game_options, 0, 5), 0, 0x08, 0, 7, 511, 160, 1220, 586, 3);
    motd_init_bitmap(&def->bitmaps[6],  start_bmp1, 0, 0x08, 0, 8, 203, 86, 1220, 140, 3);
    motd_init_bitmap(&def->bitmaps[7],  motd_donor_bitmap(_string_id_pregame_switch_lobby, 0, 0), 0, 0x08, 0, 8, 511, 160, 1220, 161, 3);
    motd_init_bitmap(&def->bitmaps[8],  motd_donor_bitmap(_string_id_pregame_switch_lobby, 0, 0), 0, 0x08, 0, 8, 511, 197, 1220, 198, 3);
    motd_init_bitmap(&def->bitmaps[9],  motd_donor_bitmap(_start_menu_string_start_menu_hq, 1, 1), 0, 0x08, 0, 8, 511, 161, 1220, 197, 3);

    add_definition_fields(&def->screen, false);
    m_name = _string_id_alpha_motd;
    create_and_add_child_widgets_from_definition(&m_core_definition);
}

c_gui_bitmap_widget *c_gui_screen_alpha_motd::create_bitmap_widget(const s_runtime_bitmap_widget_definition *definition)
{
    if (definition && definition->name == 0x10325) {
        void *memory = user_interface_malloc_tracked(sizeof(c_gui_custom_bitmap_widget), 0, 0);
        if (memory)
            return new (memory) c_gui_custom_bitmap_widget();
        return 0;
    }
    return c_gui_screen_widget::create_bitmap_widget(definition);
}
#endif

// @address 0x4d6950 ?post_initialize@c_gui_screen_alpha_motd@@UAAXXZ
void c_gui_screen_alpha_motd::post_initialize()
{
    c_gui_screen_widget::post_initialize();

#if !defined(_XBOX) || defined(__clang__)
    if (c_gui_text_widget *title = get_child_text_widget(_string_id_title)) {
        wchar_t buf[256];
        gui_screen_alpha_motd_ascii_to_wchar(PORT_RELEASE_MOTD_HEADER, buf, 256);
        title->set_text(buf);
    }
    if (c_gui_text_widget *header = get_child_text_widget(_start_menu_string_header)) {
        wchar_t buf[256];
        gui_screen_alpha_motd_ascii_to_wchar(PORT_RELEASE_MOTD_SUBTITLE, buf, 256);
        header->set_text(buf);
    }
    const long note_count_raw = (long)(sizeof(k_port_release_notes) / sizeof(k_port_release_notes[0]));
    const long note_count = note_count_raw > 4 ? 4 : note_count_raw;
    for (long i = 0; i < note_count; ++i) {
        if (c_gui_text_widget *heading = get_child_text_widget(0x7f010000 + i)) {
            char upper[256];
            long p = 0;
            const char *h = k_port_release_notes[i].heading;
            while (*h && p + 1 < (long)sizeof(upper)) {
                char c = *h++;
                if (c >= 'a' && c <= 'z')
                    c = (char)(c - 'a' + 'A');
                upper[p++] = c;
            }
            upper[p] = 0;
            wchar_t wbuf[256];
            gui_screen_alpha_motd_ascii_to_wchar(upper, wbuf, 256);
            heading->set_text(wbuf);
        }
        if (c_gui_text_widget *detail = get_child_text_widget(0x7f010100 + i)) {
            wchar_t wbuf[512];
            gui_screen_alpha_motd_ascii_to_wchar(k_port_release_notes[i].detail, wbuf, 512);
            detail->set_text(wbuf);
        }
    }
    if (c_gui_text_widget *ok = get_child_text_widget(0x10048)) {
        const wchar_t prompt[] = { 0xE100, L' ', L'C', L'o', L'n', L't', L'i', L'n', L'u', L'e', 0 };
        ok->set_text(prompt);
    }
    if (c_gui_widget *wait = get_child_widget(_gui_text_widget, 0x105a9))
        wait->set_visible(false);
    if (c_gui_widget *art = get_child_widget(_gui_bitmap_widget, 0x10325)) {
        unsigned int png_size = 0;
        const void *png = port_odst_motd_icon_png(PORT_RELEASE_VERSION, &png_size);
        c_gui_custom_bitmap_widget *custom = (c_gui_custom_bitmap_widget *)art;
        if (png && png_size > 0)
            gui_custom_bitmap_widget_load_bitmap_from_buffer(custom, false, (const char *)png, (long)png_size, 0);
        art->set_visible(true);
    }
    m_text_length = (long)GetTickCount();
#else
    c_gui_text_widget *text_widget = get_child_text_widget(0x10005);
    if (text_widget != 0) {
        wchar_t text[4096];
        text[0] = 0;
        if (m_text_length >= 0 && (unsigned long)m_text_length < 4096)
            m_text[m_text_length] = 0;
        gui_screen_alpha_motd_ascii_to_wchar(m_text, text, 4096);
        text_widget->set_text(text);
    }
#endif
}

#if !defined(_XBOX) || defined(__clang__)
extern "C" int port_vidmaster_popup_content(const char **title, const char **header, const char **message,
                                            const char **button, const void **image, unsigned int *image_size);
extern "C" unsigned int PORT_MS_ABI port_string_id_from_name(const char *name); // port/data/string_id_map.cpp

long gui_screen_vidmaster_popup_name()
{
    // ui\halox\motd_popup\motd_popup's screen is named "message" (the tag's path is not its name)
    return (long)port_string_id_from_name("message");
}

// UTF-8 `source` as UTF-16 (the BMP; the pop-up's text has curly quotes)
static void vidmaster_popup_utf8_to_wchar(const char *source, wchar_t *destination, long capacity)
{
    long n = 0;
    const unsigned char *s = (const unsigned char *)source;
    while (*s && n + 1 < capacity) {
        unsigned long c = *s++;
        if (c >= 0xe0 && s[0] && s[1]) {
            c = ((c & 0x0f) << 12) | ((s[0] & 0x3f) << 6) | (s[1] & 0x3f);
            s += 2;
        } else if (c >= 0xc0 && s[0]) {
            c = ((c & 0x1f) << 6) | (s[0] & 0x3f);
            s += 1;
        }
        destination[n++] = (wchar_t)c;
    }
    destination[n] = 0;
}

c_gui_bitmap_widget *c_gui_screen_vidmaster_popup::create_bitmap_widget(const s_runtime_bitmap_widget_definition *definition)
{
    if (definition && definition->name == (long)port_string_id_from_name("flavor_image")) {
        void *memory = user_interface_malloc_tracked(sizeof(c_gui_custom_bitmap_widget), 0, 0);
        return memory ? new (memory) c_gui_custom_bitmap_widget() : 0;
    }
    return c_gui_screen_widget::create_bitmap_widget(definition);
}

extern "C" void port_vidmaster_popup_opened(void);
extern "C" void port_vidmaster_popup_note(const char *what, long value);

// The pop-up's text, picture and prompt, and its spinner hidden (retail filled a plain screen from its load message;
// the screen's own update may put its widgets back as authored, so this is done each frame). With `log`, which of its
// widgets were found goes to vidmaster_popup.log.
void c_gui_screen_vidmaster_popup::apply_content(bool log)
{
    const char *title = "", *header = "", *message = "", *button = "";
    const void *image = 0;
    unsigned int image_size = 0;
    port_vidmaster_popup_content(&title, &header, &message, &button, &image, &image_size);
    const struct { const char *widget, *text; bool glyph; } texts[] = {
        { "title", title, false }, { "header", header, false }, { "message", message, false },
        { "button_key_default", button, true },
    };
    long found = 0;
    for (long index = 0; index < 4; index++) {
        const auto &entry = texts[index];
        c_gui_text_widget *widget = get_child_text_widget((long)port_string_id_from_name(entry.widget));
        if (!widget)
            continue;
        found |= 1 << index;
        wchar_t text[2048];
        long offset = 0;
        if (entry.glyph) { // the button's A, as the console's prompts show it
            text[0] = 0xE100;
            text[1] = L' ';
            offset = 2;
        }
        vidmaster_popup_utf8_to_wchar(entry.text, text + offset, 2048 - offset);
        widget->set_text(text);
        widget->set_visible(true);
    }
    // the wait prompt is for a download still coming: the build's pop-up has its picture already
    if (c_gui_widget *wait = get_child_widget(_gui_text_widget, (long)port_string_id_from_name("button_key_wait"))) {
        wait->set_visible(false);
        found |= 1 << 4;
    }
    if (c_gui_widget *flavor = get_child_widget(_gui_bitmap_widget, (long)port_string_id_from_name("flavor_image"))) {
        if (!m_image_loaded && image && image_size > 0) {
            gui_custom_bitmap_widget_load_bitmap_from_buffer((c_gui_custom_bitmap_widget *)flavor, false,
                                                              (const char *)image, (long)image_size, 0);
            m_image_loaded = true;
        }
        flavor->set_visible(true);
        found |= 1 << 5;
    }
    c_gui_widget *spinner = get_child_widget(_gui_group_widget, (long)port_string_id_from_name("in_progress"));
    if (!spinner)
        spinner = get_child_widget(_gui_group_widget, _string_id_in_progress);
    if (spinner) {
        spinner->set_visible(false);
        found |= 1 << 6;
    }
    if (log) // bits: title, header, message, button, wait prompt, picture, spinner
        port_vidmaster_popup_note("pop-up widgets found (bits: title header message button wait picture spinner)", found);
}

void c_gui_screen_vidmaster_popup::post_initialize()
{
    c_gui_screen_widget::post_initialize();
    port_vidmaster_popup_opened(); // recorded as shown only once its screen is up
    apply_content(true);
}

void c_gui_screen_vidmaster_popup::update(unsigned long milliseconds)
{
    c_gui_screen_widget::update(milliseconds);
    apply_content(m_frames == 30);
    m_frames++;
}

bool c_gui_screen_vidmaster_popup::handle_controller_input_message(const c_controller_input_message *message)
{
    if (message->get_event_type() == _event_type_button_press && message->get_component() == 0) { // A
        transition_out_with_transition_type(0, _screen_transition_normal);
        return true;
    }
    return c_gui_screen_widget::handle_controller_input_message(message);
}
#endif

// @address 0x4d6a38 ?handle_controller_input_message@c_gui_screen_alpha_motd@@UAA_NPBVc_controller_input_message@@@Z
bool c_gui_screen_alpha_motd::handle_controller_input_message(const c_controller_input_message *message)
{
    bool handled = false;
#if !defined(_XBOX) || defined(__clang__)
    if (message->get_event_type() == _event_type_button_press && (unsigned long)message->get_component() < 2) {
        if ((unsigned long)(GetTickCount() - (unsigned long)m_text_length) >= 1500ul) {
            port_release_toast_mark_seen();
            transition_out_with_transition_type(0, _screen_transition_normal);
        }
        handled = true;
    }
#else
    if (message->get_event_type() == _event_type_button_press && message->get_component() == 0) {
        transition_out_with_transition_type(0, _screen_transition_normal);
        handled = true;
    }
#endif
    if (!handled)
        handled = c_gui_screen_widget::handle_controller_input_message(message);
    return handled;
}

// @address 0x4d6ac0 ?post_initialize@c_gui_screen_alpha_locked_down@@UAAXXZ
void c_gui_screen_alpha_locked_down::post_initialize()
{
    m_timeout_time = GetTickCount() + 2000;
}

// @address 0x4d6af8 ?handle_controller_input_message@c_gui_screen_alpha_locked_down@@UAA_NPBVc_controller_input_message@@@Z
bool c_gui_screen_alpha_locked_down::handle_controller_input_message(const c_controller_input_message *message)
{
    bool handled = false;
    if (message->get_event_type() == _event_type_button_press) {
        handled = false;
        if ((unsigned long)message->get_component() < 2) {
            transition_out_with_transition_type(0, _screen_transition_normal);
            handled = true;
        }
    }
    if (!handled)
        handled = c_gui_screen_widget::handle_controller_input_message(message);
    return handled;
}



// @address 0x4d6b80 ?handle_controller_input_message@c_gui_screen_alpha_motd_editor@@UAA_NPBVc_controller_input_message@@@Z
bool c_gui_screen_alpha_motd_editor::handle_controller_input_message(const c_controller_input_message *message)
{
    bool handled = false;
    if (message->get_event_type() == 13) {
        switch (message->get_component()) {
        case 0:
            tls_game_engine_globals()->sandbox.variant_file_exists = true;
            if (m_save_as) {
                c_start_menu_game_editor *editor = m_editor;
                start_menu_game_editor_request_save_variant_as(editor, message->get_controller());
                editor->m_save_state = -1;
                editor->m_dialog_action = 0;
            }
            else {
                start_menu_game_editor_request_save_variant(m_editor, message);
            }
            transition_out_with_transition_type(0, _screen_transition_normal);
            handled = true;
            break;
        case 1:
            transition_out_with_transition_type(0, _screen_transition_normal);
            handled = true;
            break;
        }
    }
    if (!handled)
        handled = c_gui_screen_widget::handle_controller_input_message(message);
    return handled;
}

