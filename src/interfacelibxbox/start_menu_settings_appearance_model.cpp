// interfacelibxbox/start_menu_settings_appearance_model.obj: from the records 0x4baab0 0x4baae8 0x4bac00 0x4bace0 0x4bad30 0x4bae50 0x4bafc8 0x4bb0f0 0x4bb258 0x4bb300 0x4bb598 0x4bb670 0x4bb8b8 0x4bb9d8 0x4bbb00 0x4bbb88 0x4bbc70 0x4bbda8 0x4bbee8
// @flags /TP /O2 /Oc
#include "cseries/cseries.h"
#include "interface/gui_screen_widget_legacy.h"
#include "shell/shell.h"
#include "interface/gui_widget_tree.h"
#include "interface/c_gui_screen_widget.h"
#include "interface/c_player_profile.h"
#include <stddef.h>
#include "game/player_types.h"
#include "memory/static_arrays.h"
#include "interface/user_interface_messages.h"
#include "interface/user_interface_memory.h"
#include "text/unicode.h"
#include "interface/gui_screens/start_menu/panes/settings_appearance_model/start_menu_settings_appearance_model.h"
#include "interface/gui_screens/start_menu/start_menu_string_ids.h"
#include "interface/game_tag_parser.h"
#include "interface/c_gui_screen_widget.h"
#include "interface/c_gui_list_widget.h"
#include "interface/gui_screens/start_menu/start_menu_pane_screen_widget.h"
#include "interface/customization_types.h"
#include "interface/user_interface_allocation.h"
#include "math/real_math_types.h"
#include "interface/gui_widget_types.h"
#include "interface/gui_animation_transform.h"
#include "interface/c_gui_list_item_widget.h"
#include "interface/c_gui_group_widget.h"
#include "interface/c_gui_bitmap_widget.h"
#include "interface/list_widget_definition.h"
#include "interface/gui_model_widget_types.h"
#include "interface/user_interface_utilities.h"
#include "objects/model_customization_types.h"
#include "objects/model_customization.h"
#include "interface/player_profile_types.h"
#include "interface/gui_data.h"
#include "interface/gui_widget.h"
#include "interface/controller_types.h"
#include "interface/controller_inline.h"
#include "interface/c_gui_widget.h"
#include "tag_files/string_ids.h"
#include <new>
// @address 0x4bace0 ?get_column_names@c_model_customization_selections_datasource@@UAAXQAJPAJ@Z
// @address 0x47d8a0 ?set_model_customization_selection@c_player_profile_interface@@QAAXW4e_player_model_choice@@JD_N@Z
// @address 0x4bb258 ?update@c_start_menu_settings_appearance_model@@UAAXK@Z
// @address 0x4bb0f0 ?initialize_datasource@c_start_menu_settings_appearance_model@@UAAXXZ
// @address 0x4bb300 ?update_model_widget@c_start_menu_settings_appearance_model@@AAAX_N@Z
// @address 0x4bb670 ?handle_controller_input_message@c_start_menu_settings_appearance_model@@UAA_NPBVc_controller_input_message@@@Z
// @address 0x4baab0 ?get_column_names@c_settings_appearance_model_sidebar_items_datasource@@UAAXQAJPAJ@Z
// @address 0x4bac00 ?get_current_item_count_internal@c_model_customization_selections_datasource@@MAAJXZ
// @address 0x4bad30 ?get_integer_value@c_model_customization_selections_datasource@@UAA_NJJPAJ@Z
// @address 0x4bae50 ?get_string_id_value@c_model_customization_selections_datasource@@UAA_NJJPAJ@Z
// @address 0x1b7030 ?in_use@c_controller_interface@@QBA_NXZ
// @address 0x354d48 ?get_multiplayer_customized_model_character@@YAPAUs_multiplayer_customized_model_character@@W4e_player_model_choice@@@Z
// @address 0x47d618 ?set_player_model_choice@c_player_profile_interface@@QAAXW4e_player_model_choice@@_N@Z
// @address 0x47e070 ?get_hidden_unlockable_unlocked@c_player_profile_interface@@QBA_NJ@Z
// @address 0x489948 ?get_any_responding_controller@c_gui_widget@@QBA?AW4e_controller_index@@XZ
// @address 0x48bfa0 ?get_child_widget@c_gui_widget@@QAAPAV1@W4e_gui_widget_type@@J@Z
// @address 0x4baae8 ?get_string_id_value@c_settings_appearance_model_sidebar_items_datasource@@UAA_NJJPAJ@Z
// @address 0x47d7a0 ?get_model_customization_selection@c_player_profile_interface@@QBADW4e_player_model_choice@@J@Z
// @address 0x4bb598 ?add_model_customization_selections_datasource@c_start_menu_settings_appearance_model@@AAAXJW4e_controller_index@@@Z
// @address 0x4bb9d8 ?parse_xml_part_description@@YA_NPAXPA_WJ@Z
// @address 0x4bbb00 ?parse_xml_part_count_current@@YA_NPAXPA_WJ@Z
// @address 0x4bbb88 ?parse_xml_part_count_total@@YA_NPAXPA_WJ@Z
// @address 0x486f08 ?add_game_tag_parser@c_gui_screen_widget@@IAAXPAVc_game_tag_parser@@@Z
// @address 0x4bb8b8 ?submenu_invoked@c_start_menu_settings_appearance_model@@UAAXPAVc_gui_list_widget@@@Z
// @address 0x52750 ??_7c_settings_appearance_model_sidebar_items_datasource@@6B@
// @address 0x4c0ee0 ??_Gc_settings_appearance_model_sidebar_items_datasource@@UAAPAXI@Z
// @address 0x4c0ee0 ??_Ec_settings_appearance_model_sidebar_items_datasource@@UAAPAXI@Z


