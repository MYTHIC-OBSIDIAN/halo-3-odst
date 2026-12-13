// interfacelibxbox/start_menu_settings_controls.obj: from the records 0x4a5398 0x4b92e0 0x4b9518 0x4b9600 0x4b9718 0x4b9918 0x4b99e8 0x4b9b70 0x4b9bf0 0x4ba030 0x4ba8b0 0x4ba970 0x4ba9f0 0x4bd600 0x4bd850 0x4bd8d8 0x4bd9f0 0x4bdae8 0x4bdce8 0x4bdd80 0x4bed18 0x4bed78 0x4bee58 0x4bf048 0x4bf2d8 0x4bf4d8 0x4bf560 0x4bf678 0x4bf888 0x4bf920
// @flags /TP /O2 /J /Oc
#include "memory/static_arrays.h"
#include "main/thread_globals_lock.h"
#include "main/game_preferences.h"
#include "interface/voice_output_setting_types.h"
#include "multithreading/thread_tls.h"
#include <stddef.h>
#include "interface/controller_types.h"
#include "interface/controller_inline.h"
#include "shell/shell.h"
#include "interface/gui_widget_types.h"
#include "interface/user_interface_messages.h"
#include "interface/user_interface_memory.h"
#include "text/unicode.h"
#include "interface/c_player_profile.h"
#include "interface/gui_screens/start_menu/panes/settings_controls/start_menu_settings_controls.h"
#include "interface/gui_screens/start_menu/panes/settings_display/start_menu_settings_display.h"
#include "interface/gui_screens/start_menu/panes/settings_appearance/start_menu_settings_appearance.h"
#include "saved_games/content_catalogue.h"
#include "interface/game_tag_parser.h"
#include "interface/user_interface_error_manager.h"
#include "interface/voice_mask_types.h"
#include "interface/look_sensitivity_types.h"
#include "interface/ui_allocation_marker_types.h"
#include "multithreading/threads.h"
#include "multithreading/synchronized_value.h"
#include "interface/user_interface_allocation.h"
#include "interface/c_gui_list_widget.h"
#include "interface/gui_data.h"
#include "interface/c_gui_screen_widget.h"
#include "interface/user_interface_data.h"
#include <xtl.h>
#include "interface/player_profile_global_settings.h"
#include "interface/gui_screens/start_menu/start_menu_pane_screen_widget.h"
#include "interface/gui_screens/start_menu/start_menu_string_ids.h"
#include "interface/user_interface_utilities_string_ids.h"
#include "interface/gui_widget.h"
#include "interface/c_gui_widget.h"
#include <new>
#include "main/game_preferences_types.h"
#include "main/thread_globals_lock_inlines.h"
#if !defined(_XBOX) || defined(__clang__)
#include "port_start_menu_settings.h"
#include "text/ascii_wchar_conversion.h"
#include "interface/c_gui_text_widget.h"
#include "interface/c_gui_group_widget.h"
#include "interface/c_gui_bitmap_widget.h"
#include "interface/gui_widget_tree.h"
#include "interface/list_widget_definition.h"
#include "interface/group_widget_definition.h"
#include "interface/bitmap_widget_definition.h"
extern const s_tag_block *port_get_screen_widget_groups(long name);
#endif


// String ids of the settings panes' list items (cache string table, set 0 and set 1).
// (Values already in a shared string-id enum come from that header instead; the rest
// stay here because those shared headers could not be leased by this lane.)
enum
{
    _string_id_look_sensitivity = 0x1b8,
    _string_id_look_inversion = 0x10114,
    _string_id_look_centering = 0x10117,
    _string_id_crouch_lock = 0x1011a,
    _string_id_joystick_layout = 0x1011d,
    _string_id_button_layout = 0x10122,
    _string_id_voice_proximity = 0x101ec,
    _string_id_voice_matchmaking = 0x101ed,
    _string_id_voice_mute = 0x101ee,
    _string_id_voice_guide = 0x101ef,
    _string_id_film_autosave_campaign = 0x101fc,
    _string_id_film_autosave_multiplayer = 0x101fd,
    _string_id_film_autosave_editor = 0x101fe,
    _string_id_male = 0x10139,
    _string_id_female = 0x1013a,
    _string_id_voice_guide_mismatch_muted = 0x101f3,
    _string_id_voice_guide_mismatch_proximity = 0x101f4,
};

#if !defined(_XBOX) || defined(__clang__)
static int pc_controls_kbm_category()
{
    int count = 0;
    const port_settings_category *categories = port_settings_categories(&count);
    for (int i = 0; i < count; ++i)
        if (categories[i].has_bindings)
            return i;
    return -1;
}

// Appends Controller Rumble (live toggle) and Mouse & Keyboard (submenu link, like Flying Camera)
// to the Game Controls list datasource.
class c_pc_start_menu_controls_data : public c_gui_tag_datasource
{
public:
    explicit c_pc_start_menu_controls_data(const c_gui_tag_datasource &source) :
        c_gui_tag_datasource(source),
        m_native_count(c_gui_tag_datasource::get_current_item_count_internal()),
        m_display_group(NONE),
        m_kbm_category(pc_controls_kbm_category())
    {
        for (long i = 0; i < m_native_count; ++i)
        {
            long name = NONE;
            if (c_gui_tag_datasource::get_string_id_value(i, _string_id_name, &name) &&
                name == _string_id_look_inversion)
                c_gui_tag_datasource::get_string_id_value(i, k_display_group_column, &m_display_group);
        }
    }

    virtual long get_current_item_count_internal()
    {
        return m_native_count + 1 + (m_kbm_category >= 0 ? 1 : 0);
    }

    virtual bool get_string_id_value(long element, long column, long *value)
    {
        if (element < m_native_count)
            return c_gui_tag_datasource::get_string_id_value(element, column, value);
        if (element >= get_current_item_count_internal())
            return false;
        const long extra = element - m_native_count;
        if (extra == 0)
        {
            if (column == _string_id_name || column == _start_menu_string_display_name)
                *value = PORT_CONTROLS_RUMBLE_TITLE_ID;
            else if (column == k_display_group_column && m_display_group != NONE)
                *value = m_display_group;
            else if (column == _start_menu_string_description)
                *value = PORT_CONTROLS_RUMBLE_HINT_ID;
            else
                return false;
            return true;
        }
        if (extra == 1 && m_kbm_category >= 0)
        {
            if (column == _string_id_name || column == _start_menu_string_display_name)
                *value = PORT_SETTINGS_TITLE_ID + m_kbm_category;
            else if (column == _start_menu_string_screen_name)
                *value = PORT_SETTINGS_PANE_ID + m_kbm_category;
            else if (column == k_display_group_column && m_display_group != NONE)
                *value = m_display_group;
            else if (column == _start_menu_string_description)
                *value = PORT_SETTINGS_HINT_ID + m_kbm_category;
            else
                return false;
            return true;
        }
        return false;
    }

private:
    enum { k_display_group_column = 0x10012 };
    long m_native_count;
    long m_display_group;
    int m_kbm_category;
};

extern long g_port_list_extra_rows, g_port_list_extra_rows_name; // src/interfacelibxbox/c_gui_widget.cpp
static void pc_controls_add_scroll_indicators(c_gui_list_widget *list);

static long pc_pane_row_id(long base, int category, int row);

// A retail settings pane's list with a PC settings category's rows before (Voice Communication: Microphone) or after
// (Screen Settings: display, graphics, HUD, Reset PC Defaults) the tag's rows. A PC row names itself, its current value
// and hint by private string ids (PORT_PANE_ROW_*: category << 16 | row) the pane resolves (pc_pane_row_string); it opens
// no submenu: A steps it forward, Left / Right step it (pc_pane_row_input).
class c_pc_pane_rows_data : public c_gui_tag_datasource
{
public:
    c_pc_pane_rows_data(const c_gui_tag_datasource &source, int category, bool first) :
        c_gui_tag_datasource(source),
        m_native_count(c_gui_tag_datasource::get_current_item_count_internal()),
        m_display_group(NONE),
        m_category(category),
        m_rows(port_settings_row_count(category)),
        m_first(first),
        m_in_tag(false)
    {
        port_settings_prepare(category);
        in_tag guard(this);
        for (long i = 0; i < m_native_count && m_display_group == NONE; ++i)
            if (!c_gui_tag_datasource::get_string_id_value(i, k_display_group_column, &m_display_group))
                m_display_group = NONE;
    }

    virtual long get_current_item_count_internal()
    {
        return m_in_tag ? m_native_count : m_native_count + m_rows;
    }

    virtual bool get_string_id_value(long element, long column, long *value)
    {
        if (m_in_tag)
            return c_gui_tag_datasource::get_string_id_value(element, column, value);
        const long row = pc_row(element);
        if (row == NONE)
        {
            if (!native_ok(element))
                return false;
            in_tag guard(this);
            return c_gui_tag_datasource::get_string_id_value(native(element), column, value);
        }
        if (column == _string_id_name || column == _start_menu_string_display_name)
            *value = pc_pane_row_id(PORT_PANE_ROW_TITLE_ID, m_category, (int)row);
        else if (column == _string_id_description)
            *value = pc_pane_row_id(PORT_PANE_ROW_HINT_ID, m_category, (int)row);
        else if (column == k_display_group_column && m_display_group != NONE)
            *value = m_display_group;
        else
            return false;
        return true;
    }

    virtual bool get_integer_value(long element, long column, long *value)
    {
        if (m_in_tag)
            return c_gui_tag_datasource::get_integer_value(element, column, value);
        if (pc_row(element) != NONE || !native_ok(element))
            return false;
        in_tag guard(this);
        return c_gui_tag_datasource::get_integer_value(native(element), column, value);
    }

    virtual bool get_text_value(long element, long column, c_static_wchar_string<1024> *buffer)
    {
        if (m_in_tag)
            return c_gui_tag_datasource::get_text_value(element, column, buffer);
        if (pc_row(element) != NONE || !native_ok(element))
            return false;
        in_tag guard(this);
        return c_gui_tag_datasource::get_text_value(native(element), column, buffer);
    }

