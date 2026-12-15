// interfacelibxbox/gui_screen_campaign_select_level.obj: from the records 0x4c3968 0x4c3978 0x4c3998 0x4c3be8 0x4c3c10 0x4c3d48 0x4c3e80 0x4c3f08 0x4c4460 0x4c45e0 0x4c4690 0x4c48e0
#include "interface/gui_screens/campaign/campaign_select_difficulty_message.h"
// @flags /TP /O2 /Oc
#include "interface/gui_pregame_setup_manager_types.h"
#include "interface/gui_screens/campaign/gui_screen_campaign_select_difficulty.h"
#include "memory/static_arrays.h"
#include "interface/gui_pregame_setup_manager.h"
#include "interface/gui_screen_campaign_select_level_externs.h"
#include "interface/user_interface_utilities.h"
#include "interface/custom_map_image_types.h"
#include "interface/gui_selected_items.h"
#include "interface/gui_screens/campaign/campaign_select_level_string_ids.h"
#include "interface/gui_screens/start_menu/start_menu_string_ids.h"
#include "tag_files/string_ids.h"
#include "interface/c_gui_list_item_widget.h"
#include "interface/controller_types.h"
#include "interface/controller_inline.h"
#include "interface/c_player_profile.h"
#include "main/levels.h"
#include <string.h>
#include "shell/shell.h"
#include "game/game_types.h"
#include "interface/gui_widget_types.h"
#include "interface/gui_data.h"
#include "interface/gui_screens/scoreboard/gui_screen_scoreboard.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_session.h"
#include "saved_games/saved_game_files.h"
#include "saved_games/campaign_autosave.h"
#include "interface/gui_screens/campaign/gui_screen_campaign_select_level.h"
#include "saved_games/content_catalogue.h"
#include "interface/c_gui_bitmap_widget.h"
#include "interface/c_gui_text_widget.h"
#include "interface/c_gui_widget.h"
#include "interface/gui_selected_items_level.h"
// @address 0x4c3d48 ?post_initialize@c_gui_screen_campaign_select_level@@UAAXXZ





#include "interface/gui_widget.h"
#include "interface/game_tag_parser.h"
#include "interface/c_gui_list_widget.h"

#include "interface/user_interface_messages.h"
#include "interface/c_gui_screen_widget.h"
#include <new>
#include "interface/gui_custom_bitmap_widget.h"
#include <stdlib.h>
#include "text/unicode.h"
#include "interface/gui_screens/campaign/campaign_select_level_message.h"
#include "interface/user_interface_sound.h"
#include "networking/logic/network_session_interface.h"
#include "interface/gui_game_mode_types.h"
#include "interface/gui_widget_navigation.h"
#include "interface/c_controller.h"
#include "cseries/cseries_unicode.h"
#include "game/odst_campaign_maps.h"
#include "interface/gui_campaign_skulls.h"
#include "interface/gui_screens/pregame_lobby/gui_screen_pregame_lobby_campaign.h"
#include "interface/user_interface_allocation.h"
#include "interface/user_interface_text_parser.h"
#include "main/levels_globals.h"
#include "main/levels_map_datum_types.h"
#include "networking/logic/network_session_game_setup.h"
#include <time.h>

typedef c_gui_data gui_screen_campaign_select_level_element;



typedef c_gui_level_selected_item gui_screen_campaign_select_level_selected_item;
typedef char campaign_selection_campaign_offset[(sizeof(void *) != 4 || ((offsetof(c_gui_level_selected_item, m_sort_key) == 0x190))) ? 1 : -1];
typedef char campaign_selection_map_offset[(sizeof(void *) != 4 || ((offsetof(c_gui_level_selected_item, m_map_id) == 0x194))) ? 1 : -1];
typedef char campaign_selection_locked_offset[(sizeof(void *) != 4 || ((offsetof(c_gui_level_selected_item, m_flag3) == 0x198))) ? 1 : -1];
typedef char campaign_selection_insertion_offset[(sizeof(void *) != 4 || ((offsetof(c_gui_level_selected_item, m_extra) == 0x19a))) ? 1 : -1];




typedef char campaign_select_level_mode_offset[(sizeof(void *) != 4 || ((offsetof(c_gui_screen_campaign_select_level, m_mode) == 0x1a88) )) ? 1 : -1];
typedef char campaign_select_level_campaign_offset[
    (sizeof(void *) != 4 || ((offsetof(c_gui_screen_campaign_select_level, m_campaign_id) == 0x1a8c) )) ? 1 : -1];
typedef char campaign_select_level_map_offset[(sizeof(void *) != 4 || ((offsetof(c_gui_screen_campaign_select_level, m_map_id) == 0x1a90) )) ? 1 : -1];

#include "interface/gui_campaign_insertion_datasource.h"
// @address 0x53a60 ??_7c_gui_campaign_insertion_datasource@@6B@

// @address 0x4c3e80 ?create_bitmap_widget@c_gui_screen_campaign_select_level@@UAAPAVc_gui_bitmap_widget@@PBUs_runtime_bitmap_widget_definition@@@Z
c_gui_bitmap_widget * c_gui_screen_campaign_select_level::create_bitmap_widget(const s_runtime_bitmap_widget_definition *definition)
{
    if (definition->name == _campaign_select_level_string_level_image)
    {
        void *memory = user_interface_malloc_tracked(sizeof(c_gui_custom_bitmap_widget), 0, 0);
        if (memory != 0)
        {
            return new (memory) c_gui_custom_bitmap_widget();
        }
    }
    else
    {
        void *memory = user_interface_malloc_tracked(sizeof(c_gui_bitmap_widget), 0, 0);
        if (memory != 0)
        {
            return new (memory) c_gui_bitmap_widget();
        }
    }
    return 0;
}

// @address 0x4c3968 ?get_current_item_count_internal@c_gui_campaign_insertion_datasource@@MAAJXZ
long c_gui_campaign_insertion_datasource::get_current_item_count_internal()
{
    return m_count;
}

// @address 0x4c3978 ?initialize@c_gui_campaign_insertion_datasource@@UAA_NJ@Z
bool c_gui_campaign_insertion_datasource::initialize(long name)
{
    m_name = name;
    m_count = 0;
    m_flags = 1;
    return 1;
}
#define TEST_BIT16(flags, bit) (_rotl((flags), 32 - (bit)) & 1)