namespace
{
enum
{
    k_appearance_character_group_count = 2,
    k_appearance_helmet_region = 0,
    k_appearance_variant_region = 1, // PC: the left shoulder, Firefight's Variant (model_customization.cpp)
    k_appearance_body_region = 3,
    k_appearance_rookie_body = 0,
    k_appearance_johnson_body = 5,
    k_appearance_helmet_on = 0,
    k_appearance_helmet_off = 1
};

#if defined(HALO3_64BIT)
extern "C" unsigned int port_string_id_from_name(const char *name);
// PC: the Variant row's area: the left shoulder region's name, which its submenu list in the screen's tag carries
long appearance_variant_area()
{
    return (long)port_string_id_from_name("leftshoulder");
}
#endif

bool is_appearance_selection_area(long name)
{
#if defined(HALO3_64BIT)
    if (name != 0 && name != NONE && name == appearance_variant_area())
        return true;
#endif
    return name == _string_id_body || name == _start_menu_string_helmet;
}

long appearance_selection_region(long area)
{
#if defined(HALO3_64BIT)
    if (area == appearance_variant_area())
        return k_appearance_variant_region;
#endif
    return area == _string_id_body ? k_appearance_body_region : k_appearance_helmet_region;
}

// The area a choices list shows: its datasource's (the Variant's list is Helmet's definition with the Variant's
// datasource, start_menu_settings_appearance_model.cpp), else its name
long appearance_list_area(c_gui_list_widget *list)
{
    const long datasource = list->get_datasource_name();
    return datasource != 0 && datasource != NONE && is_appearance_selection_area(datasource) ? datasource : list->m_name;
}

long forced_helmet(const s_player_appearance &appearance)
{
    if (appearance.model_choice == spartan)
    {
        const long body = appearance.model_permutations[spartan][k_appearance_body_region];
        if (body == k_appearance_rookie_body)
            return k_appearance_helmet_on;
        if (body == k_appearance_johnson_body)
            return k_appearance_helmet_off;
    }
    return NONE;
}

void apply_helmet_restriction(s_player_appearance &appearance)
{
    const long helmet = forced_helmet(appearance);
    if (helmet != NONE)
        appearance.model_permutations[spartan][k_appearance_helmet_region] = (unsigned char)helmet;
}

#if defined(HALO3_64BIT)
// ODST_UI_ID_TRACE=1: each Firefight character / helmet choice once, with its flags, unlockable id and whether this
// profile has it (which unlock the Sgt. Johnson character takes)
extern "C" void port_write_error(const char *text);
extern "C" char *getenv(const char *name);
void port_appearance_trace(long model, long region, long index, long flags, long unlockable, bool unlocked)
{
    static int on = -1;
    static unsigned char seen[4][8][32];
    if (on < 0) {
        const char *v = getenv("ODST_UI_ID_TRACE");
        on = v != 0 && v[0] == '1';
    }
    if (!on || model < 0 || model >= 4 || region < 0 || region >= 8 || index < 0 || index >= 32 ||
        seen[model][region][index])
        return;
    seen[model][region][index] = 1;
    char line[128];
    int n = 0;
    const char *head = "ui-id: appearance model ";
    for (int i = 0; head[i]; i++) line[n++] = head[i];
    const long numbers[3] = { model, region, index };
    const char *names[3] = { " region ", " choice ", " flags " };
    for (int k = 0; k < 3; k++) {
        line[n++] = (char)('0' + numbers[k] / 10 % 10);
        line[n++] = (char)('0' + numbers[k] % 10);
        for (int i = 0; names[k][i]; i++) line[n++] = names[k][i];
    }
    line[n++] = (char)('0' + (flags & 7));
    const char *u = " unlockable 0x";
    for (int i = 0; u[i]; i++) line[n++] = u[i];
    for (int i = 0; i < 8; i++) line[n++] = "0123456789abcdef"[((unsigned long)unlockable >> (28 - 4 * i)) & 15];
    const char *t = unlocked ? " unlocked\n" : " locked\n";
    for (int i = 0; t[i]; i++) line[n++] = t[i];
    line[n] = 0;
    port_write_error(line);
}
#endif

bool appearance_selection_unlocked(const c_player_profile_interface *profile,
    const s_multiplayer_customized_model_permutation &permutation)
{
    return !(permutation.flags & 3) || profile->get_hidden_unlockable_unlocked(permutation.unlockable);
}

// ODST 0x82573b68 and 0x8253c0e8.
void get_profile_appearance(c_player_profile_interface *profile, s_player_appearance &appearance)
{
    profile->get_player_appearance(&appearance);
    for (long model = 0; model < k_appearance_character_group_count; ++model)
    {
        const auto *character = get_multiplayer_customized_model_character((e_player_model_choice)model);
        if (!character || character->regions.count() <= k_appearance_body_region)
            continue;
        const auto &permutations = character->regions[k_appearance_body_region].permutations;
        const long body = profile->customization.model_customization_selections[model][k_appearance_body_region];
        if (body >= 0 && body < permutations.count() &&
            (appearance_selection_unlocked(profile, permutations[body]) ||
             (model == spartan && body == k_appearance_johnson_body))) // PC: Sgt. Johnson unlocked from the start
            appearance.model_permutations[model][k_appearance_body_region] = (unsigned char)body;
    }
    apply_helmet_restriction(appearance);
}

c_player_profile_interface *get_appearance_profile(c_gui_screen_widget *screen)
{
    const e_controller_index controller = screen->get_any_responding_controller();
    if ((unsigned long)controller >= 4 || !controller_get(controller)->in_use())
        return NULL;
    return controller_get(controller)->get_player_profile_interface();
}
}

