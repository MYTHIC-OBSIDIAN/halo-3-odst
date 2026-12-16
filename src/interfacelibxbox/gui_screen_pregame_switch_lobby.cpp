// interfacelibxbox/gui_screen_pregame_switch_lobby.obj: from the records 0x4c74d0 0x4c7630
// @flags /TP /O2 /Oc
// @address 0x4c74d0 ?post_initialize@c_gui_screen_pregame_switch_lobby@@UAAXXZ
// @address 0x485560 ?post_initialize@c_gui_screen_widget@@UAAXXZ
// @address 0x46f190 ?get_alpha_is_internal_beta@@YA_NXZ
// @address 0x909d8 ?get_alpha_is_locked_down@@YA_NXZ
#include "interface/user_interface_messages.h"
#include <ppcintrinsics.h>
#include "interface/user_interface.h"
#include "interface/gui_pregame_setup_manager.h"
#include "main/game_preferences.h"
#include "interface/user_interface_matchmaking.h"

#include "networking/logic/network_session_interface.h"

#include "interface/gui_data.h"


#include "interface/c_gui_screen_widget.h"


#include "interface/c_gui_list_item_widget.h"

#include "interface/gui_screens/pregame_lobby/gui_screen_pregame_switch_lobby.h"
#include "interface/gui_screens/pregame_lobby/gui_screen_pregame_lobby.h"
#include "interface/gui_screens/pregame_lobby/gui_screen_pregame_lobby_campaign.h"
#include "interface/gui_game_mode_types.h"
#include "interface/user_interface_sound.h"
#include "interface/user_interface_sound_effect_types.h"
#include "tag_files/string_ids.h"

#if defined(HALO3_64BIT)
#include "interface/user_interface_memory.h"
#include "interface/player_profile_types.h"
#include "cseries/placement_new.h"
#include "memory/static_arrays.h"

// PC: retail ODST's Switch Lobby rows (Campaign, Firefight, Theater) and, from a campaign lobby, DIGSITE after them:
// the Digsite lobby (gui_pregame_setup_manager.h). Its other columns are the Campaign row's.
class c_odst_switch_lobby_data : public c_gui_ordered_data
{
public:
    c_gui_data *m_stock;
    long m_row_stock_handles[12];
    long m_row_count;
    long m_campaign_stock_handle;

    enum { k_digsite_row = -2 };

    c_odst_switch_lobby_data(c_gui_data *stock)
        : m_stock(stock), m_row_count(0), m_campaign_stock_handle(-1)
    {
        for (long h = stock->get_first_element_handle(); h != -1 && m_row_count < 11; h = stock->get_next_element_handle(h))
        {
            long val = -1;
            if (stock->get_string_id_value(h, _pregame_lobby_string_name, &val) &&
                val == c_gui_screen_pregame_switch_lobby::_lobby_selection_campaign)
                m_campaign_stock_handle = h;
            m_row_stock_handles[m_row_count++] = h;
        }
        // DIGSITE only when switching from a campaign lobby (asked for, 2026-12-16): Firefight and Theater go on to
        // the campaign lobby first
        if ((long)::network_life_cycle_squad_session_get_ui_game_mode() == _gui_game_mode_campaign)
            m_row_stock_handles[m_row_count++] = k_digsite_row;
    }

    long get_current_item_count_internal() override { return m_row_count; }

    void get_column_names(long *const column_names, long *column_count) override
    {
        m_stock->get_column_names(column_names, column_count);
    }

    bool get_string_id_value(long element_handle, long value_name, long *value) override
    {
        if (element_handle < 0 || element_handle >= m_row_count)
            return false;
        long stock_h = m_row_stock_handles[element_handle];
        if (stock_h == k_digsite_row)
        {
            if (value_name == _pregame_lobby_string_name)
            {
                *value = k_port_string_id_lobby_digsite;
                return true;
            }
            if (value_name == _string_id_description)
            {
                *value = k_port_string_id_lobby_digsite_description;
                return true;
            }
            return m_campaign_stock_handle != -1 && m_stock->get_string_id_value(m_campaign_stock_handle, value_name, value);
        }
        return m_stock->get_string_id_value(stock_h, value_name, value);
    }

    bool get_text_value(long element_handle, long value_name, c_static_wchar_string<1024> *value) override
    {
        if (element_handle < 0 || element_handle >= m_row_count)
            return false;
        long stock_h = m_row_stock_handles[element_handle];
        if (stock_h == k_digsite_row)
        {
            if (value_name == _pregame_lobby_string_name)
            {
                value->set(L"DIGSITE");
                return true;
            }
            if (value_name == _string_id_description)
            {
                value->set(L"Take your party to explore pre-release content restored by the Digsite team.");
                return true;
            }
            return false;
        }
        return m_stock->get_text_value(stock_h, value_name, value);
    }