// match: 0x4c4690 reads profile+0x38 (look_sensitivity), despite using it as difficulty.
// The existing field-disputes.tsv entry records the discrepancy with difficulty at +0xc0.




#if !defined(HALO3_64BIT)
static __forceinline bool gui_screen_campaign_select_level_insertion_unlocked(
    const c_player_profile_interface *profile, short level_index, short insertion_index)
{
    bool unlocked = false;
    if (level_index >= 0 && level_index < 32)
        if (insertion_index >= 0 && insertion_index < 4)
        {
            long index = level_index * 4 + insertion_index;
            unlocked = (profile->campaign.campaign_map_completion[index >> 5] & (1 << (index & 31))) != 0;
        }
    return unlocked;
}
#endif

// @address 0x4c3998 ?update_insertions@c_gui_campaign_insertion_datasource@@QAAFJJ@Z
short c_gui_campaign_insertion_datasource::update_insertions(long campaign_id, long map_id)
{
    short unlocked_count = 0;
    levels_insertion_datum insertion;
    if (levels_try_and_get_insertion(map_id, &insertion))
    {
        long level_index = (short)levels_get_campaign_map_index(campaign_id, map_id);
        if (map_id != -1)
        {
            m_flags = 0;
            m_count = MIN(insertion.insertion_count, (long)NUMBEROF(m_names));
            for (short insertion_index = 0; insertion_index < m_count; insertion_index++)
            {
                ustrnzcpy_inline(m_names[insertion_index], insertion.names[insertion_index], 32);
                ustrnzcpy_inline(m_descriptions[insertion_index], insertion.descriptions[insertion_index], 128);
            }
            for (e_controller_index controller_index = first_controller();
                controller_index != _controller_index_none;
                controller_index = next_controller(controller_index))
            {
                s_controller *controller = controller_get(controller_index);
                bool signed_in = ((const c_controller_interface *)controller)->is_signed_in_to_machine() || TEST_BIT16(controller->flags, 2);
                if (signed_in)
                {
                    const c_player_profile_interface *profile = controller->get_player_profile_interface();
#if defined(HALO3_64BIT)
                    const unsigned short completion = profile->get_campaign_insertion_completion((short)level_index) | 1u;
#endif
                    for (long insertion_index = 0; insertion_index < m_count; insertion_index++)
                    {
#if defined(HALO3_64BIT)
                        if ((m_flags & (1u << insertion_index)) == 0 && (completion & (1u << insertion_index)))
#else
                        if ((m_flags & (1 << insertion_index)) == 0 &&
                            (gui_screen_campaign_select_level_insertion_unlocked(profile, level_index, (short)insertion_index) || insertion_index == 0))
#endif
                        {
                            unlocked_count++;
                            m_flags |= 1 << insertion_index;
                        }
                    }
                }
            }
        }
    }
    return unlocked_count;
}


// @address 0x4c3be8 ?get_column_names@c_gui_campaign_insertion_datasource@@UAAXQAJPAJ@Z
void c_gui_campaign_insertion_datasource::get_column_names(long *const value_name, long *count)
{
    *count = 0;
    *value_name = _campaign_select_level_string_insertion_point;
    *count = *count + 1;
}

// @address 0x4c3c10 ?get_text_value@c_gui_campaign_insertion_datasource@@UAA_NJJPAV?$c_static_wchar_string@$0EAA@@@@Z
bool c_gui_campaign_insertion_datasource::get_text_value(long element_handle, long value_name, c_static_wchar_string<1024> *value)
{
    bool result = false;
    if (element_handle >= 0 && element_handle < m_count)
    {
        switch (value_name)
        {
        case _campaign_select_level_string_insertion_point:
            if ((m_flags & (1 << element_handle)) != 0)
            {
                value->set(m_names[element_handle]);
                result = true;
            }
            else
            {
                if (text_group_get_string(m_string_list_tag_index, _campaign_select_level_string_insertion_point_locked, value))
                {
                    result = true;
                }
            }
            break;
        case _campaign_select_level_string_insertion_point_description:
            if ((m_flags & (1 << element_handle)) != 0)
            {
                value->set(m_descriptions[element_handle]);
                result = true;
            }
            else
            {
                text_group_get_string(m_string_list_tag_index, _campaign_select_level_string_insertion_point_description_locked, value);
                result = true;
            }
            break;
        }
    }
    return result;
}



// ---- ODST Firefight arena picker (survival_select_level) ----

#if defined(HALO3_64BIT)
extern "C" unsigned int port_string_id_translate(unsigned int odst_string_id); // port/data/string_id_map.h
#endif
// ODST-only global strings for an arena the local profiles have not unlocked (ODST numbering)
static const unsigned long k_survival_select_level_odst_string_survival_level_locked = 0x10520;
static const unsigned long k_survival_select_level_odst_string_survival_level_locked_description = 0x10521;
enum
{
    _campaign_select_level_odst_string_ui_date_time_format = 0x129,
    _campaign_select_level_odst_string_level_description = 0x100dc,
    _campaign_select_level_odst_string_resume_campaign = 0x1010b,
    _campaign_select_level_odst_string_resume_campaign_disabled = 0x1010c,
    _campaign_select_level_odst_string_resume_coop = 0x1010d,
    _campaign_select_level_odst_string_replay_level = 0x1010f,
    _campaign_select_level_odst_string_resume_solo_no_save = 0x10120,
    _campaign_select_level_odst_string_resume_solo_only = 0x10121,
    _campaign_select_level_odst_string_resume_coop_no_save = 0x10122,
    _campaign_select_level_odst_string_resume_coop_only = 0x10123,
    _campaign_select_level_odst_string_select_level = 0x102f0,
    _campaign_select_level_odst_string_list_subarrow = 0x10301,
    _campaign_select_level_odst_string_level_image = 0x10351,
    _campaign_select_level_odst_string_overwrite_solo_save = 0x3001f,
    _campaign_select_level_odst_string_overwrite_coop_save = 0x30020
};

static long survival_select_level_odst_string_id(unsigned long odst_string_id)
{
#if defined(HALO3_64BIT)
    return (long)port_string_id_translate((unsigned int)odst_string_id);
#else
    return (long)odst_string_id;
#endif
}