    virtual bool get_element(long element, void *buffer, long size)
    {
        if (m_in_tag)
            return c_gui_tag_datasource::get_element(element, buffer, size);
        if (pc_row(element) != NONE || !native_ok(element))
            return false;
        in_tag guard(this);
        return c_gui_tag_datasource::get_element(native(element), buffer, size);
    }

    virtual bool get_invoked_control(long element, long *control)
    {
        if (m_in_tag)
            return c_gui_tag_datasource::get_invoked_control(element, control);
        if (pc_row(element) != NONE || !native_ok(element))
            return false;
        in_tag guard(this);
        return c_gui_tag_datasource::get_invoked_control(native(element), control);
    }

private:
    // The tag datasource's own accessors call these virtuals with its handles (the tag's rows): passed straight on.
    struct in_tag
    {
        explicit in_tag(c_pc_pane_rows_data *data) : data(data), was(data->m_in_tag) { data->m_in_tag = true; }
        ~in_tag() { data->m_in_tag = was; }
        c_pc_pane_rows_data *data;
        bool was;
    };
    long pc_row(long element) const
    {
        if (element < 0)
            return NONE;
        const long row = m_first ? element : element - m_native_count;
        return row >= 0 && row < m_rows ? row : NONE;
    }
    long native(long element) const { return m_first ? element - m_rows : element; }
    bool native_ok(long element) const { return native(element) >= 0 && native(element) < m_native_count; }

    enum { k_display_group_column = 0x10012 };
    long m_native_count;
    long m_display_group;
    int m_category;
    long m_rows;
    bool m_first;
    bool m_in_tag;
};

// The screen's 0x1010f datasource (the start_menu_items list's rows) given the category's PC rows.
void pc_pane_add_rows(c_gui_screen_widget *screen, int category, bool first)
{
    long index = NONE;
    c_gui_data *data = screen->get_data(_start_menu_string_start_menu_game_items, &index);
    if (!data || index == NONE)
        return;
    c_gui_tag_datasource *tag = static_cast<c_gui_tag_datasource *>(data);
    void *memory = user_interface_malloc_tracked(sizeof(c_pc_pane_rows_data), 0, 0);
    if (!memory)
        return;
    screen->m_datasource[index] = new (memory) c_pc_pane_rows_data(*tag, category, first);
    tag->dispose();
    tag->~c_gui_tag_datasource();
    user_interface_free(tag);
}

// A PC row's string ids: base + category << 20 + row << 12, and for its value and hint a stamp of the text (12 bits
// of its hash): a text widget re-reads a string id only when it changes, so a value's id changes with its text
static bool pc_pane_row_of(long name, long base, int *category, int *row)
{
    if (name < base || name >= base + 0x01000000)
        return false;
    *category = (int)(((name - base) >> 20) & 0xf);
    *row = (int)(((name - base) >> 12) & 0xff);
    return true;
}

static long pc_pane_row_id(long base, int category, int row)
{
    long stamp = 0;
    port_settings_row item;
    if (base != PORT_PANE_ROW_TITLE_ID && port_settings_read(category, row, 0, 0, 0, &item))
    {
        unsigned long hash = 2166136261u;
        for (const char *c = base == PORT_PANE_ROW_VALUE_ID ? item.detail : item.hint; *c; ++c)
            hash = (hash ^ (unsigned char)*c) * 16777619u;
        stamp = (long)((hash ^ (hash >> 12) ^ (hash >> 24)) & 0xfff);
    }
    return base + ((long)category << 20) + ((long)row << 12) + stamp;
}

// The value / description the sidebar proxies answer for a PC row (by its name).
bool pc_pane_row_value(c_gui_data *base, long element, long value_name, long *value)
{
    long name = NONE;
    int category, row;
    if (element == NONE || !base || !base->get_string_id_value(element, _string_id_name, &name) ||
        !pc_pane_row_of(name, PORT_PANE_ROW_TITLE_ID, &category, &row))
        return false;
    if (value_name == _string_id_value)
        *value = pc_pane_row_id(PORT_PANE_ROW_VALUE_ID, category, row);
    else if (value_name == _string_id_description)
        *value = pc_pane_row_id(PORT_PANE_ROW_HINT_ID, category, row);
    else
        return false;
    return true;
}

// Upper case as the retail rows are, but for an x between digits (1920x1080).
static void pc_pane_upper(char *text)
{
    for (char *c = text; *c; ++c)
    {
        if (*c == 'x' && c > text && c[-1] >= '0' && c[-1] <= '9' && c[1] >= '0' && c[1] <= '9')
            continue;
        if (*c >= 'a' && *c <= 'z')
            *c = (char)(*c - 'a' + 'A');
    }
}

bool pc_pane_row_string(long id, c_static_wchar_string<1024> *text)
{
    int category, row;
    const char *field = 0;
    port_settings_row item;
    if (pc_pane_row_of(id, PORT_PANE_ROW_TITLE_ID, &category, &row))
    {
        if (!port_settings_read(category, row, 0, 0, 0, &item))
            return false;
        pc_pane_upper(item.text);
        field = item.text;
    }
    else if (pc_pane_row_of(id, PORT_PANE_ROW_VALUE_ID, &category, &row))
    {
        if (!port_settings_read(category, row, 0, 0, 0, &item))
            return false;
        pc_pane_upper(item.detail);
        field = item.detail;
    }
    else if (pc_pane_row_of(id, PORT_PANE_ROW_HINT_ID, &category, &row))
    {
        if (!port_settings_read(category, row, 0, 0, 0, &item))
            return false;
        field = item.hint;
    }
    if (!field)
        return false;
    ascii_string_to_wchar_string(field, text->m_string, 1024, 0);
    return true;
}

// The focused start_menu_items row's PC category and row, if it is one.
static bool pc_pane_focused_row(c_gui_screen_widget *screen, int *category, int *row)
{
    c_gui_list_widget *list = screen->get_child_list_widget(_start_menu_string_start_menu_items);
    c_gui_data *data = list ? list->get_data() : 0;
    if (!data || !list->within_focus_chain())
        return false;
    long name = NONE;
    return data->get_string_id_value(list->get_focused_element_handle(), _string_id_name, &name) &&
        pc_pane_row_of(name, PORT_PANE_ROW_TITLE_ID, category, row);
}

// A (forward) and Left / Right on a PC row.
bool pc_pane_row_input(c_gui_screen_widget *screen, const c_controller_input_message *message)
{
    const long type = message->get_event_type();
    int step = 0;
    if (type == _event_type_tab_left)
        step = -1;
    else if (type == _event_type_tab_right)
        step = 1;
    else if (type == _event_type_button_press && message->get_component() == 0) // A
        step = 1;
    int category, row;
    if (!step || !pc_pane_focused_row(screen, &category, &row))
        return false;
    port_settings_row item;
    if (port_settings_read(category, row, 0, 0, 0, &item) && item.id == PORT_ROW_RESET &&
        type != _event_type_button_press)
        return true; // Reset PC Defaults only on A
    port_settings_change(category, row, step);
    return true;
}

// A PC row that cannot change now (a launch option set it; the shader pack with one pack installed) greyed as the Mouse &
// Keyboard page greys one: its texts disabled. A list item is recycled as the list scrolls: one that greyed a PC row
// and now shows a retail row is enabled again.
static c_gui_widget *s_pc_dimmed_items[32];

static bool pc_pane_forget_dimmed(c_gui_widget *item, bool remember)
{
    for (int i = 0; i < 32; ++i)
        if (s_pc_dimmed_items[i] == item)
        {
            if (!remember)
                s_pc_dimmed_items[i] = 0;
            return true;
        }
    if (remember)
        for (int i = 0; i < 32; ++i)
            if (!s_pc_dimmed_items[i])
            {
                s_pc_dimmed_items[i] = item;
                break;
            }
    return false;
}

void pc_pane_dim_rows(c_gui_screen_widget *screen)
{
    c_gui_list_widget *list = screen->get_child_list_widget(_start_menu_string_start_menu_items);
    c_gui_data *data = list ? list->get_data() : 0;
    if (!data)
        return;
    for (c_gui_widget *child = list->get_children(); child; child = child->get_next())
    {
        if (child->get_type() != _gui_list_item_widget)
            continue;
        c_gui_list_item_widget *item = static_cast<c_gui_list_item_widget *>(child);
        long name = NONE;
        int category, row;
        port_settings_row setting;
        bool enabled;
        if (data->get_string_id_value(item->get_element_handle(), _string_id_name, &name) &&
            pc_pane_row_of(name, PORT_PANE_ROW_TITLE_ID, &category, &row) &&
            port_settings_read(category, row, 0, 0, 0, &setting))
        {
            enabled = setting.enabled != 0;
            pc_pane_forget_dimmed(item, !enabled);
        }
        else
        {
            if (!pc_pane_forget_dimmed(item, false))
                continue; // a retail row this never greyed
            enabled = true;
        }
        for (c_gui_widget *text = item->get_children(); text; text = text->get_next())
            if (text->get_type() == _gui_text_widget && text->get_enabled() != enabled)
                text->set_enabled(enabled);
    }
}

// The skins give a disabled tint only to a row's name: its value takes the name's colour (as on Mouse & Keyboard).
void pc_pane_tint_values(c_gui_screen_widget *screen)
{
    c_gui_list_widget *list = screen->get_child_list_widget(_start_menu_string_start_menu_items);
    if (!list)
        return;
    for (c_gui_widget *item = list->get_children(); item; item = item->get_next())
    {
        if (item->get_type() != _gui_list_item_widget)
            continue;
        c_gui_text_widget *label = 0, *value = 0;
        for (c_gui_widget *child = item->get_children(); child; child = child->get_next())
        {
            if (child->get_type() != _gui_text_widget || child->get_enabled())
                continue;
            c_gui_text_widget *text = static_cast<c_gui_text_widget *>(child);
            if (text->definition.string_list == _string_id_name ||
                text->definition.string_list == _start_menu_string_display_name)
                label = text;
            else if (text->definition.string_list == _string_id_value)
                value = text;
        }
        if (label && value)
            value->get_animated_state()->color = label->get_animated_state()->color;
    }
}

// Rows a list shows beyond its definition's in the Screen Settings and Game Controls panes (as the Mouse & Keyboard
// pane does on the Game Controls screen: port/probe/extra/start_menu_pc_settings.cpp), the description moved under
// them as far.
enum { k_pc_pane_extra_rows = 4 };