    bool get_integer_value(long element_handle, long value_name, long *value) override
    {
        if (element_handle < 0 || element_handle >= m_row_count)
            return false;
        long stock_h = m_row_stock_handles[element_handle];
        if (stock_h == k_digsite_row)
            return m_campaign_stock_handle != -1 && m_stock->get_integer_value(m_campaign_stock_handle, value_name, value);
        return m_stock->get_integer_value(stock_h, value_name, value);
    }
};
#endif

// switches the lobby's start options for alpha builds
void c_gui_screen_pregame_switch_lobby::post_initialize()
{
    for (long index = 0; index < m_datasource_count; index++)
    {
        if (m_datasource[index]->get_name() == _pregame_lobby_string_switch_lobby)
        {
            c_gui_data *data = m_datasource[index];
#if defined(HALO3_64BIT)
            // PC: DIGSITE after retail ODST's rows (no Matchmaking lobby: retail ODST's Switch Lobby has none)
            if (data != 0)
            {
                void *mem = user_interface_malloc_tracked(sizeof(c_odst_switch_lobby_data), 0, 0);
                if (mem)
                {
                    c_odst_switch_lobby_data *wrapped = new (mem) c_odst_switch_lobby_data(data);
                    wrapped->initialize(_pregame_lobby_string_switch_lobby);
                    data->set_name(0x7fffffff);
                    m_datasource[index] = wrapped;
                    add_datasource(data);
                    data = wrapped;
                }
            }
#endif
            if (data != 0)
            {
                if (get_alpha_is_internal_beta())
                {
                    data->set_disabled_element(_pregame_lobby_string_name, _lobby_selection_campaign);
                    data->set_disabled_element(_pregame_lobby_string_name, _lobby_selection_forge);
                }
                if (get_alpha_custom_games_disabled())
                    data->set_disabled_element(_pregame_lobby_string_name, _lobby_selection_custom_games);
                if (get_alpha_is_locked_down())
                {
                    data->set_disabled_element(_pregame_lobby_string_name, _lobby_selection_matchmaking);
                    data->set_disabled_element(_pregame_lobby_string_name, _lobby_selection_theater);
                }
                else
                {
                    data->set_disabled_element(_pregame_lobby_string_name, 0x1fa);
                }
            }
            break;
        }
    }
    c_gui_screen_widget::post_initialize();
}

// @address 0x4c7630 ?handle_list_item_chosen@c_gui_screen_pregame_switch_lobby@@UAA_NPBVc_controller_input_message@@JPAVc_gui_list_item_widget@@PAVc_gui_data@@@Z
bool c_gui_screen_pregame_switch_lobby::handle_list_item_chosen(
    const c_controller_input_message *message, long list_name, c_gui_list_item_widget *item, c_gui_data *data)
{
    bool handled = false;
    if (list_name == _pregame_lobby_string_switch_lobby)
    {
        long value = -1;
        if (data->get_string_id_value(item->get_element_handle(), _pregame_lobby_string_name, &value))
        {
#if defined(HALO3_64BIT)
            // PC: DIGSITE opens the Digsite lobby (the campaign lobby holding Digsite's missions); Campaign from the
            // Digsite lobby returns to the campaign's own
            if (value == k_port_string_id_lobby_digsite)
            {
                if (!gui_digsite_lobby_active() && !gui_pregame_setup_manager_initialize_squad_for_digsite())
                    user_interface_play_sound(_ui_sound_error, -1);
                transition_out_with_transition_type(0, _screen_transition_normal);
                return true;
            }
            const bool leaving_digsite = value == _lobby_selection_campaign &&
                (gui_digsite_lobby_requested() || gui_digsite_session_stale());
#else
            const bool leaving_digsite = false;
#endif
            long game_mode;
            switch (value)
            {
            case _lobby_selection_campaign:
                game_mode = 0;
                break;
            case _lobby_selection_matchmaking:
                game_mode = 1;
                break;
            case _lobby_selection_custom_games:
                game_mode = 2;
                break;
            case _lobby_selection_forge:
                game_mode = 3;
                break;
            case _lobby_selection_theater:
                game_mode = 4;
                break;
            default:
                game_mode = value == pregame_lobby_odst_string_id(_pregame_lobby_survival_odst_string_survival)
                    ? _gui_game_mode_survival : -1;
                break;
            }
            if (game_mode != -1 && (leaving_digsite || game_mode != ((long)::network_life_cycle_squad_session_get_ui_game_mode())))
            {
                global_preferences_set_last_menu_selection(value);
                if (game_mode == 1)
                    user_interface_matchmaking_squad_set_search_preference(0);
                gui_pregame_setup_manager_initialize_squad_for_mode(game_mode);
            }
            transition_out_with_transition_type(0, _screen_transition_normal);
            handled = true;
        }
    }
    if (!handled)
        handled = c_gui_screen_widget::handle_list_item_chosen(message, list_name, item, data);
    return handled;
}