static void apply_focused_appearance_selection(c_gui_screen_widget *screen, s_player_appearance &appearance,
    bool preview_locked_selection);

class c_model_customization_selections_datasource : public c_gui_ordered_data
{
public:
    c_model_customization_selections_datasource(c_player_profile_interface *profile, long name)
        : m_profile(profile), m_name(name)
    {
    }
    virtual void get_column_names(long *const column_names, long *column_count);
    virtual bool get_integer_value(long element_handle, long value_name, long *value);
    virtual bool get_string_id_value(long element_handle, long value_name, long *value);
    long get_selection_handle(const s_player_appearance &appearance) const;
#if defined(HALO3_64BIT)
    // PC: the name or description of the appearance's choice, with Helmet's list for the appearance's character
    bool get_selection_string_id_value(const s_player_appearance &appearance, long value_name, long *value)
    {
        m_model_override = appearance.model_choice;
        const bool result = get_string_id_value(get_selection_handle(appearance), value_name, value);
        m_model_override = NONE;
        return result;
    }
#endif

protected:
    virtual long get_current_item_count_internal();

private:
    template<typename t_visit> long visit_selections(t_visit visit) const
    {
        long handle = 0;
        long model_begin = 0;
        long model_end = k_appearance_character_group_count;
        if (m_name == _start_menu_string_helmet)
        {
            long choice = m_profile ? m_profile->customization.player_model_choice : 0;
#if defined(HALO3_64BIT)
            if (m_model_override != NONE)
                choice = m_model_override; // PC: a row's value read for the character being chosen
#endif
            model_begin = (unsigned long)choice < k_appearance_character_group_count ? choice : 0;
            model_end = model_begin + 1;
        }
        for (long model = model_begin; model < model_end; ++model)
        {
#if defined(HALO3_64BIT)
            if (model != spartan && m_name == appearance_variant_area())
                continue; // the Variant is the ODSTs' (Romeo's and Buck's) only
#endif
            const auto *character = get_multiplayer_customized_model_character((e_player_model_choice)model);
            if (!character)
                continue;
            for (long region = 0; region < character->regions.count(); ++region)
            {
                const auto &definition = character->regions[region];
                if (definition.name != m_name)
                    continue;
                for (long index = 0; index < definition.permutations.count(); ++index)
                {
                    const auto &permutation = definition.permutations[index];
                    // PC: Sgt. Johnson (the Firefight body choice) unlocked from the start
                    const bool unlocked = appearance_selection_unlocked(m_profile, permutation) ||
                        (model == spartan && region == k_appearance_body_region && index == k_appearance_johnson_body);
#if defined(HALO3_64BIT)
                    port_appearance_trace(model, region, index, permutation.flags, permutation.unlockable, unlocked);
#endif
                    if ((permutation.flags & 2) && !unlocked)
                        continue;
                    if (visit(handle, model, region, index, permutation, unlocked))
                        return handle;
                    ++handle;
                }
            }
        }
        return handle;
    }