// A description moved once: the widget and where it went (a pane's widgets are made anew for each visit).
static struct { c_gui_widget *widget; float y0; } s_pc_moved_text[16];

static bool pc_pane_text_moved(c_gui_widget *widget)
{
    for (int i = 0; i < 16; ++i)
        if (s_pc_moved_text[i].widget == widget &&
            s_pc_moved_text[i].y0 == widget->get_core_definition()->authored_bounds.y0)
            return true;
    return false;
}

static void pc_pane_shift_text(c_gui_widget *widget, float shift)
{
    s_runtime_core_widget_definition *core = widget->get_core_definition();
    real_rectangle2d &bounds = core->authored_bounds;
    bounds.y0 += shift;
    bounds.y1 += shift;
    static int s_next;
    s_pc_moved_text[s_next].widget = widget;
    s_pc_moved_text[s_next].y0 = bounds.y0;
    s_next = (s_next + 1) % 16;
    core->current_bounds = bounds;
    scale_and_position_rectangle_for_display_resolution(_gui_text_widget, &core->current_bounds,
        static_cast<e_widget_anchoring>(core->unknown));
}

// Screen Settings: the description (a text widget showing the focused row's, "<display_setting_description>") is found by
// what it shows, outside the lists. Authored under the tag's two rows, it moves down as many rows as the list shows
// beyond them, keeping its gap under the last.
static c_gui_text_widget *pc_pane_find_text(c_gui_widget *parent, const wchar_t *text)
{
    for (c_gui_widget *child = parent->get_children(); child; child = child->get_next())
    {
        const e_gui_widget_type type = child->get_type();
        if (type == _gui_list_widget || type == _gui_list_item_widget)
            continue;
        if (type == _gui_text_widget)
        {
            c_gui_text_widget *widget = static_cast<c_gui_text_widget *>(child);
            const wchar_t *shown = widget->get_text();
            if (shown)
            {
                long i = 0;
                while (shown[i] && shown[i] == text[i])
                    ++i;
                if (shown[i] == text[i])
                    return widget;
            }
            continue;
        }
        if (c_gui_text_widget *found = pc_pane_find_text(child, text))
            return found;
    }
    return 0;
}

static void pc_pane_move_focused_description(c_start_menu_pane_screen_widget *screen, c_gui_list_widget *list, long slots,
    float step, bool from_among_rows)
{
    c_gui_data *data = list->get_data();
    long description = NONE;
    if (!data || !data->get_string_id_value(list->get_focused_element_handle(), _string_id_description, &description))
        return;
    c_static_wchar_string<1024> text;
    if (!screen->get_string_by_string_id(description, &text) || !text.m_string[0])
        return;
    c_gui_text_widget *help = pc_pane_find_text(screen, text.m_string);
    if (!help || pc_pane_text_moved(help))
        return;
    long rows = k_pc_pane_extra_rows; // Game Controls: authored under the tag's rows
    if (from_among_rows)
    {
        // Screen Settings: authored under its two retail rows
        const long native_rows = data->get_current_item_count() - port_settings_row_count(PORT_SETTINGS_CATEGORY_SCREEN);
        if (native_rows <= 0 || slots <= native_rows)
            return;
        rows = slots - native_rows;
    }
    pc_pane_shift_text(help, step * (float)rows);
}

void pc_pane_move_description(c_start_menu_pane_screen_widget *screen, bool from_among_rows)
{
    c_gui_list_widget *list = screen->get_child_list_widget(_start_menu_string_start_menu_items);
    if (!list)
        return;
    c_gui_widget *first = 0, *second = 0;
    long count = 0;
    for (c_gui_widget *item = list->get_children(); item; item = item->get_next())
    {
        if (item->get_type() != _gui_list_item_widget)
            continue;
        if (count == 0)
            first = item;
        else if (count == 1)
            second = item;
        count++;
    }
    if (count <= k_pc_pane_extra_rows + 1 || !first || !second)
        return;
    // list items are siblings: their authored bounds share a frame
    const float step = second->get_core_definition()->authored_bounds.y0 - first->get_core_definition()->authored_bounds.y0;
    if (step <= 0.0f)
        return;
    if (from_among_rows)
    {
        pc_pane_move_focused_description(screen, list, count, step, true);
        return;
    }
    // Game Controls: the focused row's display group shows its description in the group's first text widget (update()
    // writes the PC rows' there too), authored under the tag's rows. It moves down by the rows shown beyond those,
    // to keep its gap under the last row.
    c_gui_group_widget *group =
        screen->m_current_display_group_widgets[c_start_menu_pane_screen_widget::_display_group_type_group];
    c_gui_widget *help = group ? gui_widget_find_child_by_name(group, _gui_text_widget) : 0;
    c_gui_data *data = list->get_data();
    if (!help || !data || pc_pane_text_moved(help))
        return;
    long shown = data->get_current_item_count();
    if (shown > count)
        shown = count;
    const long beyond = shown - (count - k_pc_pane_extra_rows);
    if (beyond > 0)
        pc_pane_shift_text(help, step * (float)beyond);
}

void pc_pane_reload_with_extra_rows(c_gui_screen_widget *screen)
{
    g_port_list_extra_rows = k_pc_pane_extra_rows;
    g_port_list_extra_rows_name = _start_menu_string_start_menu_items;
    screen->c_gui_screen_widget::reload_assets();
    g_port_list_extra_rows = 0;
    g_port_list_extra_rows_name = -1;
}
#endif

typedef bool (*t_magic_string_callback)(void *context, wchar_t *output, long capacity);

typedef c_static_wchar_string<1024> s_start_menu_settings_text;

static bool parse_xml_joystick_layout(void *widget, wchar_t *buffer, long buffer_length);
static bool parse_xml_button_layout(void *widget, wchar_t *buffer, long buffer_length);
// @address 0x489948 ?get_any_responding_controller@c_gui_widget@@QBA?AW4e_controller_index@@XZ
// @address 0x1b7030 ?in_use@c_controller_interface@@QBA_NXZ
// @address 0x4e2de8 ?set_focused_datasource_element_from_value@c_gui_list_widget@@QAA_NJJ_N@Z
// @address 0x4b92e0 ?get_string_id_value@c_settings_controls_sidebar_items_datasource@@UAA_NJJPAJ@Z
// @address 0x4b99e8 ?parse_xml_controller_setting@@YA_NPAVc_gui_screen_widget@@PA_WJJJ@Z

static __forceinline c_gui_data *start_menu_settings_find_data(c_gui_screen_widget *screen, int name, int *index)
{
    for (int datasource_index = 0; datasource_index < screen->m_datasource_count; ++datasource_index)
    {
        if (screen->m_datasource[datasource_index]->m_name == name)
        {
            if (index)
                *index = datasource_index;
            return (c_gui_data *)screen->m_datasource[datasource_index];
        }
    }
    return 0;
}

bool c_settings_controls_sidebar_items_datasource::get_string_id_value(long element,
                                                                       long value_name, long *value)
{
    bool result = false;
    if (element != -1 && value_name == _string_id_value)
    {
        long name = -1;
        c_gui_data *base = this->get_base_datasource();
        if (base->get_string_id_value(element, _string_id_name, &name))
        {
#if !defined(_XBOX) || defined(__clang__)
            if (name == PORT_CONTROLS_RUMBLE_TITLE_ID)
            {
                *value = port_settings_controller_rumble_enabled() ? PORT_CONTROLS_RUMBLE_ON_ID : PORT_CONTROLS_RUMBLE_OFF_ID;
                return true;
            }
#endif
            c_gui_data *data = start_menu_settings_find_data(this->screen, (int)name, 0);
            if (data)
            {
                long setting = -1;
                switch (name)
                {
                case _string_id_look_inversion:
                    setting = this->profile->get_controller_look_inverted();
                    break;
                case _string_id_look_sensitivity:
                    setting = this->profile->controls.unknown_setting_1c;
                    break;
                case _string_id_look_centering:
                    setting = ((this->profile->flags >> 2) & 1) != 0;
                    break;
                case _string_id_crouch_lock:
                    setting = ((this->profile->flags >> 3) & 1) != 0;
                    break;
                case _string_id_joystick_layout:
                    setting = this->profile->get_joystick_preset();
                    break;
                case _string_id_button_layout:
                    setting = this->profile->get_button_preset();
                    break;
                }
                for (int item = data->get_first_element_handle(); item != -1;
                     item = data->get_next_element_handle(item))
                {
                    long integer = -1;
                    if (data->get_integer_value(item, _string_id_value, &integer) && integer == setting)
                    {
                        long string_id = -1;
                        if (data->get_string_id_value(item, _string_id_name, &string_id))
                        {
                            *value = string_id;
                            result = true;
                        }
                        break;
                    }
                }
            }
        }
        result = true;
    }
    else
    {
        c_gui_data *base = this->get_base_datasource();
        result = base->get_string_id_value(element, value_name, (long *)value);
    }
    return result;
}

__forceinline bool start_menu_settings_get_inversion(const XUSER_DATA *d)
{
    bool result;
    if (d->type == 1)
        result = (unsigned long)d->nData != 0;
    else
        result = false;
    return result;
}
__forceinline bool start_menu_settings_get_auto_center(const XUSER_DATA *d)
{
    bool result;
    if (d->type == 1)
        result = (unsigned long)d->nData != 0;
    else
        result = false;
    return result;
}
__forceinline long start_menu_settings_get_sensitivity(const XUSER_DATA *d)
{
    long result;
    if (d->type == 1)
    {
        switch ((unsigned long)d->nData)
        {
        case 0:
            result = 1;
            break;
        case 1:
            result = 0;
            break;
        case 2:
            result = 3;
            break;
        default:
            result = 1;
            break;
        }
    }
    else
        result = 1;
    return result;
}
__forceinline long start_menu_settings_get_difficulty(const XUSER_DATA *d)
{
    long result;
    if (d->type == 1)
    {
        switch ((unsigned long)d->nData)
        {
        case 0:
            result = 2;
            break;
        case 1:
            result = 0;
            break;
        case 2:
            result = 7;
            break;
        default:
            result = 2;
            break;
        }
    }
    else
        result = 2;
    return result;
}