static long campaign_select_level_find_action_handle(c_gui_data *select_data, long action_name)
{
    if (!select_data)
        return -1;
    for (long handle = select_data->get_first_element_handle(); handle != -1; handle = select_data->get_next_element_handle(handle))
    {
        long name = -1;
        if (select_data->get_string_id_value(handle, _string_id_name, &name) && name == action_name)
            return handle;
    }
    return select_data->get_first_element_handle();
}

// ODST 0x8257c368 & 0x8257c450: disable and grey out unavailable Resume Solo / Resume Co-op entries.
static void campaign_select_level_apply_disabled_items(
    c_gui_screen_campaign_select_level *screen, c_gui_list_widget *select_list, c_gui_data *select_data)
{
    if (!select_list || !select_data)
        return;
    const long solo_sid = survival_select_level_odst_string_id(_campaign_select_level_odst_string_resume_campaign);
    const long coop_sid = survival_select_level_odst_string_id(_campaign_select_level_odst_string_resume_coop);
    for (c_gui_widget *item = gui_widget_find_child_by_name(select_list, _gui_list_item_widget); item;
        item = gui_widget_get_next_list_item(item, true))
    {
        long name = -1;
        if (!select_data->get_string_id_value(static_cast<c_gui_list_item_widget *>(item)->get_element_handle(), _string_id_name, &name))
            continue;
        if ((name == solo_sid && !screen->m_can_resume_solo) || (name == coop_sid && !screen->m_can_resume_coop))
        {
            item->set_enabled(false);
            item->start_animation_at_time(_animation_state_custom0, (unsigned long)-1, true);
        }
    }
}

// ODST 0x8257bf48: populate the resume preview from the active session.
static void campaign_select_level_update_resume_panel(c_gui_screen_campaign_select_level *screen)
{
    c_gui_widget *resume_group = screen->get_child_widget(_gui_group_widget,
        survival_select_level_odst_string_id(_campaign_select_level_odst_string_resume_campaign));
    if (!resume_group)
        return;
    e_campaign_id campaign_id = _campaign_id_none;
    e_map_id map_id = _map_id_none;
    if (network_life_cycle_session_get_map(&campaign_id, &map_id))
    {
        c_gui_bitmap_widget *map = resume_group->get_child_bitmap_widget(
            survival_select_level_odst_string_id(_campaign_select_level_odst_string_level_image));
        if (map)
            static_cast<c_gui_custom_bitmap_widget *>(map)->set_map_image(_custom_map_image_type_small, map_id, true);

        levels_map_datum level;
        if (levels_try_and_get_datum(g_level_globals.map_levels, map_id, (s_datum *)&level))
        {
            c_gui_text_widget *description = resume_group->get_child_text_widget(
                survival_select_level_odst_string_id(_campaign_select_level_odst_string_level_description));
            if (description)
                description->set_text(level.description);
        }
    }
    gui_campaign_update_skull_bitmaps(resume_group, network_life_cycle_session_get_primary_skulls(),
        network_life_cycle_session_get_global_map_precache_status());
}

// ODST 0x8257cce0: manage visibility/enabled state of resume_campaign, resume_campaign_disabled, replay_level,
// select_level and level lists based on which list currently has focus.
static c_gui_widget *campaign_select_level_update_replay_group(
    c_gui_screen_campaign_select_level *screen, c_gui_list_widget *levels, bool *out_show_replay)
{
    const long solo_sid = survival_select_level_odst_string_id(_campaign_select_level_odst_string_resume_campaign);
    const long disabled_sid = survival_select_level_odst_string_id(_campaign_select_level_odst_string_resume_campaign_disabled);
    const long coop_sid = survival_select_level_odst_string_id(_campaign_select_level_odst_string_resume_coop);
    const long replay_sid = survival_select_level_odst_string_id(_campaign_select_level_odst_string_replay_level);
    const long select_sid = survival_select_level_odst_string_id(_campaign_select_level_odst_string_select_level);

    c_gui_widget *resume = screen->get_child_widget(_gui_group_widget, solo_sid);
    c_gui_widget *resume_disabled = screen->get_child_widget(_gui_group_widget, disabled_sid);
    c_gui_widget *replay = screen->get_child_widget(_gui_group_widget, replay_sid);
    c_gui_list_widget *select = screen->get_child_list_widget(select_sid);

    if (levels && levels->within_focus_chain())
    {
        if (resume) resume->set_visible(false);
        if (resume_disabled) resume_disabled->set_visible(false);
        if (replay) replay->set_visible(true);
        if (select) select->set_enabled(false);
        if (out_show_replay) *out_show_replay = true;
        return replay ? replay : screen;
    }

    if (select && select->within_focus_chain())
    {
        c_gui_data *select_data = screen->get_data(select_sid, 0);
        long focused_name = -1;
        if (select_data && select_data->get_string_id_value(select->get_focused_element_handle(), _string_id_name, &focused_name))
        {
            bool show_resume = (focused_name == solo_sid && screen->m_can_resume_solo) ||
                (focused_name == coop_sid && screen->m_can_resume_coop);
            bool show_disabled = (focused_name == solo_sid && !screen->m_can_resume_solo) ||
                (focused_name == coop_sid && !screen->m_can_resume_coop);
            bool show_replay = (focused_name == replay_sid);

            if (resume) resume->set_visible(show_resume);
            if (resume_disabled)
            {
                resume_disabled->set_visible(show_disabled);
                if (show_disabled)
                {
                    c_gui_text_widget *reason = resume_disabled->get_child_text_widget(disabled_sid);
                    if (reason)
                    {
                        long player_count = user_interface_squad_get_player_count();
                        long reason_sid = 0;
                        if (focused_name == solo_sid)
                        {
                            if (player_count > 1)
                                reason_sid = survival_select_level_odst_string_id(_campaign_select_level_odst_string_resume_solo_only);
                            else if (!screen->m_can_resume_solo)
                                reason_sid = survival_select_level_odst_string_id(_campaign_select_level_odst_string_resume_solo_no_save);
                        }
                        else if (focused_name == coop_sid)
                        {
                            if (player_count == 1)
                                reason_sid = survival_select_level_odst_string_id(_campaign_select_level_odst_string_resume_coop_only);
                            else if (!screen->m_can_resume_coop)
                                reason_sid = survival_select_level_odst_string_id(_campaign_select_level_odst_string_resume_coop_no_save);
                        }
                        reason->set_text_from_string_id(screen, reason_sid);
                    }
                }
            }
            if (replay) replay->set_visible(show_replay);
            if (show_resume)
                campaign_select_level_update_resume_panel(screen);
            if (out_show_replay) *out_show_replay = show_replay;
        }
        else if (out_show_replay)
        {
            *out_show_replay = false;
        }
        if (levels) levels->set_enabled(false);
        return replay ? replay : screen;
    }

    if (out_show_replay) *out_show_replay = true;
    return replay ? replay : screen;
}