    c_player_profile_interface *m_profile;
    long m_name;
#if defined(HALO3_64BIT)
    mutable long m_model_override = NONE; // PC: the character group Helmet lists for, while a row's value is read
#endif
};

static __forceinline void add_column_name(long *column_names, long *column_count, long column_name)
{
    column_names[*column_count] = column_name;
    (*column_count)++;
}

void c_settings_appearance_model_sidebar_items_datasource::get_column_names(
    long *const column_names, long *column_count)
{
    *column_count = 0;
    add_column_name(column_names, column_count, _string_id_value);
    add_column_name(column_names, column_count, _string_id_description);
}

// ODST 0x82573350.
bool c_settings_appearance_model_sidebar_items_datasource::get_string_id_value(
    long element_handle, long value_name, long *value)
{
    long area;
#if defined(HALO3_64BIT)
    if (element_handle != NONE && element_handle == variant_handle()) {
        if (!variant_shown())
            return false;
        area = appearance_variant_area();
        if (value_name != _string_id_value && value_name != _string_id_description) {
            *value = area; // its name (the label: VARIANT) and spinner
            return true;
        }
    } else
#endif
    {
        if (element_handle == NONE || (value_name != _string_id_value && value_name != _string_id_description))
            return get_base_datasource()->get_string_id_value(element_handle, value_name, value);
        if (!get_base_datasource()->get_string_id_value(element_handle, _string_id_name, &area) ||
            !is_appearance_selection_area(area))
            return false;
    }
    auto *data = static_cast<c_model_customization_selections_datasource *>(m_screen->find_data(area, NULL));
    if (!data)
        return false;
    s_player_appearance appearance = {};
    get_profile_appearance(m_profile, appearance);
#if defined(HALO3_64BIT)
    // PC: the rows show the character being chosen (Helmet and Variant read the same whichever character was confirmed)
    if (m_screen)
        apply_focused_appearance_selection(m_screen, appearance, false);
#endif
#if defined(HALO3_64BIT)
    // PC: as the character being chosen (Dare's Helmet showed nothing while an ODST was the confirmed character)
    return data->get_selection_string_id_value(appearance,
        value_name == _string_id_value ? _string_id_name : _string_id_description, value);
#else
    return data->get_string_id_value(data->get_selection_handle(appearance),
        value_name == _string_id_value ? _string_id_name : _string_id_description, value);
#endif
}

#if defined(HALO3_64BIT)
bool c_settings_appearance_model_sidebar_items_datasource::variant_shown()
{
    if (!m_profile || appearance_variant_area() == 0)
        return false;
    s_player_appearance appearance = {};
    get_profile_appearance(m_profile, appearance);
    if (m_screen) // the character being chosen, not only the one confirmed
        apply_focused_appearance_selection(m_screen, appearance, false);
    if (appearance.model_choice != spartan)
        return false;
    const long unlockable = model_customization_variant_unlockable(appearance.model_permutations[spartan][k_appearance_body_region]);
    return unlockable != NONE && m_profile->get_hidden_unlockable_unlocked(unlockable);
}

long c_settings_appearance_model_sidebar_items_datasource::get_current_item_count()
{
    return c_gui_data_proxy::get_current_item_count() + (variant_shown() ? 1 : 0);
}