// @address 0x24684 g_xenon_profile_setting_ids
// @address 0x4a5398 player_profile_interface_apply_global_settings
extern "C" void player_profile_interface_apply_global_settings(
    c_player_profile_interface *p, const start_menu_settings_result *settings,
    const unsigned long *setting_ids, int count)
{
 if(settings->count==14) {
  for(long i=0;i<14;i++) {
   const XUSER_PROFILE_SETTING *setting=&settings->settings[i];
   if(setting->source==1) {
    const XUSER_DATA *d=&setting->data;
    switch(g_xenon_profile_setting_ids[i]) {
     case XPROFILE_GAMER_YAXIS_INVERSION: { bool value=start_menu_settings_get_inversion(d); p->set_controller_look_inverted(value,false); break; }
     case XPROFILE_OPTION_VOICE_THRU_SPEAKERS: p->set_voice_mask(voice_mask_none, false); break;
     case XPROFILE_GAMER_DIFFICULTY: { long value=start_menu_settings_get_sensitivity(d); p->set_look_sensitivity((e_look_sensitivity)value,false); break; }
     case XPROFILE_GAMER_CONTROL_SENSITIVITY: { long value=start_menu_settings_get_difficulty(d); p->set_unknown_setting_1c((int)value,false); break; }
     case XPROFILE_GAMER_ACTION_AUTO_CENTER: { bool value=start_menu_settings_get_auto_center(d); p->set_controller_flight_inverted(value,false); break; }
    }
   }
  }
 }
}

// 0x4b9518
// @address 0x4b9518 ?initialize@c_start_menu_settings_controls@@UAAXXZ
void c_start_menu_settings_controls::initialize()
{
    c_gui_screen_widget::initialize();
    add_game_tag_parser(new(0, 0, _ui_allocation_marker_dummy)
        c_magic_string_game_tag_parser(L"<joystick-layout-description", this, parse_xml_joystick_layout));
    add_game_tag_parser(new(0, 0, _ui_allocation_marker_dummy) c_magic_string_game_tag_parser(L"<button-layout-description", this, parse_xml_button_layout));
}

bool parse_xml_controller_setting(c_gui_screen_widget *screen, wchar_t *buffer, long buffer_length, long name, long value)
{
    bool result = false;
    long string_id;
    c_gui_data *data = 0;
    for (int datasource_index = 0; datasource_index < screen->m_datasource_count; ++datasource_index)
    {
        if (screen->m_datasource[datasource_index]->get_name() == name)
        {
            data = (c_gui_data *)screen->m_datasource[datasource_index];
            break;
        }
    }
    if (data)
    {
        for (int item = data->get_first_element_handle(); item != -1; item = data->get_next_element_handle(item))
        {
            long integer = -1;
            if (data->get_integer_value(item, _string_id_value, &integer) && integer == value)
            {
                if (data->get_string_id_value(item, _string_id_description, &string_id))
                {
                    s_start_menu_settings_text text;
                    if (screen->get_string_by_string_id(string_id, &text))
                    {
                        unsigned int count = buffer_length;
                        if (count > 1024)
                        {
                            count = 1024;
                        }
                        ustrnzcpy(buffer, text.m_string, count);
                        result = true;
                        break;
                    }
                }
            }
        }
    }
    return result;
}

// 0x4b9b70
// @address 0x4b9b70 ?parse_xml_button_layout@@YA_NPAXPA_WJ@Z
static bool parse_xml_button_layout(void *widget, wchar_t *buffer, long buffer_length)
{
    e_controller_index controller_index = ((c_gui_widget *)widget)->get_any_responding_controller();
    bool result = false;
    if (controller_index >= 0 && controller_index < 4 && controller_get(controller_index)->in_use())
    {
        c_player_profile_interface *profile = controller_get(controller_index)->get_player_profile_interface();
        result = parse_xml_controller_setting((c_gui_screen_widget *)widget, buffer, buffer_length, _string_id_button_layout, profile->get_button_preset());
    }
    return result;
}

// 0x4b9bf0
// @address 0x4b9bf0 ?parse_xml_joystick_layout@@YA_NPAXPA_WJ@Z
static bool parse_xml_joystick_layout(void *widget, wchar_t *buffer, long buffer_length)
{
    e_controller_index controller_index = ((c_gui_widget *)widget)->get_any_responding_controller();
    bool result = false;
    if (controller_index >= 0 && controller_index < 4 && controller_get(controller_index)->in_use())
    {
        c_player_profile_interface *profile = controller_get(controller_index)->get_player_profile_interface();
        result = parse_xml_controller_setting((c_gui_screen_widget *)widget, buffer, buffer_length, _string_id_joystick_layout, profile->get_joystick_preset());
    }
    return result;
}


// 0x4ba030
// @address 0x4ba030 ?initialize@c_start_menu_settings_appearance@@UAAXXZ
void c_start_menu_settings_appearance::initialize()
{
    c_gui_screen_widget::initialize();
    add_game_tag_parser(new(0, 0, _ui_allocation_marker_dummy) c_magic_string_game_tag_parser(L"<service-tag", this, parse_xml_profile_name));
    add_game_tag_parser(new (0, 0, _ui_allocation_marker_dummy) c_magic_string_game_tag_parser(
        L"<gender", this, (t_magic_string_callback)parse_xml_crouch_lock_description));
}

// 0x4ba8b0
// @address 0x4ba8b0 ?handle_dialog_result@c_start_menu_settings_appearance@@UAA_NPBVc_dialog_result_message@@@Z
bool c_start_menu_settings_appearance::handle_dialog_result(const c_dialog_result_message *message)
{
    bool handled = false;
    if (message->get_dialog_name() == 0x30007)
    {
        c_player_profile_interface *profile =
            controller_get((e_controller_index)message->get_controller())->get_player_profile_interface();
        if (message->get_dialog_result() == _gui_dialog_choice_first)
        {
            profile->set_controller_crouch_lock_enabled(false, true);
        }
        else if (message->get_dialog_result() == _gui_dialog_choice_second)
        {
            profile->set_controller_crouch_lock_enabled(true, true);
        }
        handled = true;
    }
    if (!handled)
    {
        handled = false;
        if (message->get_dialog_name() == _user_interface_utilities_string_need_to_select_storage_device_to_save)
        {
            if (message->get_dialog_result() == _gui_dialog_choice_first)
            {
                content_catalogue_display_device_selection_guide_interface((e_controller_index)message->get_controller());
            }
            handled = true;
        }
    }
    return handled;
}

// @address 0x4ba970 parse_xml_profile_name
extern "C" bool parse_xml_profile_name(void *context, wchar_t *output, long capacity)
{
    bool result = false;
    wchar_t text[256];
    text[0] = 0;
    e_controller_index controller = ((c_gui_widget *)context)->get_any_responding_controller();
    c_player_profile_interface *profile = controller_get(controller)->get_player_profile_interface();
    if (profile)
    {
        ((c_static_wchar_string<256> *)text)->set(profile->customization.desired_service_tag);
        unsigned int count = capacity;
        if (count > 256)
        {
            count = 256;
        }
        ustrnzcpy(output, text, count);
        result = true;
    }
    return result;
}

// 0x4ba9f0
// @address 0x4ba9f0 parse_xml_crouch_lock_description
extern "C" bool parse_xml_crouch_lock_description(void *context, wchar_t *output, long capacity)
{
    bool result = false;
    s_start_menu_settings_text text;
    e_controller_index controller = ((c_gui_widget *)context)->get_any_responding_controller();
    c_player_profile_interface *profile = controller_get(controller)->get_player_profile_interface();
    if (profile)
    {
        long string_id = profile->get_controller_crouch_lock_enabled() ? _string_id_female : _string_id_male;
        c_gui_screen_widget *screen = (c_gui_screen_widget *)context;
        result = screen->get_string_by_string_id(string_id, &text);
        if (result)
        {
            unsigned int count = capacity;
            if (count > 1024)
            {
                count = 1024;
            }
            ustrnzcpy(output, text.m_string, count);
        }
    }
    return result;
}

// @address 0x522a0 ??_7c_settings_controls_sidebar_items_datasource@@6B@
// @address 0x4c0ee0 ??_Gc_settings_controls_sidebar_items_datasource@@UAAPAXI@Z
// @address 0x4c0ee0 ??_Ec_settings_controls_sidebar_items_datasource@@UAAPAXI@Z

// @address 0x4b92c0 ?get_column_names@c_settings_controls_sidebar_items_datasource@@UAAXQAJPAJ@Z
void c_settings_controls_sidebar_items_datasource::get_column_names(long *const column_names, long *column_count)
{
    *column_count = 0;
    column_names[*column_count] = _string_id_value;
    ++*column_count;
}