// The picker serves the Firefight lobby while the squad's ui game mode is Firefight (ODST 0x8257d134).
static bool survival_select_level_in_survival()
{
    return network_life_cycle_squad_session_get_ui_game_mode() == _gui_game_mode_survival;
}

static void survival_select_level_add_entry(c_gui_survival_level_datasource *datasource, const wchar_t *title,
    const wchar_t *description, long campaign_id, long map_id, short insertion_point, bool locked)
{
    s_gui_level_list_entry &entry = datasource->m_entries[datasource->m_item_count];
    ustrnzcpy(entry.m_name, title, (long)(sizeof(entry.m_name) / sizeof(entry.m_name[0])));
    c_gui_level_selected_item *item = new (&entry.m_item) c_gui_level_selected_item();
    *static_cast<c_gui_simple_selected_item *>(item) = c_gui_simple_selected_item(_gui_selected_item_campaign, title, description,
        (c_gui_selected_item::e_special_item_type)2, _gui_selected_item_location_none, 0, 0);
    item->m_sort_key = campaign_id;
    item->m_map_id = (e_map_id)map_id;
    item->m_flag3 = locked;
    item->m_extra = (unsigned short)insertion_point;
    datasource->m_item_count++;
}

// ODST 0x8257ba60: see c_gui_survival_level_datasource (gui_screen_campaign_select_level.h)
bool c_gui_survival_level_datasource::initialize_levels(long controller, long name, long campaign)
{
    m_name = name;
    m_item_count = 0;
    c_player_profile_interface *profile = controller_get((e_controller_index)controller)->get_player_profile_interface();
    if (!profile)
        return true;
    long map_ids[64];
    long map_count = 64;
    levels_get_campaign_map_ids(campaign, map_ids, &map_count);
    for (long map_index = 0; map_index < map_count; map_index++)
    {
        levels_insertion_datum insertion;
        if (!levels_try_and_get_insertion(map_ids[map_index], &insertion))
            continue;
        for (short insertion_index = 0; insertion_index < k_levels_maximum_insertion_points; insertion_index++)
        {
            unsigned char flags = insertion.flags[insertion_index];
            if ((flags & 0x1) == 0)
                continue;
            if (m_item_count >= (long)(sizeof(m_entries) / sizeof(m_entries[0])))
                return true;
            if (gui_survival_insertion_unlocked(profile, map_index, flags))
            {
                survival_select_level_add_entry(this, insertion.names[insertion_index], insertion.descriptions[insertion_index],
                    campaign, insertion.unique_id, insertion_index, false);
            }
            else
            {
                wchar_t title[1024];
                wchar_t description[1024];
                if (user_interface_global_string_get(
                        survival_select_level_odst_string_id(k_survival_select_level_odst_string_survival_level_locked), (unsigned short *)title) &&
                    user_interface_global_string_get(
                        survival_select_level_odst_string_id(k_survival_select_level_odst_string_survival_level_locked_description),
                        (unsigned short *)description))
                {
                    survival_select_level_add_entry(this, title, description, campaign, insertion.unique_id, insertion_index, true);
                }
            }
        }
    }
    return true;
}

void c_load_survival_select_level_screen_message::apply_initial_state(c_gui_screen_widget *screen) const
{
    c_load_campaign_select_level_screen_message::apply_initial_state(screen);
    static_cast<c_gui_screen_campaign_select_level *>(screen)->m_insertion_point = m_insertion_point;
}

static __forceinline gui_screen_campaign_select_level_selected_item *gui_screen_campaign_select_level_get(
    gui_screen_campaign_select_level_element *data, long index)
{
    return (gui_screen_campaign_select_level_selected_item *)data->get_gui_selected_item(index);
}

// ODST 0x8257c628: select the active level in the level list and optionally transfer focus to it.
static void campaign_select_level_focus_current_level(c_gui_screen_campaign_select_level *screen, bool transfer_focus)
{
    c_gui_data *data = screen->get_data(_campaign_select_level_string_level, 0);
    c_gui_list_widget *list = screen->get_child_list_widget(_campaign_select_level_string_level);
    if (!list || !data)
        return;
    long first_handle = data->get_first_element_handle();
    for (long item_index = first_handle; item_index != -1; item_index = data->get_next_element_handle(item_index))
    {
        gui_screen_campaign_select_level_selected_item *item = gui_screen_campaign_select_level_get(data, item_index);
        if (item != 0 && item->m_type == _gui_selected_item_campaign && item->m_sort_key == screen->m_campaign_id &&
            (item->m_map_id == screen->m_map_id || item->m_map_id == k_campaign_intro_map_id || item_index == first_handle) &&
            item->m_extra == (unsigned short)screen->m_insertion_point)
        {
            list->set_focused_element_handle(item_index, false);
            if (transfer_focus)
            {
                list->set_enabled(true);
                screen->transfer_focus_to_list(list, item_index, true, false);
            }
            if (item->m_map_id == screen->m_map_id)
                break;
        }
    }
}

// ODST 0x8257c538: return focus from the right-hand level list back to REPLAY MISSION in select_level.
static void campaign_select_level_return_to_select_level(c_gui_screen_campaign_select_level *screen)
{
    const long select_sid = survival_select_level_odst_string_id(_campaign_select_level_odst_string_select_level);
    c_gui_data *select_data = screen->get_data(select_sid, 0);
    c_gui_list_widget *select_list = screen->get_child_list_widget(select_sid);
    if (!select_data || !select_list)
        return;
    long replay_handle = campaign_select_level_find_action_handle(select_data,
        survival_select_level_odst_string_id(_campaign_select_level_odst_string_replay_level));
    select_list->set_enabled(true);
    campaign_select_level_apply_disabled_items(screen, select_list, select_data);
    screen->transfer_focus_to_list(select_list, replay_handle, false, true);
}