long c_settings_appearance_model_sidebar_items_datasource::get_next_element_handle(long element_handle)
{
    if (element_handle == variant_handle())
        return NONE;
    const long next = c_gui_data_proxy::get_next_element_handle(element_handle);
    return next == NONE && element_handle != NONE && variant_shown() ? variant_handle() : next;
}

long c_settings_appearance_model_sidebar_items_datasource::get_previous_element_handle(long element_handle)
{
    if (element_handle != variant_handle())
        return c_gui_data_proxy::get_previous_element_handle(element_handle);
    long last = c_gui_data_proxy::get_first_element_handle();
    for (long next = last; next != NONE; next = c_gui_data_proxy::get_next_element_handle(next))
        last = next;
    return last;
}

bool c_settings_appearance_model_sidebar_items_datasource::get_integer_value(long element_handle, long value_name, long *value)
{
    return element_handle != variant_handle() && c_gui_data_proxy::get_integer_value(element_handle, value_name, value);
}

bool c_settings_appearance_model_sidebar_items_datasource::get_text_value(long element_handle, long value_name,
    c_static_wchar_string<1024> *value)
{
    return element_handle != variant_handle() && c_gui_data_proxy::get_text_value(element_handle, value_name, value);
}

bool c_settings_appearance_model_sidebar_items_datasource::get_element(long element_handle, void *element, long element_size)
{
    return element_handle != variant_handle() && c_gui_data_proxy::get_element(element_handle, element, element_size);
}
#endif

// ODST 0x82572db0.
long c_model_customization_selections_datasource::get_current_item_count_internal()
{
    return visit_selections([](long, long, long, long, const s_multiplayer_customized_model_permutation &, bool) { return false; });
}

void c_model_customization_selections_datasource::get_column_names(
    long *const column_names, long *column_count)
{
    *column_count = 0;
    add_column_name(column_names, column_count, _string_id_value);
    add_column_name(column_names, column_count, _string_id_name);
    add_column_name(column_names, column_count, _string_id_description);
    add_column_name(column_names, column_count, _start_menu_string_model);
}

// ODST 0x82572f08.
bool c_model_customization_selections_datasource::get_integer_value(
    long element_handle, long value_name, long *value)
{
    if (element_handle < 0 || (value_name != _string_id_value && value_name != _start_menu_string_model))
        return false;
    bool found = false;
    visit_selections([&](long handle, long model, long, long index, const s_multiplayer_customized_model_permutation &, bool) {
        if (handle != element_handle)
            return false;
        *value = value_name == _start_menu_string_model ? model : index;
        return found = true;
    });
    return found;
}

// ODST 0x82573040.
bool c_model_customization_selections_datasource::get_string_id_value(
    long element_handle, long value_name, long *value)
{
    if (element_handle < 0 || (value_name != _string_id_name && value_name != _string_id_description &&
        value_name != _start_menu_string_model))
        return false;
    bool found = false;
    visit_selections([&](long handle, long model, long region, long index, const s_multiplayer_customized_model_permutation &permutation, bool unlocked) {
        if (handle != element_handle)
            return false;
        if (value_name == _start_menu_string_model)
            *value = model;
        else if (value_name == _string_id_name)
            *value = unlocked ? permutation.name : _string_id_locked;
        else
            *value = unlocked ? permutation.description : _string_id_locked_description;
#if defined(HALO3_64BIT)
        // PC: the Variant's Yes describes the character's own look
        if (value_name == _string_id_description && model == spartan && region == k_appearance_variant_region && index == 1 && m_profile) {
            s_player_appearance appearance = {};
            get_profile_appearance(m_profile, appearance);
            const long body = appearance.model_permutations[spartan][k_appearance_body_region];
            if (body == 3)
                *value = k_port_string_id_survival_variant_romeo_description;
            else if (body == 4)
                *value = k_port_string_id_survival_variant_buck_description;
        }
#endif
        return found = true;
    });
    return found;
}

// ODST 0x825731f0. Handles span both character groups and exclude hidden rows.
long c_model_customization_selections_datasource::get_selection_handle(const s_player_appearance &appearance) const
{
    long selected_handle = NONE;
    visit_selections([&](long handle, long model, long region, long index, const s_multiplayer_customized_model_permutation &, bool) {
        if (model != appearance.model_choice || region >= 4 || index != appearance.model_permutations[model][region])
            return false;
        selected_handle = handle;
        return true;
    });
    return selected_handle;
}