#if !defined(_XBOX) || defined(__clang__)
static void pc_controls_add_scroll_indicators(c_gui_list_widget *list)
{
    if (list->get_more_items_preceeding_indicator() || list->get_more_items_following_indicator())
        return;
    // The Emblem picker has Start Menu's vertical scroll arrow art and animations.
    const s_tag_block *groups = port_get_screen_widget_groups(_start_menu_string_start_menu_settings_appearance_emblem);
    if (!groups)
        return;
    const s_group_widget_block *group = static_cast<const s_group_widget_block *>((void *)groups->address);
    for (long i = 0; i < groups->count; ++i)
    {
        const s_group_widget_definition *definition = &group[i].definition;
        if (!definition->list_widgets.count && group[i].group_widget_template.index != NONE)
            definition = TAG_GET('grup', s_group_widget_definition, group[i].group_widget_template.index);
        const s_list_widget_block *blocks = static_cast<const s_list_widget_block *>((void *)definition->list_widgets.address);
        for (long j = 0; j < definition->list_widgets.count; ++j)
        {
            const s_list_widget_definition *donor = &blocks[j].definition;
            if (donor->previous.index == NONE && blocks[j].list_widget_template.index != NONE)
                donor = TAG_GET('lst3', s_list_widget_definition, blocks[j].list_widget_template.index);
            if (donor->previous.index == NONE || donor->next.index == NONE)
                continue;
            list->m_definition.more_items_preceeding_bitmap_index = donor->previous.index;
            list->m_definition.more_items_following_bitmap_index = donor->next.index;
            list->create_and_add_additional_items_indicators_bitmaps();
            for (c_gui_widget *item = list->get_children(); item; item = item->get_next())
            {
                if (item->get_type() != _gui_list_item_widget)
                    continue;
                const long index = static_cast<c_gui_list_item_widget *>(item)->get_list_item_index();
                c_gui_bitmap_widget *indicator = index == 0 ? list->get_more_items_preceeding_indicator() :
                    index == list->get_item_count(false) - 1 ? list->get_more_items_following_indicator() : 0;
                c_gui_widget *bar = gui_widget_find_child_by_name(item, _gui_bitmap_widget);
                if (!bar || !indicator)
                    continue;
                s_runtime_core_widget_definition *core = indicator->get_core_definition();
                const real_rectangle2d &row = bar->get_core_definition()->authored_bounds;
                real_rectangle2d &bounds = core->authored_bounds;
                const float width = bounds.x1 - bounds.x0, height = bounds.y1 - bounds.y0;
                bounds.x0 = row.x1 + width * 0.25f;
                bounds.y0 = (row.y0 + row.y1 - height) * 0.5f;
                bounds.x1 = bounds.x0 + width;
                bounds.y1 = bounds.y0 + height;
                core->current_bounds = bounds;
                scale_and_position_rectangle_for_display_resolution(_gui_bitmap_widget, &core->current_bounds,
                    static_cast<e_widget_anchoring>(core->unknown));
            }
            return;
        }
    }
}

// Scroll arrows for a pane whose start_menu_items list has more rows than it shows.
void pc_pane_add_scroll_indicators(c_gui_screen_widget *screen)
{
    c_gui_list_widget *list = screen->get_child_list_widget(_start_menu_string_start_menu_items);
    if (list && list->get_data() && list->get_data()->get_current_item_count() > list->get_item_count(false))
        pc_controls_add_scroll_indicators(list);
}
#endif

// @address 0x4b9600 ?initialize_datasource@c_start_menu_settings_controls@@UAAXXZ
void c_start_menu_settings_controls::initialize_datasource()
{
    c_gui_screen_widget::initialize_datasource();
    e_controller_index controller = get_any_responding_controller();
    if ((unsigned int)controller <= 3 && controller_get(controller)->in_use())
    {
        long index = -1;
        c_gui_data *widget = (c_gui_data *)get_data(_start_menu_string_start_menu_game_items, &index);
        if (widget != 0)
        {
#if !defined(_XBOX) || defined(__clang__)
            c_gui_tag_datasource *tag = static_cast<c_gui_tag_datasource *>(widget);
            void *pc_memory = user_interface_malloc_tracked(sizeof(c_pc_start_menu_controls_data), 0, 0);
            if (pc_memory != 0)
            {
                m_datasource[index] = new (pc_memory) c_pc_start_menu_controls_data(*tag);
                tag->dispose();
                tag->~c_gui_tag_datasource();
                user_interface_free(tag);
                widget = m_datasource[index];
            }
#endif
            void *memory = user_interface_malloc_tracked(sizeof(c_settings_controls_sidebar_items_datasource), 0, 0);
            if (memory != 0)
            {
                c_settings_controls_sidebar_items_datasource *datasource = new (memory)
                    c_settings_controls_sidebar_items_datasource(
                        widget, controller_get(controller)->get_player_profile_interface(), this);
                if (datasource->initialize())
                {
                    m_datasource[m_datasource_count] = datasource;
                    m_datasource_count++;
#if !defined(_XBOX) || defined(__clang__)
                    c_gui_list_widget *list = get_child_list_widget(_start_menu_string_start_menu_items);
                    if (list && datasource->get_current_item_count() > list->get_item_count(false))
                        pc_controls_add_scroll_indicators(list);
#endif
                    return;
                }
                datasource->~c_settings_controls_sidebar_items_datasource();
                user_interface_free(datasource);
            }
        }
    }
}

#if !defined(_XBOX) || defined(__clang__)
bool c_start_menu_settings_controls::get_string_by_string_id(long id, c_static_wchar_string<1024> *text)
{
    const char *label = 0;
    if (id == PORT_CONTROLS_RUMBLE_TITLE_ID)
        label = "CONTROLLER RUMBLE";
    else if (id == PORT_CONTROLS_RUMBLE_ON_ID)
        label = "ON";
    else if (id == PORT_CONTROLS_RUMBLE_OFF_ID)
        label = "OFF";
    else if (id == PORT_CONTROLS_RUMBLE_HINT_ID)
        label = port_settings_controller_rumble_locked()
            ? "Enables or disables vibration on all connected controllers. Locked by ODST_CONTROLLER_RUMBLE."
            : "Enables or disables vibration on all connected controllers.";
    else if (id >= PORT_SETTINGS_TITLE_ID)
    {
        int count = 0;
        const port_settings_category *categories = port_settings_categories(&count);
        const bool hint = id >= PORT_SETTINGS_HINT_ID;
        const long category = id - (hint ? PORT_SETTINGS_HINT_ID : PORT_SETTINGS_TITLE_ID);
        if (category >= 0 && category < count)
            label = hint ? categories[category].hint
                         : (categories[category].has_bindings ? "MOUSE & KEYBOARD" : categories[category].title);
    }
    if (label != 0)
    {
        ascii_string_to_wchar_string(label, text->m_string, 1024, 0);
        return true;
    }
    return c_gui_screen_widget::get_string_by_string_id(id, text);
}

void c_start_menu_settings_controls::reload_assets()
{
    pc_pane_reload_with_extra_rows(this);
}

void c_start_menu_settings_controls::update(unsigned long current_milliseconds)
{
    c_start_menu_pane_screen_widget::update(current_milliseconds);
    pc_pane_move_description(this, false);
    c_gui_list_widget *list = get_child_list_widget(_start_menu_string_start_menu_items);
    c_gui_group_widget *group = m_current_display_group_widgets[_display_group_type_group];
    long hint = NONE;
    if (list && group && list->get_data() &&
        list->get_data()->get_string_id_value(list->get_focused_element_handle(), _start_menu_string_description, &hint) &&
        (hint == PORT_CONTROLS_RUMBLE_HINT_ID || hint >= PORT_SETTINGS_HINT_ID))
    {
        c_gui_text_widget *description = static_cast<c_gui_text_widget *>(gui_widget_find_child_by_name(group, _gui_text_widget));
        if (description)
            description->set_text_from_string_id(this, hint);
    }
}

bool c_start_menu_settings_controls::handle_list_item_chosen(
    const c_controller_input_message *message, long list, c_gui_list_item_widget *item, c_gui_data *data)
{
    long choice = NONE;
    if (list == _start_menu_string_start_menu_items && data &&
        data->get_string_id_value(item->get_element_handle(), _string_id_name, &choice) &&
        choice == PORT_CONTROLS_RUMBLE_TITLE_ID)
    {
        port_settings_toggle_controller_rumble();
        return true;
    }
    return c_start_menu_pane_screen_widget::handle_list_item_chosen(message, list, item, data);
}
#endif

// @address 0x4b9918 ?submenu_invoked@c_start_menu_settings_controls@@UAAXPAVc_gui_list_widget@@@Z
void c_start_menu_settings_controls::submenu_invoked(c_gui_list_widget *list_widget)
{
    e_controller_index controller_index = get_any_responding_controller();
    if ((unsigned int)controller_index <= 3 && controller_get(controller_index)->in_use())
    {
        c_player_profile_interface *profile = controller_get(controller_index)->get_player_profile_interface();
        long name = list_widget->m_name;
        long value;
        if (name <= _string_id_look_centering)
        {
            if (name != _string_id_look_centering)
            {
                if (name != _string_id_look_sensitivity)
                {
                    if (name != _string_id_look_inversion)
                        return;
                    value = (unsigned char)(profile->flags & 1);
                }
                else
                {
                    value = profile->controls.unknown_setting_1c;
                }
            }
            else
            {
                value = (unsigned char)(((unsigned int)profile->flags >> 2) & 1);
            }
        }
        else
        {
            if (name != _string_id_crouch_lock)
                return;
            value = (unsigned char)(((unsigned int)profile->flags >> 3) & 1);
        }
        if (value != -1)
            list_widget->set_focused_datasource_element_from_value(_string_id_value, value, false);
    }
}

// 0x4bd850
// @address 0x4bd850 ?initialize@c_start_menu_settings_voice@@UAAXXZ
void c_start_menu_settings_voice::initialize()
{
    c_gui_screen_widget::initialize();
    add_game_tag_parser(new (0, 0, _ui_allocation_marker_dummy)
            c_magic_string_game_tag_parser(L"<voice_setting_description", this, parse_xml_appearance_description));
}

// @address 0x52c10 ??_7c_settings_voice_sidebar_items_datasource@@6B@
// @address 0x4c0ee0 ??_Gc_settings_voice_sidebar_items_datasource@@UAAPAXI@Z
// @address 0x4c0ee0 ??_Ec_settings_voice_sidebar_items_datasource@@UAAPAXI@Z

// @address 0x4b92c0 ?get_column_names@c_settings_voice_sidebar_items_datasource@@UAAXQAJPAJ@Z
void c_settings_voice_sidebar_items_datasource::get_column_names(long *const column_names, long *column_count)
{
    *column_count = 0;
    column_names[*column_count] = _string_id_value;
    ++*column_count;
}