static bool campaign_select_level_parse_time(void *context, wchar_t *output, long capacity)
{
    const struct tm *time = static_cast<const struct tm *>(context);
    usnzprintf(output, capacity, L"%02d:%02d", time->tm_hour, time->tm_min);
    return true;
}

// ODST 0x8252e9f0: the resume panel uses the localized date and time format.
static bool campaign_select_level_format_last_played(__int64 time, c_static_wchar_string<1024> *date)
{
    struct tm local_time;
    if (_localtime64_s(&local_time, &time) != 0)
        return false;

    c_magic_string_game_tag_parser parsers[] = {
        c_magic_string_game_tag_parser(L"<loc_day", &local_time, user_interface_get_day_number),
        c_magic_string_game_tag_parser(L"<loc_month", &local_time, user_interface_get_month_number),
        c_magic_string_game_tag_parser(L"<loc_year", &local_time, user_interface_get_year_number),
        c_magic_string_game_tag_parser(L"<loc_time_hm", &local_time, campaign_select_level_parse_time)
    };
    for (long i = 0; i < 4; ++i)
        g_parse_manager.register_parser(&parsers[i], 'date');
    const bool formatted = user_interface_get_formatted_string(-1, 'date',
        survival_select_level_odst_string_id(_campaign_select_level_odst_string_ui_date_time_format), date->m_string, 1024);
    for (long i = 0; i < 4; ++i)
        user_interface_text_parser_unregister(&parsers[i], 'date');
    return (formatted && date->m_string[0]) || user_interface_get_date_string(time, date);
}

// ODST 0x8257d9c0: the date belongs to the focused resume action.
static bool campaign_select_level_parse_last_played_time(void *context, wchar_t *output, long capacity)
{
    c_gui_screen_campaign_select_level *screen = static_cast<c_gui_screen_campaign_select_level *>(context);
    c_gui_list_widget *list = screen->get_child_list_widget(
        survival_select_level_odst_string_id(_campaign_select_level_odst_string_select_level));
    if (!list || !list->get_enabled() || (unsigned long)screen->m_controller >= 4 || capacity <= 0)
        return false;

    c_gui_data *data = list->get_data();
    long name = -1;
    if (!data || !data->get_string_id_value(list->get_focused_element_handle(), _string_id_name, &name))
        return false;

    const c_player_profile_interface *profile = controller_get(screen->m_controller)->get_player_profile_interface();
    const unsigned __int64 *times = profile->campaign.last_campaign_played_time;
    unsigned __int64 time = 0;
    if (name == survival_select_level_odst_string_id(_campaign_select_level_odst_string_resume_campaign) && screen->m_can_resume_solo)
        time = times[0] > times[1] ? times[0] : times[1];
    else if (name == survival_select_level_odst_string_id(_campaign_select_level_odst_string_resume_coop) && screen->m_can_resume_coop)
        time = times[1];

    c_static_wchar_string<1024> date;
    if (!time || !campaign_select_level_format_last_played(time, &date))
        return false;
    date.copy_to(output, capacity);
    return true;
}

static void campaign_select_level_initialize_resume_item(c_gui_list_widget *list, long name, bool enabled)
{
    c_gui_list_item_widget *item = list->get_child_list_item_widget(survival_select_level_odst_string_id(name));
    if (item)
    {
        item->set_child_visible(_gui_bitmap_widget,
            survival_select_level_odst_string_id(_campaign_select_level_odst_string_list_subarrow), false);
        item->set_enabled(enabled);
        item->start_animation_at_time(_animation_state_custom0, (unsigned long)-1, true);
    }
}

// ODST 0x8257c830
void c_gui_screen_campaign_select_level::initialize()
{
#if defined(HALO3_64BIT)
    m_insertion_completion_level = -1;
#endif
    c_gui_screen_widget::initialize();
    add_game_tag_parser(new (0, 0, _ui_allocation_marker_dummy) c_magic_string_game_tag_parser(
        L"<difficulty", this, parse_xml_lobby_campaign_difficulty));
    add_game_tag_parser(new (0, 0, _ui_allocation_marker_dummy) c_magic_string_game_tag_parser(
        L"<metagame-scoring", this, parse_xml_lobby_campaign_metagame_scoring));
    add_game_tag_parser(new (0, 0, _ui_allocation_marker_dummy) c_magic_string_game_tag_parser(
        L"<last-played-time", this, campaign_select_level_parse_last_played_time));
    add_game_tag_parser(new (0, 0, _ui_allocation_marker_dummy) c_magic_string_game_tag_parser(
        L"<insertion-point", this, parse_xml_lobby_campaign_insertion_point));

    m_controller = controller_get_first_signed_in_controller();
    m_can_resume_solo = false;
    m_can_resume_coop = false;
    // PC: a Digsite mission keeps no saved game: nothing to resume or overwrite
    if ((unsigned long)m_controller < 4 && !gui_digsite_lobby_active())
    {
        const long player_count = user_interface_squad_get_player_count();
        game_options saved_options;
        const bool has_save = saved_game_files_read_game_options_for_player_count(m_controller, player_count, &saved_options);
        m_can_resume_solo = has_save && player_count == 1;
        m_can_resume_coop = has_save && player_count > 1;
    }

    c_gui_list_widget *select_list = get_child_list_widget(
        survival_select_level_odst_string_id(_campaign_select_level_odst_string_select_level));
    if (select_list)
    {
        campaign_select_level_initialize_resume_item(select_list, _campaign_select_level_odst_string_resume_campaign, m_can_resume_solo);
        campaign_select_level_initialize_resume_item(select_list, _campaign_select_level_odst_string_resume_coop, m_can_resume_coop);
    }
}