static c_gui_list_widget *appearance_sidebar(c_gui_screen_widget *screen)
{
    return static_cast<c_gui_list_widget *>(screen->get_child_widget(_gui_list_widget, _start_menu_string_start_menu_items));
}

// ODST 0x82574140.
static bool get_focused_appearance_area(c_gui_screen_widget *screen, long *area)
{
    c_gui_list_widget *sidebar = appearance_sidebar(screen);
    c_gui_data *data = sidebar ? sidebar->get_data() : NULL;
    return data && data->get_string_id_value(sidebar->get_focused_element_handle(), _string_id_name, area) &&
        is_appearance_selection_area(*area);
}

// ODST 0x82573bd8. Start with the profile and apply the active submenu's selection.
static void apply_focused_appearance_selection(c_gui_screen_widget *screen, s_player_appearance &appearance,
    bool preview_locked_selection)
{
    c_gui_widget *focused = screen->get_focused_widget();
    c_gui_list_widget *list = focused ? gui_widget_get_parent_list_widget(focused) : NULL;
    if (list && list->is_submenu() && is_appearance_selection_area(appearance_list_area(list)))
    {
        c_gui_data *data = list->get_data();
        long handle = list->get_focused_element_handle();
        long name;
        if (data && data->get_string_id_value(handle, _string_id_name, &name))
        {
            if (name == _string_id_locked && !preview_locked_selection)
                handle = data->get_first_element_handle();
            long model;
            long value;
            if (data->get_integer_value(handle, _start_menu_string_model, &model) &&
                data->get_integer_value(handle, _string_id_value, &value) &&
                (unsigned long)model < k_appearance_character_group_count)
            {
                if (list->m_name == _string_id_body)
                {
                    appearance.model_choice = (signed char)model;
                    appearance.model_permutations[model][k_appearance_body_region] = (unsigned char)value;
                }
                else
                {
                    const long current_model = (unsigned long)appearance.model_choice < k_appearance_character_group_count
                        ? appearance.model_choice : 0;
                    // PC: the Helmet's or the Variant's region
                    appearance.model_permutations[current_model][appearance_selection_region(appearance_list_area(list))] =
                        (unsigned char)value;
                }
            }
        }
    }
    apply_helmet_restriction(appearance);
}

// @address 0x4bafc8 ?initialize@c_start_menu_settings_appearance_model@@UAAXXZ
void c_start_menu_settings_appearance_model::initialize()
{
    gui_screen_widget_initialize(this);
    add_game_tag_parser(new(0, 0, _ui_allocation_marker_dummy) c_magic_string_game_tag_parser(L"<part-description", this, parse_xml_part_description));
    add_game_tag_parser(new(0, 0, _ui_allocation_marker_dummy) c_magic_string_game_tag_parser(L"<part-count-current", this, parse_xml_part_count_current));
    add_game_tag_parser(new(0, 0, _ui_allocation_marker_dummy) c_magic_string_game_tag_parser(L"<part-count-total", this, parse_xml_part_count_total));
}

// ODST 0x82573730 is the screen update, including helmet availability.
void c_start_menu_settings_appearance_model::update(unsigned long current_milliseconds)
{
    c_start_menu_pane_screen_widget::update(current_milliseconds);
    c_player_profile_interface *profile = get_appearance_profile(this);
    c_gui_list_widget *sidebar = appearance_sidebar(this);
    c_gui_data *sidebar_data = sidebar ? sidebar->get_data() : NULL;
    if (profile && sidebar_data)
    {
        s_player_appearance appearance = {};
        get_profile_appearance(profile, appearance);
        for (c_gui_widget *item = gui_widget_find_child_by_name(sidebar, _gui_list_item_widget); item;
            item = gui_widget_get_next_sibling_of_type(item, _gui_list_item_widget))
        {
            long area;
            if (sidebar_data->get_string_id_value(item->get_element_handle(), _string_id_name, &area) &&
                area == _start_menu_string_helmet)
                item->set_enabled(forced_helmet(appearance) == NONE);
        }
    }
    update_model_widget();
}

// @address 0x4bc288 ?update_render_state@c_start_menu_settings_appearance_model@@UAAXK@Z
void c_start_menu_settings_appearance_model::update_render_state(unsigned long current_milliseconds)
{
    const c_player_profile_interface *profile = get_appearance_profile(this);
    c_gui_widget::update_render_state(current_milliseconds);
    if (!profile)
        return;
    const long color = profile->customization.primary_change_color;
    c_gui_widget *child = get_child_widget(_gui_bitmap_widget, _start_menu_string_base_color);
    while (child != 0)
    {
        if (child->m_name == _start_menu_string_base_color)
            tint_widget_to_change_color(child, color, false);
        child = gui_widget_get_next_sibling_of_type(child, _gui_bitmap_widget);
    }
}