// @address 0x4bd600 ?get_string_id_value@c_settings_voice_sidebar_items_datasource@@UAA_NJJPAJ@Z
bool c_settings_voice_sidebar_items_datasource::get_string_id_value(long element, long value_name, long *value)
{
#if !defined(_XBOX) || defined(__clang__)
    if (pc_pane_row_value(m_base_datasource, element, value_name, value))
        return true;
#endif
    bool result = false;
    if (element != -1 && (value_name == _string_id_value || value_name == _string_id_description))
    {
        long name = -1;
        if (m_base_datasource->get_string_id_value(element, _string_id_name, &name))
        {
            c_gui_data *data = start_menu_settings_find_data(screen, (int)name, 0);
            if (data)
            {
                long setting = -1;
                switch (name)
                {
                case _string_id_voice_mute:
                    setting = profile->voice.voice_output_setting;
                    break;
                case _string_id_voice_proximity:
                    setting = profile->voice.voice_mask;
                    break;
                case _string_id_voice_matchmaking:
                    setting = profile->voice.unknown_setting_104;
                    break;
                case _string_id_voice_guide:
                    setting = profile->voice.xbox_voice_muted ? 0 : profile->voice.xbox_voice_output_setting + 1;
                    break;
                }
                for (int item = data->get_first_element_handle(); item != -1; item = data->get_next_element_handle(item))
                {
                    long integer = -1;
                    if (data->get_integer_value(item, _string_id_value, &integer) && integer == setting)
                    {
                        long string_id = -1;
                        if (data->get_string_id_value(item, value_name == _string_id_value ? _string_id_name : _string_id_description, &string_id))
                        {
                            *value = string_id;
                            result = true;
                        }
                        break;
                    }
                }
            }
        }
    }
    else
    {
        result = m_base_datasource->get_string_id_value(element, value_name, value);
    }
    return result;
}

// 0x4bdce8
// @address 0x4bdce8 ?submenu_invoked@c_start_menu_settings_voice@@UAAXPAVc_gui_list_widget@@@Z
void c_start_menu_settings_voice::submenu_invoked(c_gui_list_widget *list_widget)
{
    e_controller_index controller_index = get_any_responding_controller();
    if ((unsigned int)controller_index > 3)
    {
        return;
    }
    if (!controller_get(controller_index)->in_use())
    {
        return;
    }
    c_player_profile_interface *profile = controller_get(controller_index)
        ->get_player_profile_interface();
    long value;
    switch (list_widget->m_name)
    {
    case _string_id_voice_mute:
        value = profile->voice.voice_output_setting;
        break;
    case _string_id_voice_matchmaking:
        value = profile->voice.unknown_setting_104;
        break;
    case _string_id_voice_proximity:
        value = profile->voice.voice_mask;
        break;
    default:
        return;
    }
    if (value != -1)
    {
        list_widget->set_focused_datasource_element_from_value(_string_id_value, value, false);
    }
}

// 0x4bd9f0
// @address 0x4bd9f0 ?update@c_start_menu_settings_voice@@UAAXK@Z
void c_start_menu_settings_voice::update(unsigned long current_milliseconds)
{
    c_start_menu_pane_screen_widget::update(current_milliseconds);
#if !defined(_XBOX) || defined(__clang__)
    pc_pane_dim_rows(this);
#endif
    c_player_profile_interface *profile = (c_player_profile_interface *)controller_get(
        get_any_responding_controller())
                                                        ->get_player_profile_interface();
    bool muted_visible = profile->voice.xbox_voice_muted && profile->voice.voice_output_setting == 0;
    long output_setting = profile->voice.xbox_voice_output_setting;
    bool mask_visible = output_setting == 2 || (output_setting == 1 && profile->voice.voice_mask == 1);
    c_gui_widget *muted_text = get_child_widget(_gui_text_widget, _string_id_voice_guide_mismatch_muted);
    if (muted_text != 0)
        muted_text->set_visible(muted_visible);
    // match: 0x4bd9f0: the reference binding passes the byte to set_visible without a clrlwi
    const bool &mask_shown = !muted_visible && mask_visible;
    c_gui_widget *mask_text = get_child_widget(_gui_text_widget, _string_id_voice_guide_mismatch_proximity);
    if (mask_text != 0)
        mask_text->set_visible(mask_shown);
}

// 0x4bed18
// @address 0x4bed18 ?update_pending_value@c_start_menu_settings_display@@AAAXXZ
void c_start_menu_settings_display::update_pending_value()
{
    if (m_pending_value != -1)
    {
        get_any_responding_controller();
        long value = global_preferences_get_brightness_setting();
        long old_value = m_pending_value;
        if (value != old_value && old_value >= 0)
        {
            player_profile_set_global_value(old_value);
        }
        m_pending_value = -1;
    }
}

// 0x4bed78
// @address 0x4bed78 ?update@c_start_menu_settings_display@@UAAXK@Z
#if !defined(_XBOX) || defined(__clang__)
void c_start_menu_settings_display::reload_assets()
{
    pc_pane_reload_with_extra_rows(this);
}

bool c_start_menu_settings_display::get_string_by_string_id(long id, c_static_wchar_string<1024> *text)
{
    return pc_pane_row_string(id, text) || c_gui_screen_widget::get_string_by_string_id(id, text);
}

bool c_start_menu_settings_voice::get_string_by_string_id(long id, c_static_wchar_string<1024> *text)
{
    return pc_pane_row_string(id, text) || c_gui_screen_widget::get_string_by_string_id(id, text);
}

void c_start_menu_settings_display::update_render_state(unsigned long current_milliseconds)
{
    c_start_menu_pane_screen_widget::update_render_state(current_milliseconds);
    pc_pane_tint_values(this);
}

void c_start_menu_settings_voice::update_render_state(unsigned long current_milliseconds)
{
    c_start_menu_pane_screen_widget::update_render_state(current_milliseconds);
    pc_pane_tint_values(this);
}
#endif

void c_start_menu_settings_display::update(unsigned long current_milliseconds)
{
    c_start_menu_pane_screen_widget::update(current_milliseconds);
#if !defined(_XBOX) || defined(__clang__)
    pc_pane_move_description(this, true);
    pc_pane_dim_rows(this);
    // The focused row's pictures (Brightness: the reference image) over the PC rows now under them: drawn after the
    // list (a bitmap's depth bias; the window manager sorts equal depths by it).
    if (c_gui_group_widget *group = m_current_display_group_widgets[_display_group_type_group])
        for (c_gui_widget *child = group->get_children(); child; child = child->get_next())
            if (child->get_type() == _gui_bitmap_widget && child->get_core_definition()->font < 0x100)
                child->get_core_definition()->font = 0x100;
#endif
    if (!m_suppress_focus)
    {
        c_gui_widget *focused = m_focused_widget;
        if (focused != 0 && focused->m_type == _gui_list_item_widget)
        {
            c_gui_list_widget *list = (c_gui_list_widget *)gui_widget_get_parent_list_widget(focused);
            if (list != 0)
            {
                c_gui_data *data = list->get_data();
                if (list->m_name == _start_menu_string_display_brightness)
                {
                    long value;
                    if (data->get_integer_value(list->get_focused_element_handle(), _string_id_value, &value))
                    {
                        get_any_responding_controller();
                        int current = global_preferences_get_brightness_setting();
                        if (current != value && value >= 0)
                        {
                            player_profile_set_global_value(value);
                        }
                    }
                    return;
                }
            }
        }
    }
    update_pending_value();
}

// 0x4bf048
// @address 0x4bf048 ?submenu_invoked@c_start_menu_settings_display@@UAAXPAVc_gui_list_widget@@@Z
void c_start_menu_settings_display::submenu_invoked(c_gui_list_widget *list_widget)
{
    e_controller_index controller = get_any_responding_controller();
    if ((unsigned int)controller > 3)
    {
        return;
    }
    if (!controller_get(controller)->in_use())
    {
        return;
    }
    long value;
    switch (list_widget->m_name)
    {
    case _start_menu_string_display_subtitles:
        value = global_preferences_get_subtitle_setting();
        break;
    case _start_menu_string_display_brightness:
        value = global_preferences_get_brightness_setting();
        m_pending_value = global_preferences_get_brightness_setting();
        break;
    default:
        return;
    }
    if (value != -1)
    {
        list_widget->set_focused_datasource_element_from_value(_string_id_value, value, false);
    }
}

// @address 0x53090 ??_7c_settings_film_autosave_sidebar_items_datasource@@6B@
// @address 0x4c0ee0 ??_Gc_settings_film_autosave_sidebar_items_datasource@@UAAPAXI@Z
// @address 0x4c0ee0 ??_Ec_settings_film_autosave_sidebar_items_datasource@@UAAPAXI@Z

// @address 0x4b92c0 ?get_column_names@c_settings_film_autosave_sidebar_items_datasource@@UAAXQAJPAJ@Z
void c_settings_film_autosave_sidebar_items_datasource::get_column_names(long *const column_names, long *column_count)
{
    *column_count = 0;
    column_names[*column_count] = _string_id_value;
    ++*column_count;
}

// @address 0x4bf2d8 ?get_string_id_value@c_settings_film_autosave_sidebar_items_datasource@@UAA_NJJPAJ@Z
bool c_settings_film_autosave_sidebar_items_datasource::get_string_id_value(long index, long id, long *out)
{
    if (index != -1 && (id == _string_id_value || id == _string_id_description))
    {
        long found = -1;
        if (m_base_datasource->get_string_id_value(index, _string_id_name, &found))
        {
            c_gui_screen_widget *owner_screen = screen;
            int count = owner_screen->m_datasource_count;
            for (int i = 0; i < count; i++)
            {
                if (owner_screen->m_datasource[i]->get_name() == found)
                {
                    c_gui_data *item = (c_gui_data *)owner_screen->m_datasource[i];
                    if (item)
                    {
                        long expect = -1;
                        switch (found)
                        {
                        case _string_id_film_autosave_campaign:
                            expect = profile->unknown_bool_114;
                            break;
                        case _string_id_film_autosave_multiplayer:
                            expect = profile->unknown_bool_115;
                            break;
                        case _string_id_film_autosave_editor:
                            expect = profile->unknown_bool_116;
                            break;
                        }
                        int k = item->get_first_element_handle();
                        while (k != -1)
                        {
                            long value = -1;
                            if (item->get_integer_value(k, _string_id_value, &value) && value == expect)
                            {
                                long result = -1;
                                if (item->get_string_id_value(k, id == _string_id_value ? _string_id_name : _string_id_description, &result))
                                {
                                    *out = result;
                                }
                                return true;
                            }
                            k = item->get_next_element_handle(k);
                        }
                    }
                    return true;
                }
            }
        }
        return true;
    }
    return m_base_datasource->get_string_id_value(index, id, out);
}