// ODST 0x8257cb30
void c_gui_screen_campaign_select_level::post_initialize()
{
    c_gui_screen_widget::post_initialize();
    const long select_sid = survival_select_level_odst_string_id(_campaign_select_level_odst_string_select_level);
    c_gui_data *select_data = get_data(select_sid, 0);
    c_gui_list_widget *select_list = get_child_list_widget(select_sid);
    if (select_data && select_list)
    {
        long initial_action = survival_select_level_odst_string_id(
            m_can_resume_solo ? _campaign_select_level_odst_string_resume_campaign :
            (m_can_resume_coop ? _campaign_select_level_odst_string_resume_coop : _campaign_select_level_odst_string_replay_level));
        long handle = campaign_select_level_find_action_handle(select_data, initial_action);
        campaign_select_level_apply_disabled_items(this, select_list, select_data);
        transfer_focus_to_list(select_list, handle, false, false);
    }
    bool transfer_to_levels = !(m_can_resume_solo || m_can_resume_coop) || !select_list;
    campaign_select_level_focus_current_level(this, transfer_to_levels);
}

// ODST 0x8257d548: Right enters the level list from REPLAY MISSION; Left / B returns to select_level.
bool c_gui_screen_campaign_select_level::handle_controller_input_message(const c_controller_input_message *message)
{
    const long select_sid = survival_select_level_odst_string_id(_campaign_select_level_odst_string_select_level);
    c_gui_data *select_data = get_data(select_sid, 0);
    c_gui_list_widget *select_list = get_child_list_widget(select_sid);
    c_gui_list_widget *levels = get_child_list_widget(_campaign_select_level_string_level);
    bool handled = false;
    e_event_type event_type = message->get_event_type();
    if (event_type == _event_type_tab_left)
    {
        if (levels && levels->within_focus_chain() && select_list)
        {
            campaign_select_level_return_to_select_level(this);
            handled = true;
        }
    }
    else if (event_type == _event_type_tab_right)
    {
        if (select_list && select_list->within_focus_chain() && select_data && levels)
        {
            long focused_name = -1;
            if (select_data->get_string_id_value(select_list->get_focused_element_handle(), _string_id_name, &focused_name) &&
                focused_name == survival_select_level_odst_string_id(_campaign_select_level_odst_string_replay_level))
            {
                campaign_select_level_focus_current_level(this, true);
            }
            handled = true;
        }
    }
    else if (event_type == _event_type_button_press && message->get_component() == _controller_component_button_b)
    {
        if (levels && levels->within_focus_chain() && select_list)
        {
            campaign_select_level_return_to_select_level(this);
            handled = true;
        }
    }
    if (!handled)
        handled = c_gui_screen_widget::handle_controller_input_message(message);
    return handled;
}


// @address 0x4c4460 ?initialize_datasource@c_gui_screen_campaign_select_level@@UAAXXZ
void c_gui_screen_campaign_select_level::initialize_datasource()
{
    c_gui_screen_widget::initialize_datasource();
    if (survival_select_level_in_survival())
    {
        // ODST 0x8257d134: the Firefight lobby lists the arenas instead of the campaign levels
        void *survival_memory = user_interface_malloc_tracked(sizeof(c_gui_survival_level_datasource), 0, 0);
        if (survival_memory != 0)
        {
            c_gui_survival_level_datasource *datasource = new (survival_memory) c_gui_survival_level_datasource();
            if (datasource->initialize_levels(this->get_any_responding_controller(), _campaign_select_level_string_level, m_campaign_id))
            {
                m_datasource[m_datasource_count] = (gui_screen_campaign_select_level_element *)datasource;
                m_datasource_count = m_datasource_count + 1;
            }
            else
            {
                datasource->~c_gui_survival_level_datasource();
                ::user_interface_free((void const *)(datasource));
            }
        }
        return;
    }
    void *memory = user_interface_malloc_tracked(sizeof(c_gui_level_subitem_selectable_item_datasource), 0, 0);
    if (memory != 0)
    {
        c_gui_level_subitem_selectable_item_datasource *datasource = new (memory) c_gui_level_subitem_selectable_item_datasource();
        if (datasource != 0)
        {
            e_controller_index controller = this->get_any_responding_controller();
            if (datasource->initialize_levels(controller, _campaign_select_level_string_level, m_campaign_id))
            {
                m_datasource[m_datasource_count] = (gui_screen_campaign_select_level_element *)datasource;
                m_datasource_count = m_datasource_count + 1;
            }
            else
            {
                datasource->~c_gui_level_subitem_selectable_item_datasource();
                ::user_interface_free((void const *)(datasource));
            }
        }
    }
}


static __forceinline bool gui_screen_campaign_select_level_handle_device_selection(const c_dialog_result_message *message)
{
    bool handled = false;
    if (message->m_dialog_name == _start_menu_string_device_selection) {
        if (message->m_dialog_result == 0)
            content_catalogue_display_device_selection_guide_interface(message->m_controller);
        handled = true;
    }
    return handled;
}

// @address 0x4c45e0 ?handle_dialog_result@c_gui_screen_campaign_select_level@@UAA_NPBVc_dialog_result_message@@@Z
bool c_gui_screen_campaign_select_level::handle_dialog_result(const c_dialog_result_message *message)
{
    const long solo_dialog = survival_select_level_odst_string_id(_campaign_select_level_odst_string_overwrite_solo_save);
    const long coop_dialog = survival_select_level_odst_string_id(_campaign_select_level_odst_string_overwrite_coop_save);
    if (message->m_dialog_name == solo_dialog || message->m_dialog_name == coop_dialog) {
        if (message->m_dialog_result == 0) {
            if (m_can_resume_solo)
                saved_game_files_delete_personal_storage_for_player_count(m_controller, 1);
            else
            {
                const long player_count = user_interface_squad_get_player_count();
                if (player_count > 1)
                    saved_game_files_delete_personal_storage_for_player_count(m_controller, player_count);
            }
            network_squad_session_set_campaign_insertion_point(0);
            gui_screen_campaign_select_level_handle_selection(this, message->m_controller);
        }
        transition_out_with_transition_type(0, _screen_transition_normal);
        return true;
    }
    return gui_screen_campaign_select_level_handle_device_selection(message);
}

// March: constructor c_load_campaign_select_difficulty_screen_message(e_controller_index, e_window_index, long,
// e_gui_campaign_difficulty_setup_mode, e_campaign_id, e_map_id, e_campaign_difficulty_level).