// ODST 0x82573a18 refreshes the portrait from the pending selection.
void c_start_menu_settings_appearance_model::update_model_widget(bool)
{
    c_gui_model_widget *model = get_appearance_model_widget();
    c_player_profile_interface *profile = get_appearance_profile(this);
    if (model && profile)
    {
        s_player_appearance appearance = {};
        get_profile_appearance(profile, appearance);
        apply_focused_appearance_selection(this, appearance, false);
        model->set_player_appearance(&appearance, NONE);
    }
}

void c_start_menu_settings_appearance_model::add_model_customization_selections_datasource(long name, e_controller_index controller)
{
    c_player_profile_interface *profile = controller_get(controller)->get_player_profile_interface();
    auto *data = new(0, 0, _ui_allocation_marker_dummy) c_model_customization_selections_datasource(profile, name);
    if (data)
    {
        if (data->initialize(name))
            add_datasource(data);
        else
            ui_track_delete<c_gui_data>(data);
    }
}

// ODST 0x825735c0.
void c_start_menu_settings_appearance_model::initialize_datasource()
{
    gui_screen_widget_initialize_datasource(this);
    c_player_profile_interface *profile = get_appearance_profile(this);
    if (!profile)
        return;

    c_gui_data *base = find_data(_start_menu_string_start_menu_game_items, NULL);
    if (base)
    {
        auto *data = new(0, 0, _ui_allocation_marker_dummy)
            c_settings_appearance_model_sidebar_items_datasource(base, profile, this);
        if (data)
        {
            if (data->initialize())
                add_datasource(data);
            else
                ui_track_delete<c_gui_data>(data);
        }
    }
    const e_controller_index controller = get_any_responding_controller();
    add_model_customization_selections_datasource(_string_id_body, controller);
    add_model_customization_selections_datasource(_start_menu_string_helmet, controller);
#if defined(HALO3_64BIT)
    if (appearance_variant_area() != 0)
        add_model_customization_selections_datasource(appearance_variant_area(), controller);
#endif
}

#if !defined(_XBOX) || defined(__clang__)
extern long g_port_list_extra_rows, g_port_list_extra_rows_name; // src/interfacelibxbox/c_gui_widget.cpp
// PC: one sidebar row beyond the definition's two, for the Variant (shown only while the sidebar data has it)
void c_start_menu_settings_appearance_model::reload_assets()
{
    g_port_list_extra_rows = 1;
    g_port_list_extra_rows_name = _start_menu_string_start_menu_items;
    c_gui_screen_widget::reload_assets();
    g_port_list_extra_rows = 0;
    g_port_list_extra_rows_name = -1;
}

// PC: the Variant row opens Helmet's choices list (the screen's own left shoulder list is Halo 3's, laid out for
// another screen) with the Variant's No and Yes
bool c_start_menu_settings_appearance_model::handle_list_item_chosen(const c_controller_input_message *message,
    long list_name, c_gui_list_item_widget *list_item_widget, c_gui_data *datasource)
{
    if (list_item_widget && list_item_widget->get_element_handle() ==
        c_settings_appearance_model_sidebar_items_datasource::variant_handle())
    {
        if (list_item_widget->get_enabled() && appearance_variant_area() != 0)
            gui_widget_get_parent_list_widget(list_item_widget)->invoke_submenu(_start_menu_string_helmet,
                appearance_variant_area(), false);
        return true;
    }
    return c_start_menu_pane_screen_widget::handle_list_item_chosen(message, list_name, list_item_widget, datasource);
}
#endif