// 0x4bf4d8
// @address 0x4bf4d8 ?initialize@c_start_menu_settings_film_autosave@@UAAXXZ
void c_start_menu_settings_film_autosave::initialize()
{
    c_gui_screen_widget::initialize();
    add_game_tag_parser(new (0, 0, _ui_allocation_marker_dummy)
            c_magic_string_game_tag_parser(L"<film_autosave_setting_description", this, parse_xml_flags_description));
}

// 0x4bf560
// @address 0x4bf560 ?initialize_datasource@c_start_menu_settings_film_autosave@@UAAXXZ
void c_start_menu_settings_film_autosave::initialize_datasource()
{
    c_gui_screen_widget::initialize_datasource();
    e_controller_index controller = get_any_responding_controller();
    if ((unsigned int)controller <= 3 && controller_get(controller)->in_use())
    {
        long index = -1;
        c_gui_data *widget = get_data(_start_menu_string_start_menu_game_items, &index);
        if (widget != 0)
        {
            void *memory = user_interface_malloc_tracked(sizeof(c_settings_film_autosave_sidebar_items_datasource), 0, 0);
            if (memory != 0)
            {
                c_settings_film_autosave_sidebar_items_datasource *datasource =
                    new (memory) c_settings_film_autosave_sidebar_items_datasource(
                        widget, controller_get(controller)->get_player_profile_interface(), this);
                if (datasource->initialize())
                {
                    m_datasource[m_datasource_count] = datasource;
                    m_datasource_count++;
                    return;
                }
                datasource->~c_settings_film_autosave_sidebar_items_datasource();
                user_interface_free(datasource);
            }
        }
    }
}

// 0x4bd8d8
// @address 0x4bd8d8 ?initialize_datasource@c_start_menu_settings_voice@@UAAXXZ
void c_start_menu_settings_voice::initialize_datasource()
{
    c_gui_screen_widget::initialize_datasource();
#if !defined(_XBOX) || defined(__clang__)
    pc_pane_add_rows(this, PORT_SETTINGS_CATEGORY_VOICE, true); // Microphone first
#endif
    e_controller_index controller = get_any_responding_controller();
    if ((unsigned int)controller <= 3 && controller_get(controller)->in_use())
    {
        long index = -1;
        c_gui_data *widget = get_data(_start_menu_string_start_menu_game_items, &index);
        if (widget != 0)
        {
            void *memory = user_interface_malloc_tracked(sizeof(c_settings_voice_sidebar_items_datasource), 0, 0);
            if (memory != 0)
            {
                c_settings_voice_sidebar_items_datasource *datasource = new (memory) c_settings_voice_sidebar_items_datasource(
                    widget, controller_get(controller)->get_player_profile_interface(), this);
                if (datasource->initialize())
                {
                    m_datasource[m_datasource_count] = datasource;
                    m_datasource_count++;
#if !defined(_XBOX) || defined(__clang__)
                    pc_pane_add_scroll_indicators(this);
#endif
                    return;
                }
                datasource->~c_settings_voice_sidebar_items_datasource();
                user_interface_free(datasource);
            }
        }
    }
}

// 0x4bf888
// @address 0x4bf888 ?submenu_invoked@c_start_menu_settings_film_autosave@@UAAXPAVc_gui_list_widget@@@Z
void c_start_menu_settings_film_autosave::submenu_invoked(c_gui_list_widget *list_widget)
{
    e_controller_index controller = get_any_responding_controller();
    if ((unsigned int)controller > 3)
    {
        return;
    }
    if (!controller_get(controller)->in_use())
    {
        return;
    }
    c_player_profile_interface *values =
        (c_player_profile_interface *)controller_get(controller)->get_player_profile_interface();
    long value;
    switch (list_widget->m_name)
    {
    case _string_id_film_autosave_editor:
        value = values->unknown_bool_116;
        break;
    case _string_id_film_autosave_multiplayer:
        value = values->unknown_bool_115;
        break;
    case _string_id_film_autosave_campaign:
        value = values->unknown_bool_114;
        break;
    default:
        return;
    }
    if (value != -1)
    {
        list_widget->set_focused_datasource_element_from_value(_string_id_value, value, false);
    }
}

// @address 0x4bdae8 ?handle_controller_input_message@c_start_menu_settings_voice@@UAA_NPBVc_controller_input_message@@@Z
bool c_start_menu_settings_voice::handle_controller_input_message(const c_controller_input_message *message)
{
#if !defined(_XBOX) || defined(__clang__)
    if (pc_pane_row_input(this, message))
        return true;
#endif
    bool handled = false;
    c_gui_widget *focused;
    c_gui_list_widget *list;
    c_gui_data *data;
    c_gui_widget *candidate = !m_suppress_focus ? m_focused_widget : 0;
    if (candidate && candidate->m_type == _gui_list_item_widget)
    {
        focused = candidate;
        list = (c_gui_list_widget *)gui_widget_get_parent_list_widget((c_gui_widget *)candidate);
        data = list ? ((c_gui_data *)(list)->get_data()) : 0;
    }
    else
    {
        focused = 0;
        list = 0;
        data = 0;
    }
    e_controller_index controller = message->get_controller();
    long type = message->get_event_type();
    long button = message->get_component();
    if ((unsigned long)controller <= 3 && controller_get(controller)->in_use())
    {
        c_player_profile_interface *profile = controller_get(controller)->get_player_profile_interface();
        if (list && data && type == _event_type_button_press && button == 0)
        {
            long value = -1;
            if (data->get_integer_value((list)->get_focused_element_handle(), _string_id_value, &value))
            {
                switch (list->m_name)
                {
                case _string_id_voice_mute: if (value >= 0) profile->set_voice_output_setting((e_voice_output_setting)value, true); break;
                case _string_id_voice_proximity: if (value >= 0) profile->set_voice_mask((e_voice_mask)value, true); break;
                case _string_id_voice_matchmaking: if (value >= 0) profile->set_unknown_setting_104(value, true); break;
                case _string_id_voice_guide: g_gui_error_manager.post_error_with_custom_message(0x20060, 0, 0, message->get_controller(), false, true); break;
                }
                focused->handle_widget_back_out();
                handled = true;
            }
        }
    }
    if (!handled)
        handled = c_start_menu_pane_screen_widget::handle_controller_input_message(message);
    return handled;
}
static __forceinline bool start_menu_settings_controls_selected(c_gui_list_widget *list)
{
    return list && list->within_focus_chain();
}

// @address 0x4bdd80 parse_xml_appearance_description
extern "C" bool parse_xml_appearance_description(void *context, wchar_t *output, long capacity)
{
    bool success = false;
    do
    {
        c_gui_screen_widget *screen = (c_gui_screen_widget *)context;
        c_gui_widget *widget = (c_gui_widget *)context;
        c_gui_screen_widget *state = (c_gui_screen_widget *)context;
        c_gui_list_widget *focused;
        if (!state->m_suppress_focus && state->m_focused_widget)
            focused = (c_gui_list_widget *)gui_widget_get_parent_list_widget(state->m_focused_widget);
        else
            focused = 0;
        c_gui_list_widget *sidebar = (c_gui_list_widget *)widget->get_child_widget(_gui_list_widget, _start_menu_string_start_menu_items);
        c_gui_data *data = sidebar ? ((c_gui_data *)(sidebar)->get_data()) : 0;
        long value;
        if (focused == sidebar && data)
        {
            if (!data->get_string_id_value((sidebar)->get_focused_element_handle(), _string_id_description, &value))
                break;
        }
        else
        {
            c_gui_list_widget *model = (c_gui_list_widget *)widget->get_child_widget(_gui_list_widget, _string_id_voice_mute);
            c_gui_list_widget *primary = (c_gui_list_widget *)widget->get_child_widget(_gui_list_widget, _string_id_voice_proximity);
            c_gui_list_widget *secondary = (c_gui_list_widget *)widget->get_child_widget(_gui_list_widget, _string_id_voice_matchmaking);
            c_gui_data *selected_data;
            long element;
            if (model && model->within_focus_chain())
            {
                selected_data = ((c_gui_data *)(model)->get_data());
                element = (model)->get_focused_element_handle();
            }
            else if (primary && primary->within_focus_chain())
            {
                selected_data = ((c_gui_data *)(primary)->get_data());
                element = (primary)->get_focused_element_handle();
            }
            else if (secondary && secondary->within_focus_chain())
            {
                selected_data = ((c_gui_data *)(secondary)->get_data());
                element = (secondary)->get_focused_element_handle();
            }
            else
                break;
            if (!selected_data || element == -1 || !selected_data->get_string_id_value(element, _string_id_description, &value))
                break;
        }
        if (value != -1)
        {
            s_start_menu_settings_text text;
            if (screen->get_string_by_string_id(value, &text))
            {
                unsigned int count = capacity;
                if (count > 1024)
                    count = 1024;
                ustrnzcpy(output, text.m_string, count);
                success = true;
            }
        }
    } while (false);
    return success;
}
// @address 0x4bf920 parse_xml_flags_description
extern "C" bool parse_xml_flags_description(void *context, wchar_t *output, long capacity)
{
    bool success = false;
    do
    {
        c_gui_screen_widget *screen = (c_gui_screen_widget *)context;
        c_gui_widget *widget = (c_gui_widget *)context;
        c_gui_screen_widget *state = (c_gui_screen_widget *)context;
        c_gui_list_widget *focused;
        if (!state->m_suppress_focus && state->m_focused_widget)
            focused = (c_gui_list_widget *)gui_widget_get_parent_list_widget(state->m_focused_widget);
        else
            focused = 0;
        c_gui_list_widget *sidebar = (c_gui_list_widget *)widget->get_child_widget(_gui_list_widget, _start_menu_string_start_menu_items);
        c_gui_data *data = sidebar ? ((c_gui_data *)(sidebar)->get_data()) : 0;
        long value;
        if (focused == sidebar && data)
        {
            if (!data->get_string_id_value((sidebar)->get_focused_element_handle(), _string_id_description, &value))
                break;
        }
        else
        {
            c_gui_list_widget *model = (c_gui_list_widget *)widget->get_child_widget(_gui_list_widget, _string_id_film_autosave_campaign);
            c_gui_list_widget *primary = (c_gui_list_widget *)widget->get_child_widget(_gui_list_widget, _string_id_film_autosave_multiplayer);
            c_gui_list_widget *secondary = (c_gui_list_widget *)widget->get_child_widget(_gui_list_widget, _string_id_film_autosave_editor);
            c_gui_data *selected_data;
            long element;
            if (model && model->within_focus_chain())
            {
                selected_data = ((c_gui_data *)(model)->get_data());
                element = (model)->get_focused_element_handle();
            }
            else if (primary && primary->within_focus_chain())
            {
                selected_data = ((c_gui_data *)(primary)->get_data());
                element = (primary)->get_focused_element_handle();
            }
            else if (secondary && secondary->within_focus_chain())
            {
                selected_data = ((c_gui_data *)(secondary)->get_data());
                element = (secondary)->get_focused_element_handle();
            }
            else
                break;
            if (!selected_data || element == -1 || !selected_data->get_string_id_value(element, _string_id_description, &value))
                break;
        }
        if (value != -1)
        {
            s_start_menu_settings_text text;
            if (screen->get_string_by_string_id(value, &text))
            {
                unsigned int count = capacity;
                if (count > 1024)
                    count = 1024;
                ustrnzcpy(output, text.m_string, count);
                success = true;
            }
        }
    } while (false);
    return success;
}