static __forceinline void gui_screen_campaign_select_level_transition_out(c_gui_screen_campaign_select_level *screen, long transition_type, bool immediate)
{
    screen->transition_out_with_transition_type(transition_type, immediate ? _screen_transition_normal : _screen_transition_none);
}

// @address 0x4c4690 gui_screen_campaign_select_level_handle_selection
extern "C" void gui_screen_campaign_select_level_handle_selection(c_gui_screen_campaign_select_level *screen, long controller_index)
{
    c_gui_data *data = 0;
    for (long element_index = 0; element_index < screen->m_datasource_count; element_index = element_index + 1)
    {
        if (screen->m_datasource[element_index]->m_name == _campaign_select_level_string_level)
        {
            data = (c_gui_data *)screen->m_datasource[element_index];
            break;
        }
    }
    c_gui_list_widget *list = (c_gui_list_widget *)((c_gui_widget *)screen)->get_child_widget(_gui_list_widget, _campaign_select_level_string_level);
    if (data != 0 && list != 0)
    {
        const c_gui_level_selected_item *selected = (const c_gui_level_selected_item *)data->get_gui_selected_item(
            (list)->get_focused_element_handle());
        if (selected != 0)
        {
            c_gui_level_selected_item item(*selected);
            switch (screen->m_mode)
            {
            case 0:
            {
                c_player_profile_interface *profile =
                    (c_player_profile_interface *)controller_get((e_controller_index)controller_index)->get_player_profile_interface();
                if (profile != 0)
                {
                    long campaign_id = item.m_sort_key;
                    long map_id = item.m_map_id;
                    void *memory = user_interface_malloc_tracked(sizeof(c_load_campaign_select_difficulty_screen_message), 0, 0);
                    if (memory != 0)
                    {
                        c_load_campaign_select_difficulty_screen_message *message = new (memory) c_load_campaign_select_difficulty_screen_message(
                            (e_controller_index)controller_index, screen->get_render_window(), screen->m_name,
            1, campaign_id, map_id, profile->campaign.look_sensitivity);
                        message->set_parent_screen_index(screen->m_screen_index);
                        ::user_interface_messaging_post(message);
                    }
                }
                break;
            }
            case 1:
                g_pregame_setup_manager.set_selected_item((e_controller_index)controller_index,
            (const c_gui_selected_item *)&item, false, -1);
                gui_screen_campaign_select_level_transition_out(screen, 0, true);
                break;
            }
        }
    }
}

// @address 0x4c48e0 ?handle_list_item_chosen@c_gui_screen_campaign_select_level@@UAA_NPBVc_controller_input_message@@JPAVc_gui_list_item_widget@@PAVc_gui_data@@@Z
// ODST 0x8257d728: handles select_level (Resume Solo / Resume Co-op / Replay Mission) and level lists.
bool c_gui_screen_campaign_select_level::handle_list_item_chosen(
    const c_controller_input_message *message, long list_name, c_gui_list_item_widget *list_item, c_gui_data *data)
{
    bool handled = false;
    const long select_sid = survival_select_level_odst_string_id(_campaign_select_level_odst_string_select_level);
    if (list_name == select_sid) {
        c_gui_data *select_data = get_data(select_sid, 0);
        long chosen_name = -1;
        if (select_data && list_item &&
            select_data->get_string_id_value(list_item->get_element_handle(), _string_id_name, &chosen_name)) {
            const long solo_sid = survival_select_level_odst_string_id(_campaign_select_level_odst_string_resume_campaign);
            const long coop_sid = survival_select_level_odst_string_id(_campaign_select_level_odst_string_resume_coop);
            const long replay_sid = survival_select_level_odst_string_id(_campaign_select_level_odst_string_replay_level);
            if (chosen_name == solo_sid || chosen_name == coop_sid) {
                gui_screen_campaign_select_level_transition_out(this, 0, true);
            } else if (chosen_name == replay_sid) {
                campaign_select_level_focus_current_level(this, true);
            }
        }
        return true;
    } else if (list_name == _campaign_select_level_string_level) {
        c_gui_data *levels = get_data(_campaign_select_level_string_level, 0);
        const c_gui_level_selected_item *selected =
            levels ? static_cast<const c_gui_level_selected_item *>(levels->get_gui_selected_item(list_item->get_element_handle())) : 0;
        if (selected && selected->m_type == _gui_selected_item_campaign && selected->m_map_id != _map_id_none) {
            if (selected->m_locked) {
                user_interface_play_sound(_ui_sound_error, -1);
                return true;
            }
            bool warn_overwrite = (long)this->m_mode == 1 && !survival_select_level_in_survival() &&
                (m_can_resume_solo || m_can_resume_coop);
            if (warn_overwrite) {
                void *memory = user_interface_malloc_tracked(sizeof(c_load_dialog_screen_message), 0, 0);
                if (memory) {
                    long dialog_name = survival_select_level_odst_string_id(
                        m_can_resume_coop ? _campaign_select_level_odst_string_overwrite_coop_save
                                          : _campaign_select_level_odst_string_overwrite_solo_save);
                    c_load_dialog_screen_message *dialog = new(memory) c_load_dialog_screen_message(
                        message->m_controller, this->get_render_window(), this->m_name, dialog_name, this->m_name);
                    if (dialog) {
                        dialog->set_parent_screen_index(this->m_screen_index);
                        user_interface_messaging_post(dialog);
                    }
                }
            } else {
                gui_screen_campaign_select_level_handle_selection(this, message->m_controller);
            }
            return true;
        }
    }
    return handled;
}


static __forceinline void campaign_select_set_text(c_gui_widget *widget, const wchar_t *text)
{
    static_cast<c_gui_text_widget *>(widget)->set_text(text);
}