// ODST 0x82573e08.
bool c_start_menu_settings_appearance_model::handle_controller_input_message(const c_controller_input_message *message)
{
    if (message->get_event_type() == _event_type_button_press && message->get_component() == 0)
    {
        c_gui_widget *focused = get_focused_widget();
        c_gui_list_widget *list = focused && focused->get_type() == _gui_list_item_widget ?
            gui_widget_get_parent_list_widget(focused) : NULL;
        if (list && list->is_submenu() && is_appearance_selection_area(appearance_list_area(list)))
        {
            c_gui_data *data = list->get_data();
            const e_controller_index controller = message->get_controller();
            long name;
            if (data && data->get_string_id_value(focused->get_element_handle(), _string_id_name, &name))
            {
                if (name == _string_id_locked)
                    user_interface_play_sound(_ui_sound_error, m_core_definition.sound_override_index);
                else if ((unsigned long)controller < 4)
                {
                    c_player_profile_interface *profile = controller_get(controller)->get_player_profile_interface();
                    s_player_appearance appearance = {};
                    get_profile_appearance(profile, appearance);
                    apply_focused_appearance_selection(this, appearance, false);
                    profile->set_player_model_choice((e_player_model_choice)appearance.model_choice, true);
                    for (long model = 0; model < k_appearance_character_group_count; ++model)
                    {
                        profile->set_model_customization_selection((e_player_model_choice)model, k_appearance_body_region,
                            appearance.model_permutations[model][k_appearance_body_region], true);
                        profile->set_model_customization_selection((e_player_model_choice)model, k_appearance_helmet_region,
                            appearance.model_permutations[model][k_appearance_helmet_region], true);
#if defined(HALO3_64BIT)
                        profile->set_model_customization_selection((e_player_model_choice)model, k_appearance_variant_region,
                            appearance.model_permutations[model][k_appearance_variant_region], true);
#endif
                    }
                    update_model_widget();
                    focused->handle_widget_back_out();
                }
            }
            return true;
        }
    }

#if defined(HALO3_64BIT)
    if (handle_appearance_model_input(message))
        return true;
#endif
    return c_start_menu_pane_screen_widget::handle_controller_input_message(message);
}

// ODST 0x82574058.
void c_start_menu_settings_appearance_model::submenu_invoked(c_gui_list_widget *list)
{
    if (!list || !is_appearance_selection_area(appearance_list_area(list)))
        return;
    c_player_profile_interface *profile = get_appearance_profile(this);
    auto *data = static_cast<c_model_customization_selections_datasource *>(find_data(appearance_list_area(list), NULL));
    if (profile && data)
    {
        s_player_appearance appearance = {};
        get_profile_appearance(profile, appearance);
        const long handle = data->get_selection_handle(appearance);
        if (handle != NONE)
            list->set_focused_element_handle(handle, false);
    }
}

static c_model_customization_selections_datasource *get_focused_appearance_data(c_gui_screen_widget *screen)
{
    long area;
    return screen && get_focused_appearance_area(screen, &area) ?
        static_cast<c_model_customization_selections_datasource *>(screen->find_data(area, NULL)) : NULL;
}

// ODST 0x825741e0.
bool parse_xml_part_description(void *widget, wchar_t *buffer, long buffer_length)
{
    auto *screen = static_cast<c_gui_screen_widget *>(widget);
    auto *data = get_focused_appearance_data(screen);
    c_player_profile_interface *profile = data ? get_appearance_profile(screen) : NULL;
    if (!profile)
        return false;

    s_player_appearance appearance = {};
    get_profile_appearance(profile, appearance);
    apply_focused_appearance_selection(screen, appearance, true);
    long description;
    c_static_wchar_string<1024> text;
    if (!data->get_string_id_value(data->get_selection_handle(appearance), _string_id_description, &description) ||
        !screen->get_string_by_string_id(description, &text))
        return false;
    text.copy_to(buffer, buffer_length);
    return true;
}

// ODST 0x82574330.
bool parse_xml_part_count_current(void *widget, wchar_t *buffer, long buffer_length)
{
    auto *screen = static_cast<c_gui_screen_widget *>(widget);
    auto *data = get_focused_appearance_data(screen);
    c_player_profile_interface *profile = data ? get_appearance_profile(screen) : NULL;
    if (!profile)
        return false;

    s_player_appearance appearance = {};
    get_profile_appearance(profile, appearance);
    apply_focused_appearance_selection(screen, appearance, true);
    const long handle = data->get_selection_handle(appearance);
    if (handle == NONE)
        return false;
    c_static_wchar_string<256> text;
    text.print(L"%d", handle - data->get_first_element_handle() + 1);
    text.copy_to(buffer, buffer_length);
    return true;
}

bool parse_xml_part_count_total(void *widget, wchar_t *buffer, long buffer_length)
{
    auto *data = get_focused_appearance_data(static_cast<c_gui_screen_widget *>(widget));
    if (!data)
        return false;
    c_static_wchar_string<256> text;
    text.print(L"%d", data->get_current_item_count());
    text.copy_to(buffer, buffer_length);
    return true;
}