// 0x4b9718
// @address 0x4b9718 ?handle_controller_input_message@c_start_menu_settings_controls@@UAA_NPBVc_controller_input_message@@@Z
bool c_start_menu_settings_controls::handle_controller_input_message(const c_controller_input_message *message)
{
    c_gui_widget *widget = this;
    bool handled = false;
    c_gui_widget *focused;
    c_gui_list_widget *list;
    c_gui_data *data;
    c_gui_screen_widget *state = (c_gui_screen_widget *)widget;
    c_gui_widget *candidate = !state->m_suppress_focus ? (c_gui_widget *)state->m_focused_widget : 0;
    focused = candidate && candidate->m_type == _gui_list_item_widget ? candidate : 0;
    if (focused)
    {
        list = (c_gui_list_widget *)gui_widget_get_parent_list_widget((c_gui_widget *)candidate);
        data = list ? ((c_gui_data *)(list)->get_data()) : 0;
    }
    else
    {
        list = 0;
        data = 0;
    }
    e_controller_index controller = message->get_controller();
    long type = message->get_event_type();
    long button = message->get_component();
    if ((unsigned long)controller <= 3 && controller_get(controller)->in_use())
    {
        c_player_profile_interface *profile = controller_get(controller)->get_player_profile_interface();
#if !defined(_XBOX) || defined(__clang__)
        if (list && data && list->m_name == _start_menu_string_start_menu_items &&
            (type == _event_type_tab_left || type == _event_type_tab_right))
        {
            long choice = NONE;
            if (data->get_string_id_value(list->get_focused_element_handle(), _string_id_name, &choice) &&
                choice == PORT_CONTROLS_RUMBLE_TITLE_ID)
            {
                port_settings_toggle_controller_rumble();
                handled = true;
            }
        }
#endif
#if !defined(_XBOX) || defined(__clang__)
        if (!handled && list && data && type == _event_type_button_press && button == 0)
#else
        if (list && data && type == _event_type_button_press && button == 0)
#endif
        {
            long value = -1;
            if (data->get_integer_value((list)->get_focused_element_handle(), _string_id_value, &value))
            {
                switch (list->m_name)
                {
                case _string_id_look_inversion: profile->set_controller_look_inverted(value != 0, true); break;
                case _string_id_look_sensitivity: if (value >= 0) profile->set_unknown_setting_1c(value, true); break;
                case _string_id_look_centering: profile->set_controller_flight_inverted(value != 0, true); break;
                case _string_id_crouch_lock: profile->set_controller_auto_center_look(value != 0, true); break;
                }
                focused->handle_widget_back_out();
                handled = true;
            }
        }
    }
    if (!handled)
        handled = ((c_start_menu_pane_screen_widget *)widget)->c_start_menu_pane_screen_widget::handle_controller_input_message(message);
    return handled;
}

static __forceinline void start_menu_settings_controls_apply_lock(long value)
{
    if (value < 3)
    {
        bool skip = g_thread_system_initialized.peek() == 0 || get_current_thread_index() == 3;
        if (!skip)
        {
            c_thread_globals_lock lock;
            s_global_preferences *preferences = thread_global_preferences;
            preferences->primary_file.data.subtitle_setting = value;
            preferences->dirty = 1;
        }
    }
}

// 0x4bee58
// @address 0x4bee58 ?handle_controller_input_message@c_start_menu_settings_display@@UAA_NPBVc_controller_input_message@@@Z
bool c_start_menu_settings_display::handle_controller_input_message(const c_controller_input_message *message)
{
#if !defined(_XBOX) || defined(__clang__)
    if (pc_pane_row_input(this, message))
        return true;
#endif
    bool handled = false;
    c_gui_widget *focused;
    c_gui_list_widget *list;
    c_gui_data *data;
    c_gui_widget *candidate = get_focused_widget();
    focused = candidate && candidate->m_type == _gui_list_item_widget ? candidate : 0;
    if (focused)
    {
        list = (c_gui_list_widget *)gui_widget_get_parent_list_widget(candidate);
        data = list ? list->get_data() : 0;
    }
    else
    {
        list = 0;
        data = 0;
    }
    e_controller_index controller = message->get_controller();
    long type = message->get_event_type();
    long button = message->get_component();
    if ((unsigned long)controller <= 3 && controller_get(controller)->in_use())
    {
        if (list && data && type == _event_type_button_press && button == 0)
        {
            long value = -1;
            if (data->get_integer_value(list->get_focused_element_handle(), _string_id_value, &value))
            {
                switch (list->m_name)
                {
                case _start_menu_string_display_subtitles:
                {
                    long lock_value = value;
                    if (value >= 0)
                        start_menu_settings_controls_apply_lock(lock_value);
                    break;
                }
                case _start_menu_string_display_brightness:
                    if (value >= 0)
                        player_profile_set_global_value(value);
                    m_pending_value = -1;
                    break;
                }
                handled = true;
                focused->handle_widget_back_out();
            }
        }
    }
    if (!handled)
        handled = c_start_menu_pane_screen_widget::handle_controller_input_message(message);
    return handled;
}
// 0x4bf678
// @address 0x4bf678 ?handle_controller_input_message@c_start_menu_settings_film_autosave@@UAA_NPBVc_controller_input_message@@@Z
bool c_start_menu_settings_film_autosave::handle_controller_input_message(const c_controller_input_message *message)
{
    bool handled = false;
    c_gui_widget *focused;
    c_gui_list_widget *list;
    c_gui_data *data;
    c_gui_widget *candidate = !m_suppress_focus ? m_focused_widget : 0;
    focused = candidate && candidate->m_type == _gui_list_item_widget ? candidate : 0;
    if (focused)
    {
        list = (c_gui_list_widget *)gui_widget_get_parent_list_widget((c_gui_widget *)candidate);
        data = list ? ((c_gui_data *)(list)->get_data()) : 0;
    }
    else
    {
        list = 0;
        data = 0;
    }
    e_controller_index controller = message->get_controller();
    long type = message->get_event_type();
    long button = message->get_component();
    if ((unsigned long)controller <= 3 && controller_get(controller)->in_use())
    {
        c_player_profile_interface *profile = controller_get(controller)->get_player_profile_interface();
        if (list && data && type == _event_type_button_press && button == 0)
        {
            long value = -1;
            if (data->get_integer_value((list)->get_focused_element_handle(), _string_id_value, &value))
            {
                switch (list->m_name)
                {
                case _string_id_film_autosave_campaign: profile->set_unknown_bool_114(value != 0, true); break;
                case _string_id_film_autosave_multiplayer: profile->set_unknown_bool_115(value != 0, true); break;
                case _string_id_film_autosave_editor: profile->set_unknown_bool_116(value != 0, true); break;
                }
                focused->handle_widget_back_out();
                handled = true;
            }
        }
    }
    if (!handled)
        handled = c_start_menu_pane_screen_widget::handle_controller_input_message(message);
    return handled;
}

// Typed replacements for the former controls/profile partial views.
typedef char settings_controls_desired_service_tag_offset[(offsetof(c_player_profile_interface, customization.desired_service_tag) == 0xf0 + k_player_profile_service_tag_size_delta / 2) ? 1 : -1];
typedef char settings_controls_voice_output_setting_offset[(offsetof(c_player_profile_interface, voice.voice_output_setting) == 0xfc + k_player_profile_service_tag_size_delta) ? 1 : -1];
typedef char settings_controls_voice_mask_offset[(offsetof(c_player_profile_interface, voice.voice_mask) == 0x100 + k_player_profile_service_tag_size_delta) ? 1 : -1];
typedef char settings_controls_unknown_setting_104_offset[(offsetof(c_player_profile_interface, voice.unknown_setting_104) == 0x104 + k_player_profile_service_tag_size_delta) ? 1 : -1];
typedef char settings_controls_xbox_voice_output_setting_offset[(offsetof(c_player_profile_interface, voice.xbox_voice_output_setting) == 0x10c + k_player_profile_service_tag_size_delta) ? 1 : -1];
typedef char settings_controls_xbox_voice_muted_offset[(offsetof(c_player_profile_interface, voice.xbox_voice_muted) == 0x110 + k_player_profile_service_tag_size_delta) ? 1 : -1];
typedef char settings_controls_unknown_bool_114_offset[(offsetof(c_player_profile_interface, unknown_bool_114) == 0x114 + k_player_profile_service_tag_size_delta) ? 1 : -1];
typedef char settings_controls_unknown_bool_115_offset[(offsetof(c_player_profile_interface, unknown_bool_115) == 0x115 + k_player_profile_service_tag_size_delta) ? 1 : -1];
typedef char settings_controls_unknown_bool_116_offset[(offsetof(c_player_profile_interface, unknown_bool_116) == 0x116 + k_player_profile_service_tag_size_delta) ? 1 : -1];

typedef char settings_controls_xuser_data_size[(sizeof(void *) != 4 || ((sizeof(XUSER_DATA) == 16))) ? 1 : -1];
typedef char settings_controls_xuser_setting_data_offset[(offsetof(XUSER_PROFILE_SETTING, data) == 24) ? 1 : -1];