// @address 0x4c3f08 ?update@c_gui_screen_campaign_select_level@@UAAXK@Z
void c_gui_screen_campaign_select_level::update(unsigned long milliseconds)
{
    const long insertion_value_name = _campaign_select_level_string_insertion_point_description;
    const long level_value_name = _string_id_description;
    c_gui_screen_widget::update(milliseconds);
    c_gui_data *data = get_data(_campaign_select_level_string_level, 0);
    c_gui_widget *screen = (c_gui_widget *)this;
    c_gui_list_widget *levels = (c_gui_list_widget *)screen->get_child_widget(_gui_list_widget, _campaign_select_level_string_level);
    c_gui_list_widget *insertions = (c_gui_list_widget *)screen->get_child_widget(_gui_list_widget, _campaign_select_level_string_insertion_point);
    e_controller_index controller = screen->get_any_responding_controller();
    c_player_profile_interface *profile = controller_get(controller)->get_player_profile_interface();
    bool show_replay = true;
    c_gui_widget *preview = campaign_select_level_update_replay_group(this, levels, &show_replay);
    if (!show_replay)
        return;
    c_gui_widget *map = preview->get_child_widget(_gui_bitmap_widget, _campaign_select_level_string_level_image);
    if (insertions != 0)
    {
        c_gui_list_widget *text_list;
        if ((text_list = (c_gui_list_widget *)screen->get_child_widget(_gui_list_widget, _campaign_select_level_string_insertion_point)) != 0)
        {
            long datasource_name = text_list->m_datasource_name;
            this
                ->set_text_widget_text_from_datasource(
                    _string_id_description, datasource_name, (text_list)->get_focused_element_handle(), insertion_value_name);
        }
    }
    else
    {
        c_gui_list_widget *text_list;
        if ((text_list = (c_gui_list_widget *)screen->get_child_widget(_gui_list_widget, _campaign_select_level_string_level)) != 0)
        {
            long datasource_name = text_list->m_datasource_name;
            long element_handle = (text_list)->get_focused_element_handle();
            this->set_text_widget_text_from_datasource(_string_id_description, datasource_name, element_handle, level_value_name);
        }
    }
    if (levels != 0 && data != 0 && map != 0)
    {
        gui_screen_campaign_select_level_selected_item *item =
            (gui_screen_campaign_select_level_selected_item *)data->get_gui_selected_item(levels->get_focused_element_handle());
        if (item != 0)
        {
            map->set_visible(!item->m_locked);
            bool locked = item->m_locked;
            c_gui_widget *lock = preview->get_child_widget(_gui_bitmap_widget, _campaign_select_level_string_level_locked);
            if (lock != 0)
                lock->set_visible(locked);
            if (!item->m_locked)
                ((c_gui_custom_bitmap_widget *)map)->set_map_image(_custom_map_image_type_small, (e_map_id)item->m_map_id, true);
        }
    }
    if (levels && data)
    {
        for (c_gui_widget *item = gui_widget_find_child_by_name(levels, _gui_list_item_widget); item; item = gui_widget_get_next_list_item(item, false))
        {
            const c_gui_level_selected_item *selected = static_cast<const c_gui_level_selected_item *>(data->get_gui_selected_item(item->get_element_handle()));
            item->set_enabled(selected && selected->m_type == _gui_selected_item_campaign && !selected->m_locked);
        }
    }
    if (levels && profile && !survival_select_level_in_survival())
    {
        if (insertions != 0)
        {
            short level = (short)(levels)->get_focused_element_handle();
            if (level >= 0 && level < 32)
            {
#if defined(HALO3_64BIT)
                if (m_insertion_completion_level != level || m_insertion_completion_controller != controller)
                {
                    m_insertion_completion_level = level;
                    m_insertion_completion_controller = controller;
                    m_insertion_completion_mask = profile->get_campaign_insertion_completion(level) | 1u;
                }
#endif
                for (c_gui_widget *item = gui_widget_find_child_by_name((c_gui_widget *)insertions, 5); item != 0;
                    item = gui_widget_get_next_list_item(item, false))
                {
                    unsigned long handle = (unsigned long)item->get_element_handle();
#if defined(HALO3_64BIT)
                    if (handle < k_levels_maximum_insertion_points)
                        item->set_enabled((m_insertion_completion_mask & (1u << handle)) != 0);
#else
                    if (handle <= 3)
                    {
                        long signed_handle = (long)handle;
                        short insertion = (short)signed_handle;
                        bool enabled;
                        enabled = ((const c_player_profile_interface *)profile)->get_map_completed_at_difficulty_level(level, insertion) || signed_handle == 0;
                        item->set_enabled(enabled);
                    }
#endif
                }
            }
        }
        long icon_names[8] = {
            _campaign_select_level_string_solo_easy, _campaign_select_level_string_solo_normal,
            _campaign_select_level_string_solo_heroic, _campaign_select_level_string_solo_legendary,
            _campaign_select_level_string_coop_easy, _campaign_select_level_string_coop_normal,
            _campaign_select_level_string_coop_heroic, _campaign_select_level_string_coop_legendary
        };
        for (long row = 0; row < 2; row = row + 1)
        {
            for (long difficulty = 0; difficulty < 4; difficulty = difficulty + 1)
            {
                c_gui_widget *icon = screen->get_child_widget(_gui_bitmap_widget, icon_names[row * 4 + difficulty]);
                if (icon != 0)
                {
                    long level = (levels)->get_focused_element_handle();
                    bool visible = false;
                    if ((level == -1 || (level >= 0 && (unsigned long)level < 32)) && (unsigned long)difficulty <= 3)
                    {
                        visible = (level != -1) ? ((profile->campaign.map_completed_flags[row][level] & (1 << difficulty)) != 0) : false;
                    }
                    icon->set_visible(visible);
                    ((c_gui_bitmap_widget *)icon)->set_sprite_frame(difficulty);
                }
            }
        }
        c_gui_widget *date0 = screen->get_child_widget(_gui_text_widget, _campaign_select_level_string_solo_last_played);
        c_gui_widget *date1 = screen->get_child_widget(_gui_text_widget, _campaign_select_level_string_coop_last_played);
        unsigned __int64 time0 = profile->campaign.last_campaign_played_time[0];
        unsigned __int64 time1 = profile->campaign.last_campaign_played_time[1];
        c_static_wchar_string<1024> text;
        text.m_string[0] = 0;
        if (date0 != 0)
        {
            date0->set_visible(time0 != 0);
            if (time0 != 0 && user_interface_get_date_string(time0, &text))
                campaign_select_set_text(date0, text.get_string());
        }
        if (date1 != 0)
        {
            date1->set_visible(time1 != 0);
            if (time1 != 0 && user_interface_get_date_string(time1, &text))
                campaign_select_set_text(date1, text.get_string());
        }
    }
}
