// interfacelibxbox/gui_pregame_setup_manager.obj: from the records 0x19f8a0 0x4790c8 0x4a1bb0 0x4a1e00 0x4a2a20 0x4a2b10 0x4a2d18 0x4a2f48 0x4c73d8 0x70a6e0 0x4a1f10
// @compiler xdk6130
// @flags /TP /O2
// @address 0x19f8a0 ?global_preferences_set_last_game_setup@@YAXPBUs_gui_game_setup_storage@@@Z
// @address 0x19f3b0 ??0c_thread_globals_lock@@QAA@XZ
// @address 0x19f408 ??1c_thread_globals_lock@@QAA@XZ

#include "main/levels_map_datum_types.h"
#include "game/odst_campaign_maps.h"
#if defined(HALO3_64BIT)
#include "game/odst_firefight_matchmaking.h"
#endif
#include "game/campaign_metagame.h"
#include "game/game_globals.h"
#include "game/game_progression.h"
#include "tag_files/tag_groups.h"
#include "networking/online/online_cached_user.h"
#include "saved_games/saved_film_description.h"
#include "interface/gui_network_session_advertisement_types.h"
#include "interface/gui_pregame_setup_dependencies.h"
#include "interface/hopper_information_types.h"
#include "multithreading/thread_tls.h"
#include <stddef.h>
#include "networking/session/network_session_interface_types.h"
#include "game/game_types.h"
#include "shell/shell.h"
#include "game/player_types.h"
#include "interface/c_deletable.h"
#include "memory/static_arrays.h"
#include "interface/user_interface_messages.h"
#include "cseries/bit_test.h"
#include <string.h>
#include <stdlib.h>
#include "interface/gui_screens/scoreboard/gui_screen_scoreboard.h"
#include "interface/gui_screens/pregame_lobby/gui_screen_pregame_lobby.h"
#include "interface/user_interface.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_session.h"
#include "networking/session/network_game_start_mode_types.h"
#include "networking/logic/network_session_interface.h"
#include "text/unicode.h"
#include "game/game_engine_variant.h"
#include "interface/gui_pregame_setup_manager.h"
#include "interface/user_interface_matchmaking.h"
#include "networking/logic/network_life_cycle.h"
#include "networking/online/online_xenon.h"
#include "interface/user_interface_networking.h"
#include "main/game_preferences.h"
#include "saved_games/saved_film.h"
#include "saved_games/saved_game_files.h"
#include "saved_games/campaign_autosave.h"
#include "interface/user_interface_clock.h"
#include "game/map_variant.h"
#include "saved_games/game_state.h"
#include "interface/user_interface_error_manager.h"
#include "networking/session/network_session_class.h"
#include "multithreading/threads.h"
#include "interface/user_interface_controller.h"
#include "interface/controller_inline.h"
#include "multithreading/synchronized_value.h"
#include "memory/data_types.h"
#include "interface/user_interface_sound_effect_types.h"
#include "interface/c_gui_screen_widget.h"
#include "interface/gui_game_mode_types.h"
#include "interface/user_interface_sound.h"
#include "networking/logic/network_session_game_setup.h"
#include "interface/user_interface_session_game_setup.h"
#include "interface/gui_screen_pregame_lobby_mapeditor_types.h"
#include "main/thread_globals_lock.h"
#include "main/game_preferences_types.h"
#include "main/game_preferences_defaults.h"
#include "main/thread_globals_lock_inlines.h"
#include "interface/gui_selected_items.h"
#include "interface/gui_screens/game_browser/gui_game_browser.h"
#include "main/levels_globals.h"
#include "interface/gui_selected_items_difficulty.h"
#include "interface/gui_selected_items_map.h"
#include "interface/gui_selected_items_level.h"
#include "interface/gui_selected_items_hopper.h"
#include "interface/gui_selected_items_network_mode.h"
#include <new>
#include "interface/user_interface_window_manager.h"
#include "interface/gui_pregame_setup_manager_types.h"
#include "interface/controller_types.h"
#include "interface/c_controller.h"
#include "game/game_options.h"
#include "interface/gui_selected_items_game_variant.h"
#include "interface/gui_selected_items_saved_film.h"
#include "interface/c_player_profile.h"
#include "main/levels.h"
#include "main/game_preferences_game_setup.h"
#include "networking/logic/network_banhammer.h"
#include "networking/session/network_session.h"
#include "interface/gui_screens/pregame_lobby/gui_screen_pregame_lobby_campaign.h"


struct s_saved_film_description;

class c_gui_selected_item;

struct s_user_interface_session_privacy_request;

struct s_map_variant_validation;


struct s_pregame_stored_matchmaking_setup { unsigned short valid; unsigned short hopper_identifier; };

union u_options_buffer {
    char options_storage[sizeof(game_options)];
    __forceinline game_options &options() { return *(game_options *)options_storage; }
    char map_variant_space[63504];
};

struct s_pregame_setup_work {
    char map_name[256];                                      // +0
    union {
        char variant_storage[sizeof(c_game_variant)];          // +256
        levels_map_datum level;
    };
    __forceinline c_game_variant &variant() { return *(c_game_variant *)variant_storage; }
    u_options_buffer options_buffer;                         // +1120
    int request_mode;                                        // +64624
    u_pregame_setup_data request_setup;                      // +64628
};

struct s_pregame_stored_campaign_setup
{
    long valid;
    long campaign_id;
    long map_id;
    long difficulty;
    // Keep the port's serialized 28-byte settings layout. The final three words were unused.
    short insertion_point;
    short metagame_scoring;
    long primary_skulls;
    long secondary_skulls;
};

// A pending session transfer carries progression beyond the serialized settings.
const long k_campaign_setup_session_snapshot = 0x43530001;

struct s_pregame_campaign_setup_snapshot
{
    s_pregame_stored_campaign_setup settings;
    char campaign_players[120];
    unsigned char campaign_progression[0x80];
    s_network_session_parameter_map_hub_return hub_return;
};

struct s_pregame_stored_setup_layout
{
    s_pregame_stored_campaign_setup campaign;
    s_pregame_stored_matchmaking_setup matchmaking;
    s_custom_setup_data custom;
    s_mapeditor_setup_data mapeditor;
    s_theater_setup_data theater;
};

class c_gui_pregame_selected_item_calls
{
public:
    virtual ~c_gui_pregame_selected_item_calls();
    virtual long get_location() const;
    virtual void get_name(char *buffer, long buffer_size) const;
    virtual const wchar_t *get_description() const;
};

struct s_pregame_setup_item_source
{
    bool valid;
    long location;
    s_player_identifier owner;
    char name[256];
};

struct s_pregame_setup_map
{
    char variant[0xe090];
    s_pregame_setup_item_source source;
};

struct s_pregame_setup_custom
{
    long valid;
    c_game_variant variant;
    s_pregame_setup_item_source variant_source;
    s_pregame_setup_map map;
};

struct s_pregame_setup_mapeditor
{
    long valid;
    long location;
    s_pregame_setup_map map;
};

struct s_pregame_setup_theater
{
    long valid;
    long location;
    s_player_identifier owner;
    long film_category;
    long campaign_id;
    long map_id;
    long difficulty;
    char name[256];
    wchar_t description[128];
    long controller_index;
    long length_seconds;
    game_options options;
    long game_engine_index;
    long game_variant_index;
};

struct s_pregame_setup_storage
{
    s_pregame_stored_campaign_setup campaign;
    s_pregame_stored_matchmaking_setup matchmaking;
    s_pregame_setup_custom custom;
    s_pregame_setup_mapeditor mapeditor;
    s_pregame_setup_theater theater;
};

struct s_pregame_setup_selection
{
    long mode;
    union
    {
        s_pregame_stored_campaign_setup campaign;
        s_survival_setup_data survival; // ODST: ui game mode 5
        s_pregame_stored_matchmaking_setup matchmaking;
        char custom_storage[sizeof(s_pregame_setup_custom)];
        s_pregame_setup_mapeditor mapeditor;
        char theater_storage[sizeof(s_pregame_setup_theater)];
    };
    __forceinline s_pregame_setup_custom &custom() { return *(s_pregame_setup_custom *)custom_storage; }
    __forceinline s_pregame_setup_theater &theater() { return *(s_pregame_setup_theater *)theater_storage; }
};

typedef char theater_setup_size[(sizeof(s_theater_setup_data) == 64064 + k_game_options_odst_head_growth) ? 1 : -1];

typedef char theater_setup_film_offset[(offsetof(s_theater_setup_data, film) == 0x10) ? 1 : -1];

typedef char pregame_campaign_setup_size[(sizeof(s_pregame_stored_campaign_setup) == 0x1c) ? 1 : -1];

typedef char pregame_storage_custom_offset[(offsetof(s_pregame_stored_setup_layout, custom) == 0x20) ? 1 : -1];

typedef char pregame_selected_item_type_offset[(sizeof(void *) != 4 || ((offsetof(c_gui_simple_selected_item, m_type) == 0x8))) ? 1 : -1];

typedef char pregame_selected_item_metadata_offset[(sizeof(void *) != 4 || ((offsetof(c_gui_simple_selected_item, m_metadata) == 0x18))) ? 1 : -1];

typedef char pregame_selected_item_value_offset[(sizeof(void *) != 4 || ((offsetof(c_gui_level_selected_item, m_sort_key) == 0x190))) ? 1 : -1];

typedef char pregame_selected_item_map_offset[(sizeof(void *) != 4 || ((offsetof(c_gui_level_selected_item, m_map_id) == 0x194))) ? 1 : -1];

typedef char pregame_selected_item_insertion_offset[(sizeof(void *) != 4 || ((offsetof(c_gui_level_selected_item, m_extra) == 0x19a))) ? 1 : -1];

typedef char pregame_selected_item_choice_offset[(sizeof(void *) != 4 || ((offsetof(c_gui_network_mode_selected_item, m_choice) == 0x194))) ? 1 : -1];

typedef char pregame_selected_item_hopper_offset[
    (sizeof(void *) != 4 || ((offsetof(c_gui_hopper_selected_item, m_information) + offsetof(s_hopper_information, id) == 0x1d0))) ? 1 : -1];

typedef char pregame_selected_item_film_category_offset[
    (sizeof(void *) != 4 || ((offsetof(c_gui_saved_film_selected_item, m_saved_film_category) == 0x2b0))) ? 1 : -1];

typedef char pregame_campaign_id_offset[(offsetof(s_campaign_setup_data, campaign_id) == 4) ? 1 : -1];

typedef char pregame_campaign_size[(sizeof(s_campaign_setup_data) == 0x10) ? 1 : -1];

typedef char pregame_matchmaking_hopper_offset[(offsetof(s_matchmaking_setup_data, hopper) == 2) ? 1 : -1];

typedef char pregame_matchmaking_size[(sizeof(s_matchmaking_setup_data) == 4) ? 1 : -1];

typedef char pregame_custom_variant_offset[(offsetof(s_custom_setup_data, variant) == 4) ? 1 : -1];

typedef char pregame_custom_selection_offset[(offsetof(s_custom_setup_data, selection) == 0x26c) ? 1 : -1];

typedef char pregame_custom_selection1_offset[(offsetof(s_custom_setup_data, selection1) == 0xe40c) ? 1 : -1];

typedef char pregame_custom_size[(sizeof(s_custom_setup_data) == 58648) ? 1 : -1];

typedef char pregame_mapeditor_selection_offset[(offsetof(s_mapeditor_setup_data, selection) == 0xe09c) ? 1 : -1];

typedef char pregame_mapeditor_size[(sizeof(s_mapeditor_setup_data) == 57768) ? 1 : -1];

typedef char pregame_manager_size[(sizeof(c_gui_pregame_setup_manager) == 0xfa54 + k_game_options_odst_head_growth) ? 1 : -1];

void global_preferences_set_last_game_setup(const s_gui_game_setup_storage *last_game_setup) {
 if(!global_preferences_should_use_defaults()) {
  c_thread_globals_lock lock;
  s_global_preferences *preferences=thread_global_preferences;
  memcpy(&preferences->primary_file.data.mode_settings,last_game_setup,sizeof(*last_game_setup));
  preferences->dirty=true;
 }
}

bool gui_pregame_setup_manager_film_is_invalid(const s_saved_film_description &film)
{
    // The port's legacy invalid-film writer emits a zeroed description with type 6.
    return film.film_type == _pregame_saved_film_invalid ||
        (film.film_type == _pregame_saved_film_survival && film.campaign_id == 0 && !film.file_path[0]);
}

// @address 0x4a1bb0 ?get_selected_item_title@c_gui_pregame_setup_manager@@SA_NPA_WJW4e_gui_selected_item_type@@@Z
bool c_gui_pregame_setup_manager::get_selected_item_title(wchar_t *title, long title_length, e_gui_selected_item_type type)
{
    c_static_wchar_string<1024> string;
    e_campaign_id campaign_id;
    e_map_id map_id;
    s_hopper_information hopper_information;
    levels_map_datum level;
    switch (type) {
    case _gui_selected_item_map: {
        const c_map_variant *map_variant =
            (const c_map_variant *)user_interface_game_settings_try_and_get_map_variant();
        if (map_variant != 0 && wcslen(map_variant->m_metadata.name) != 0)
            string.set(map_variant->m_metadata.name);
        else if (network_life_cycle_session_get_map(&campaign_id, &map_id)
                 && levels_try_and_get_datum(g_level_globals.multiplayer_levels, map_id, (s_datum *)&level))
            string.set(level.display_name);
        break;
    }
    case _gui_selected_item_campaign: {
        if (network_life_cycle_session_get_map(&campaign_id, &map_id)
            && levels_try_and_get_datum(g_level_globals.map_levels, map_id, (s_datum *)&level))
            string.set(level.display_name);
        break;
    }
    case _gui_selected_item_difficulty: {
        c_static_wchar_string<1024> title_string;
        c_static_wchar_string<1024> description;
        if (c_gui_difficulty_selected_item::find_title_and_description(
                user_interface_game_settings_get_campaign_difficulty(), &title_string, &description))
            string.set(title_string.m_string);
        break;
    }
    case _gui_selected_item_game_variant: {
        const c_game_variant *game_variant = user_interface_game_settings_get_game_variant();
        if (game_variant != 0)
            string.set(game_variant->get_name());
        break;
    }
    case _gui_selected_item_hopper: {
        unsigned short hopper = network_squad_session_get_hopper();
        if (hopper != 0xffff && ::user_interface_matchmaking_get_hopper_information(hopper, &hopper_information))
            string.set(reinterpret_cast<const wchar_t *>(hopper_information.name));
        break;
    }
    case _gui_selected_item_advertisement: {
        c_static_wchar_string<1024> advertisement_string;
        int string_id;
        switch (user_interface_networking_get_session_advertisement()) {
        case _network_advertise_xbox_live_open: string_id = _pregame_lobby_string_network_mode_xbox_live_advertise_anyone; break;
        case _network_advertise_xbox_live_friends_only: string_id = _pregame_lobby_string_network_mode_xbox_live_advertise_friends; break;
        case _network_advertise_xbox_live_invite_only: string_id = _pregame_lobby_string_network_mode_xbox_live_advertise_invite_only; break;
        case _network_advertise_system_link: string_id = _pregame_lobby_string_network_mode_system_link_advertise; break;
        case _network_advertise_offline: string_id = _pregame_lobby_string_network_mode_offline; break;
        // match: 0x4a1bb0: unreachable hint omits dead branch check
        default: __assume(0);
        }
        if (user_interface_global_string_get(string_id, (unsigned short *)advertisement_string.m_string))
            string.set(advertisement_string.get_string());
        break;
    }
    case _gui_selected_item_film: {
        s_saved_film_description *film = ((s_saved_film_description *)::user_interface_game_settings_get_film());
        if (film && film->film_type != _pregame_saved_film_none && !gui_pregame_setup_manager_film_is_invalid(*film))
            string.set(film->name);
        break;
    }
    default:
        // match: 0x4a1bb0: unreachable hint omits dead branch check
        __assume(0);
    }
    string.copy_to(title, title_length);
    return true;
}

// @address 0x4a1e00 ?get_selected_item_category_id@c_gui_pregame_setup_manager@@QAAJW4e_gui_selected_item_type@@@Z
long c_gui_pregame_setup_manager::get_selected_item_category_id(e_gui_selected_item_type type)
{
    long result = -1;
    s_hopper_information hopper_information;
    if (m_item_locked[type] == 0) {
        switch (type) {
        case _gui_selected_item_map: {
            e_campaign_id campaign;
            e_map_id map;
            if (network_life_cycle_session_get_map(&campaign, &map)) result = map;
            break;
        }
        case _gui_selected_item_film:
            break;
        case _gui_selected_item_campaign: {
            e_map_id map;
            e_campaign_id campaign;
            if (network_life_cycle_session_get_map(&campaign, &map)) result = campaign;
            break;
        }
        case _gui_selected_item_difficulty:
            result = user_interface_game_settings_get_campaign_difficulty();
            break;
        case _gui_selected_item_game_variant: {
            const c_game_variant *variant = user_interface_game_settings_get_game_variant();
            if (variant != 0) result = variant->get_game_engine_index();
            break;
        }
        case _gui_selected_item_hopper: {
            unsigned short hopper;
            result = -1;
            hopper = network_squad_session_get_hopper();
            if (hopper != 0xffff) {
                if (::user_interface_matchmaking_get_hopper_information(hopper, &hopper_information))
                    result = hopper_information.value;
            }
            break;
        }
        case _gui_selected_item_advertisement: {
            e_gui_network_session_advertisement_mode mode = user_interface_networking_get_session_advertisement();
            switch ((unsigned int)mode) {
            case _network_advertise_xbox_live_open:
            case _network_advertise_xbox_live_friends_only:
            case _network_advertise_xbox_live_invite_only: result = 0; break;
            case _network_advertise_system_link: result = 1; break;
            case _network_advertise_offline: result = 2; break;
            // match: 0x4a1e00: unreachable hint omits dead branch check
            default: __assume(0);
            }
            break;
        }
        default:
            // match: 0x4a1e00: unreachable hint omits dead branch check
            __assume(0);
        }
    }
    return result;
}

// @address 0x4a2a20 ?change_advertisement_mode@c_gui_pregame_setup_manager@@AAAXW4e_gui_network_session_advertisement_mode@@W4e_network_session_class@@1J@Z
void c_gui_pregame_setup_manager::change_advertisement_mode(e_gui_network_session_advertisement_mode advertisement_mode,
    e_network_session_class session_class, e_network_session_class session_class2, long parent_screen_index)
{
    if (session_class != session_class2 && network_squad_session_get_peer_count() > 1) {
        void *memory = user_interface_malloc_tracked(sizeof(c_load_dialog_screen_message), 0, 0);
        if (memory == 0) return;
        c_load_dialog_screen_message *message = new (memory) c_load_dialog_screen_message(k_any_controller, _console_window, 0x1000c, 0x30006, 0x10022);
        if (message == 0) return;
        message->set_dispose_on_success_screen_index(parent_screen_index);
        m_advertisement_mode = advertisement_mode;
        ::user_interface_messaging_post((c_message const *)(c_deletable *)message);
        return;
    }
    user_interface_networking_set_session_advertisement(advertisement_mode);
    if (advertisement_mode == 0 || advertisement_mode == 1 || advertisement_mode == 2)
        global_preferences_set_xbox_live_private_privacy_setting(advertisement_mode);
    if (parent_screen_index != -1) {
        c_gui_screen_widget *screen = g_window_manager.get_screen_by_screen_index(parent_screen_index);
        if (screen) {
            screen->transition_out_with_transition_type(0, _screen_transition_normal);
        }
    }
}

static __forceinline bool gui_pregame_setup_manager_get_local_user_identifier(long index, s_player_identifier *key, bool any_state)
{
    s_player_slot *slots = g_network_session_interface_local_users;
    bool result = any_state ? slots[index].state != 0 : slots[index].state == 1;
    if (result)
        memcpy(key, slots[index].key, sizeof(slots[index].key));
    return result;
}

static __forceinline bool gui_pregame_setup_manager_is_local_user_online_enabled(long index)
{
    return g_network_session_interface_local_users[index].online_enabled;
}

static __forceinline bool gui_pregame_setup_manager_is_everyone_online_enabled()
{
    bool result = true;
    for (long index = 0; index < 4; index++)
    {
        s_player_identifier identifier;
        if (gui_pregame_setup_manager_get_local_user_identifier(index, &identifier, false) &&
            !gui_pregame_setup_manager_is_local_user_online_enabled(index))
        {
            result = false;
            break;
        }
    }
    return result;
}

// @address 0x4a2b10 ?set_default_privacy@c_gui_pregame_setup_manager@@CAXW4e_gui_game_mode@@_N@Z
void c_gui_pregame_setup_manager::set_default_privacy(e_gui_game_mode, bool is_new_session)
{
    bool everyone_online = gui_pregame_setup_manager_is_everyone_online_enabled() && online_local_xuid_is_online_enabled();
    int mode = 4;
    if (is_new_session) {
        if (everyone_online) mode = saved_film_play();
    } else {
        e_network_session_class session_class = network_squad_session_get_session_class();
        if (session_class == _network_session_class_xbox_live) mode = saved_film_play();
        else if (session_class == _network_session_class_system_link) mode = 3;
    }
    if (user_interface_networking_get_session_advertisement() != mode) user_interface_networking_set_session_advertisement(mode);
}

static __forceinline bool pregame_setup_controller_in_use(const c_controller_interface *controller)
{
    return ((const c_controller_interface *)controller)->is_signed_in_to_machine() || _rotl(controller->flags, 30) & 1;
}

// ---- ODST Firefight (ui game mode 5) ----

// ODST 0x8253b978: the profile finished this campaign map, solo (table 0) or co-op (table 1), at any difficulty
static bool gui_survival_profile_map_completed(const c_player_profile_interface *profile, long table, long map_index)
{
    for (long difficulty = 0; difficulty < 4; difficulty++)
    {
        if (map_index != -1 && profile->get_unknown_level_flag_40_inline(table, map_index, (e_campaign_difficulty_level)difficulty))
            return true;
    }
    return false;
}

// ODST 0x8253b718 (< 4): every main campaign map finished in this table at some difficulty
static bool gui_survival_profile_campaign_completed(const c_player_profile_interface *profile, long table)
{
    long map_count = levels_get_main_campaign_map_count(1);
    if (map_count <= 0)
        return false;
    for (long map_index = 0; map_index < map_count; map_index++)
    {
        if (!gui_survival_profile_map_completed(profile, table, map_index))
            return false;
    }
    return true;
}

// ODST 0x8253bb88: a Firefight insertion (mapinfo flag 0x1) is open with flag 0x2, after the whole campaign with
// flag 0x4, and otherwise once its campaign map is finished (solo or co-op).
extern "C" bool gui_survival_insertion_unlocked(const c_player_profile_interface *profile, long map_index, unsigned char flags)
{
    if ((flags & 0x1) == 0)
        return false;
    if ((flags & 0x2) != 0)
        return true;
    if ((flags & 0x4) != 0)
        return gui_survival_profile_campaign_completed(profile, 0) || gui_survival_profile_campaign_completed(profile, 1);
    return gui_survival_profile_map_completed(profile, 0, map_index) || gui_survival_profile_map_completed(profile, 1, map_index);
}

// ODST 0x8253bc78: whether this profile may pick the Firefight insertion
static bool gui_survival_profile_insertion_unlocked(
    const c_player_profile_interface *profile, long campaign_id, long map_id, short insertion_point)
{
    short map_index = levels_get_campaign_map_index(campaign_id, map_id);
    if (map_index == -1 || insertion_point < 0 || insertion_point >= k_levels_maximum_insertion_points)
        return false;
    levels_insertion_datum insertion;
    if (!levels_try_and_get_insertion(map_id, &insertion))
        return false;
    return gui_survival_insertion_unlocked(profile, map_index, insertion.flags[insertion_point]);
}

// ODST 0x825a7ee8: some signed-in local profile may pick the Firefight insertion
extern "C" bool gui_survival_insertion_available(long campaign_id, long map_id, short insertion_point)
{
    for (long controller_index = 0; controller_index < 4; controller_index++)
    {
        c_controller_interface *controller = controller_get((e_controller_index)controller_index);
        if (pregame_setup_controller_in_use(controller) &&
            gui_survival_profile_insertion_unlocked(controller->get_player_profile_interface(), campaign_id, map_id, insertion_point))
            return true;
    }
    return false;
}

// ODST 0x825a7f90: the first Firefight insertion, in campaign map order, that a signed-in local profile has unlocked
// (Crater, sc100 insertion 4, on a fresh profile). Retail leaves the outputs alone when no profile is signed in; the
// port then falls back to the first arena that is always open (mapinfo flag 0x2), so a Firefight lobby never gets a
// campaign-only map.
extern "C" bool gui_survival_get_default_insertion(long campaign_id, long *map_id, short *insertion_point)
{
    long map_ids[64];
    long map_count = 64;
    levels_get_campaign_map_ids(campaign_id, map_ids, &map_count);
    for (long pass = 0; pass < 2; pass++)
    {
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
                bool found = pass == 0 ? gui_survival_insertion_available(campaign_id, map_ids[map_index], insertion_index)
                                       : (flags & 0x2) != 0;
                if (found)
                {
                    *map_id = map_ids[map_index];
                    *insertion_point = insertion_index;
                    return true;
                }
            }
        }
    }
    return false;
}

// ODST 0x825a7d30: the secondary skulls the signed-in local profiles found (profile +0x94, controller +0x9c)
extern "C" unsigned long gui_survival_found_secondary_skulls(void)
{
    unsigned long mask = 0;
    for (long controller_index = 0; controller_index < 4; controller_index++)
    {
        c_controller_interface *controller = controller_get((e_controller_index)controller_index);
        if (pregame_setup_controller_in_use(controller))
            mask |= (unsigned long)controller->get_player_profile_interface()->campaign.secondary_skulls_found;
    }
    return mask;
}

static const c_network_session_parameters::s_network_session_parameters_internal *pregame_setup_get_session_parameters()
{
    c_network_session *session = 0;
    if (!network_life_cycle_in_session(&session) || !session->established())
        return 0;
    return &session->get_session_parameters()->m_parameters;
}

static bool pregame_setup_campaign_map_unlocked(e_campaign_id campaign_id, e_map_id map_id)
{
    // PC: a Digsite mission belongs only to the Digsite lobby, where every one is open
    if (campaign_id == k_digsite_campaign_id)
        return false;
    levels_map_datum level;
    if (!levels_try_and_get_datum(g_level_globals.map_levels, map_id, (s_datum *)&level) || !test_bit(level.flags, 2))
        return false;
    const short index = levels_get_campaign_map_index(campaign_id, map_id);
    for (long i = 0; i < 4; ++i)
    {
        c_controller_interface *controller = controller_get((e_controller_index)i);
        if (pregame_setup_controller_in_use(controller) && controller->get_player_profile_interface()->get_unknown_flag_9c(index))
            return true;
    }
    return false;
}

static bool pregame_setup_set_coop_map(e_campaign_id campaign_id, e_map_id map_id, short insertion_point,
    const void *campaign_players, const void *campaign_progression, const void *hub_return)
{
    char scenario_path[256];
    levels_get_map_scenario_path(campaign_id, map_id, scenario_path, sizeof(scenario_path));
    return scenario_path[0] && network_squad_session_set_coop_game_options(campaign_id, map_id, scenario_path,
        insertion_point, campaign_players, campaign_progression, hub_return);
}

static const e_map_id k_campaign_hub_map_id = (e_map_id)0x1388;

// ---- PC: Digsite (odst_campaign_maps.h, gui_pregame_setup_manager.h) ----

static bool g_gui_digsite_lobby_requested = false;
static long g_gui_digsite_map_id = _map_id_none; // the mission last chosen in the Digsite lobby

static long gui_digsite_get_map_ids(long (&map_ids)[64])
{
    long count = 64;
    levels_get_campaign_map_ids(k_digsite_campaign_id, map_ids, &count);
    return count;
}

static bool gui_digsite_map_listed(long map_id)
{
    long map_ids[64];
    const long count = gui_digsite_get_map_ids(map_ids);
    for (long i = 0; i < count; ++i)
        if (map_ids[i] == map_id)
            return true;
    return false;
}

static bool gui_digsite_map_missing(long map_id)
{
    levels_map_datum level;
    return !levels_try_and_get_datum(g_level_globals.map_levels, map_id, (s_datum *)&level) ||
        test_bit(level.flags, k_levels_map_flag_port_map_missing);
}

// the mission the lobby opens on: the one last chosen, else the first whose map is there, else the first
static long gui_digsite_default_map_id()
{
    if (g_gui_digsite_map_id != _map_id_none && gui_digsite_map_listed(g_gui_digsite_map_id))
        return g_gui_digsite_map_id;
    long map_ids[64];
    const long count = gui_digsite_get_map_ids(map_ids);
    for (long i = 0; i < count; ++i)
        if (!gui_digsite_map_missing(map_ids[i]))
            return map_ids[i];
    return count > 0 ? map_ids[0] : _map_id_none;
}

// a Digsite mission as the squad's map, from its start: no armaments, progression or hub return carried in
static bool gui_digsite_set_session_map(long map_id, short insertion_point)
{
    if (map_id == _map_id_none)
        return false;
    s_pregame_campaign_setup_snapshot payload = {};
    return pregame_setup_set_coop_map((e_campaign_id)k_digsite_campaign_id, (e_map_id)map_id, insertion_point,
        payload.campaign_players, payload.campaign_progression, &payload.hub_return);
}

static bool gui_digsite_session_campaign(e_campaign_id *campaign_id, e_map_id *map_id)
{
    *campaign_id = _campaign_id_none;
    *map_id = _map_id_none;
    return network_life_cycle_session_get_map(campaign_id, map_id) && *campaign_id == k_digsite_campaign_id;
}

extern "C" bool gui_digsite_lobby_requested(void)
{
    return g_gui_digsite_lobby_requested;
}

// the Digsite lobby is open: asked for from Switch Lobby's DIGSITE, and the session holds a Digsite mission. A
// session left holding one without that (a restored setup, a returned game) is the campaign lobby, which
// gui_digsite_session_stale finds and gui_pregame_setup_manager_sync_coop_campaign moves off it
extern "C" bool gui_digsite_lobby_active(void)
{
    e_campaign_id campaign_id;
    e_map_id map_id;
    return g_gui_digsite_lobby_requested &&
        network_life_cycle_squad_session_get_ui_game_mode() == _gui_game_mode_campaign &&
        gui_digsite_session_campaign(&campaign_id, &map_id);
}

// a campaign session holding a Digsite mission outside the Digsite lobby
extern "C" bool gui_digsite_session_stale(void)
{
    e_campaign_id campaign_id;
    e_map_id map_id;
    return !g_gui_digsite_lobby_requested &&
        network_life_cycle_squad_session_get_ui_game_mode() == _gui_game_mode_campaign &&
        gui_digsite_session_campaign(&campaign_id, &map_id);
}

extern "C" bool gui_digsite_campaign_available(void)
{
    long map_ids[64];
    return gui_digsite_get_map_ids(map_ids) > 0;
}

extern "C" bool gui_digsite_session_map_missing(void)
{
    e_campaign_id campaign_id;
    e_map_id map_id;
    return gui_digsite_lobby_active() && gui_digsite_session_campaign(&campaign_id, &map_id) &&
        gui_digsite_map_missing(map_id);
}

static bool pregame_setup_can_resume_hub(e_controller_index controller)
{
    const long difficulty = campaign_metagame_get_highest_completed_difficulty(controller);
    return difficulty >= 0 && difficulty < 4;
}

// ODST 0x823f53e8: set gp_h100_from_mainmenu in the packed boolean portion of the gpdt variables.
static void pregame_setup_set_hub_from_mainmenu(unsigned char (&progression)[0x80])
{
    if (!global_game_globals || global_game_globals->game_progression_globals.index == -1)
        return;
    const s_game_progression_definition *definition = TAG_GET('gpdt', const s_game_progression_definition,
        global_game_globals->game_progression_globals.index);
    if (!definition || !definition->booleans.address)
        return;
    const long *names = static_cast<const long *>(definition->booleans.address);
    const long hub_from_mainmenu = pregame_lobby_odst_string_id(0x10689);
    for (long i = 0; i < definition->booleans.count; ++i)
    {
        if (names[i] != hub_from_mainmenu)
            continue;
        const long word_index = definition->integers.count + (i >> 5);
        if (word_index >= 0 && (unsigned long)word_index < sizeof(progression) / sizeof(unsigned long))
        {
            unsigned char *word = progression + word_index * sizeof(unsigned long);
            unsigned long value;
            memcpy(&value, word, sizeof(value));
            value |= 1UL << (i & 31);
            memcpy(word, &value, sizeof(value));
        }
        break;
    }
}

// ODST 0x8257e898: restore the first signed-in controller's co-op setup, or use an unlocked campaign map.
void gui_pregame_setup_manager_sync_coop_campaign(e_controller_index controller, long player_count)
{
    const auto *parameters = pregame_setup_get_session_parameters();
    const s_network_session_parameter_map *current = parameters ? parameters->map.get() : 0;
    if (!current)
        return;
    if (g_gui_digsite_lobby_requested)
    {
        // PC: the Digsite lobby keeps its mission (no saved game holds one)
        if (current->campaign_id != k_digsite_campaign_id)
            gui_digsite_set_session_map(gui_digsite_default_map_id(), 0);
        return;
    }

    const short insertion_point = (short)network_banhammer_find_cheaters_in_current_session();
    const long difficulty = user_interface_game_settings_get_campaign_difficulty();
    const long scoring = network_life_cycle_session_get_game_variant();
    const long primary_skulls = network_life_cycle_session_get_primary_skulls();
    const long secondary_skulls = network_life_cycle_session_get_global_map_precache_status();

    game_options options;
    const bool saved = player_count <= saved_game_files_get_max_coop_players() &&
        saved_game_files_controller_can_persist(controller) &&
        saved_game_files_read_game_options_for_player_count(controller, player_count, &options) &&
        options.campaign_id >= 1 && options.map_id >= 0 && options.campaign_insertion_point >= 0 &&
        options.campaign_insertion_point < 9 && options.campaign_difficulty >= 0 && options.campaign_difficulty < 4 &&
        options.campaign_id != k_digsite_campaign_id && // PC: a Digsite mission only in the Digsite lobby
        options.campaign_metagame_scoring >= 0 && options.campaign_metagame_scoring < 3 &&
        (options.primary_skulls & ~0x1ff) == 0 && (options.secondary_skulls & ~0x7f) == 0;
    if (!saved)
    {
        s_pregame_stored_campaign_setup stored;
        memcpy(&stored, game_preferences_get_mode_settings()->campaign_settings, sizeof(stored));
        options.campaign_id = current->campaign_id;
        options.map_id = current->map_id;
        if (stored.valid)
        {
            options.campaign_id = (e_campaign_id)stored.campaign_id;
            options.map_id = (e_map_id)stored.map_id;
        }
        const bool resume_hub = options.campaign_id == _campaign_id_pre_game_fallback &&
            options.map_id == k_campaign_hub_map_id && pregame_setup_can_resume_hub(controller);
        if (!resume_hub && !pregame_setup_campaign_map_unlocked(options.campaign_id, options.map_id))
        {
            options.campaign_id = (e_campaign_id)k_campaign_intro_campaign_id;
            options.map_id = (e_map_id)k_campaign_intro_map_id;
        }
        options.campaign_insertion_point = 0;
        memset(&options.campaign_armaments, 0, sizeof(options.campaign_armaments));
        memset(options.odst_campaign_data_1c0, 0, sizeof(options.odst_campaign_data_1c0));
        memset(options.odst_campaign_data_248, 0, sizeof(options.odst_campaign_data_248));
        if (resume_hub)
            pregame_setup_set_hub_from_mainmenu(options.odst_campaign_data_1c0);
        options.primary_skulls = primary_skulls & (long)controller_get_signed_in_mask1();
        options.secondary_skulls = secondary_skulls & (long)controller_get_signed_in_mask();
        options.campaign_difficulty = (short)difficulty;
        options.campaign_metagame_scoring = (short)scoring;
    }

    if (options.campaign_id != current->campaign_id || options.map_id != current->map_id ||
        options.campaign_insertion_point != insertion_point ||
        memcmp(&options.campaign_armaments, current->campaign_players, sizeof(current->campaign_players)) ||
        memcmp(options.odst_campaign_data_1c0, current->campaign_progression, sizeof(current->campaign_progression)) ||
        memcmp(options.odst_campaign_data_248, &current->hub_return, sizeof(current->hub_return)))
    {
        pregame_setup_set_coop_map(options.campaign_id, options.map_id, options.campaign_insertion_point,
            &options.campaign_armaments, options.odst_campaign_data_1c0, options.odst_campaign_data_248);
    }
    if (options.campaign_difficulty != difficulty)
        network_squad_session_set_campaign_difficulty((e_campaign_difficulty_level)options.campaign_difficulty);
    if (options.primary_skulls != primary_skulls)
        network_squad_session_set_primary_skulls(options.primary_skulls);
    if (options.secondary_skulls != secondary_skulls)
        network_squad_session_set_secondary_skulls(options.secondary_skulls);
    if (options.campaign_metagame_scoring != scoring)
        network_squad_session_set_campaign_metagame_scoring(options.campaign_metagame_scoring);
}

// ODST 0x8257f2a8: when a co-op Firefight lobby grows, the leader keeps the arena only if a local profile has it,
// and forces team scoring, no primary skulls and only found secondary skulls.
extern "C" void gui_pregame_setup_manager_survival_validate_squad_setup(void)
{
    e_campaign_id session_campaign_id = (e_campaign_id)k_campaign_intro_campaign_id;
    e_map_id session_map_id = (e_map_id)k_campaign_intro_map_id;
    network_life_cycle_session_get_map(&session_campaign_id, &session_map_id);
    long campaign_id = session_campaign_id;
    long map_id = session_map_id;
    short insertion_point = (short)network_banhammer_find_cheaters_in_current_session(); // the campaign insertion point
    if (!gui_survival_insertion_available(campaign_id, map_id, insertion_point))
    {
        long default_map_id = map_id;
        short default_insertion_point = insertion_point;
        if (gui_survival_get_default_insertion(k_campaign_intro_campaign_id, &default_map_id, &default_insertion_point))
        {
            if (user_interface_squad_set_map((e_campaign_id)k_campaign_intro_campaign_id, (e_map_id)default_map_id))
                network_squad_session_set_campaign_insertion_point(default_insertion_point);
        }
    }
    if (network_life_cycle_session_get_game_variant() != 1) // the campaign-metagame-scoring parameter
        network_squad_session_set_campaign_metagame_scoring(1);
    if (network_life_cycle_session_get_primary_skulls() != 0)
        network_squad_session_set_primary_skulls(0);
    unsigned long secondary = (unsigned long)network_life_cycle_session_get_global_map_precache_status(); // secondary skulls
    unsigned long found = secondary & gui_survival_found_secondary_skulls();
    if (found != secondary)
        network_squad_session_set_secondary_skulls((long)found);
}

// ODST 0x82555a58: a stored Firefight setup is used only when complete
static bool gui_survival_setup_valid(const s_survival_setup_data *survival)
{
    return survival->valid && survival->campaign_id >= 1 && survival->map_id >= 0 && survival->insertion_point >= 0 &&
        survival->insertion_point < k_levels_maximum_insertion_points && survival->difficulty >= 0 && survival->difficulty < 4 &&
        survival->metagame_scoring == 1 && ((unsigned long)survival->secondary_skulls & ~0x7fUL) == 0;
}
// @address 0x19a840 ??0game_options@@QAA@XZ
// @address 0x19c310 ?game_state_read_game_options_from_persistent_storage_blocking@@YA_NW4e_controller_index@@PAUgame_options@@@Z
// XDK C++03 unions cannot contain game_options or c_game_variant constructors.
// These overlapping buffers are filled by the storage and setup APIs.

// @address 0x4a2f48 gui_pregame_setup_manager_apply_pending_setup
extern "C" void gui_pregame_setup_manager_apply_pending_setup(c_gui_pregame_setup_manager *manager, s_pregame_setup_params *setup)
{
    unsigned char *item_locked = manager->m_item_locked;
    s_pregame_setup_work work_data;
    c_game_variant &variant = work_data.variant();
    u_options_buffer &options_buffer = work_data.options_buffer;
    int &request_mode = work_data.request_mode;
    u_pregame_setup_data &request_setup = work_data.request_setup;
    for (unsigned int remaining = 8; remaining != 0; --remaining)
        *item_locked++ = false;
    if (!network_squad_session_set_ui_game_mode((e_gui_game_mode)setup->mode))
        return;
    request_mode = setup->mode;
    switch (request_mode) {
    case _gui_game_mode_campaign: {
        s_pregame_stored_campaign_setup campaign_settings;
        memcpy(&campaign_settings, &setup->data, sizeof(campaign_settings));
        const s_pregame_stored_campaign_setup *campaign = &campaign_settings;
        if (g_gui_digsite_lobby_requested)
        {
            // PC: the Digsite lobby: the mission last chosen there (or the session's, kept across a change of network),
            // the campaign's own difficulty, scoring and skulls
            long map_id = gui_digsite_default_map_id();
            short insertion_point = 0;
            if (campaign->valid == k_campaign_setup_session_snapshot && campaign->campaign_id == k_digsite_campaign_id &&
                gui_digsite_map_listed(campaign->map_id))
            {
                map_id = campaign->map_id;
                insertion_point = campaign->insertion_point;
            }
            if (gui_digsite_set_session_map(map_id, insertion_point))
            {
                const bool settings_valid = campaign->valid && campaign->difficulty >= 0 && campaign->difficulty < 4;
                network_squad_session_set_campaign_difficulty(settings_valid ?
                    (e_campaign_difficulty_level)campaign->difficulty : _campaign_difficulty_level_normal);
                network_squad_session_set_campaign_metagame_scoring(settings_valid ? campaign->metagame_scoring : 0);
                network_squad_session_set_primary_skulls(settings_valid ?
                    campaign->primary_skulls & controller_get_signed_in_mask1() & 0x1ff : 0);
                network_squad_session_set_secondary_skulls(settings_valid ?
                    campaign->secondary_skulls & controller_get_signed_in_mask() & 0x7f : 0);
                break;
            }
            g_gui_digsite_lobby_requested = false; // no Digsite missions: the campaign lobby as ever
        }
        if (campaign->valid == k_campaign_setup_session_snapshot && campaign->campaign_id != k_digsite_campaign_id)
        {
            s_pregame_campaign_setup_snapshot snapshot;
            memcpy(&snapshot, &setup->data, sizeof(snapshot));
            if (pregame_setup_set_coop_map((e_campaign_id)campaign->campaign_id, (e_map_id)campaign->map_id,
                    campaign->insertion_point, snapshot.campaign_players, snapshot.campaign_progression, &snapshot.hub_return))
            {
                network_squad_session_set_campaign_difficulty((e_campaign_difficulty_level)campaign->difficulty);
                network_squad_session_set_campaign_metagame_scoring(campaign->metagame_scoring);
                network_squad_session_set_primary_skulls(campaign->primary_skulls);
                network_squad_session_set_secondary_skulls(campaign->secondary_skulls);
                break;
            }
        }
        // ODST: c100 is the fallback map (retail 0x82555610); Halo 3's 005_intro (0xbbd) is not on the disc
        long campaign_id = k_campaign_intro_campaign_id;
        long map_id = k_campaign_intro_map_id;
        long difficulty = -1;
        long primary_skulls = 0;
        long secondary_skulls = 0;
        long metagame_scoring = 0;
        unsigned short insertion_point = 0;
        s_pregame_campaign_setup_snapshot payload = {};
        bool setup_valid = false;
        const long max_coop_players = saved_game_files_get_max_coop_players();
        long target_players = 0;
        if (user_interface_squad_exists()) {
            long total = user_interface_squad_get_player_count();
            if (total == 0) {
                for (long i = 0; i < 4; ++i) {
                    if (pregame_setup_controller_in_use(controller_get((e_controller_index)i)))
                        ++target_players;
                }
            } else if (total >= 1 && total <= max_coop_players && user_interface_squad_get_local_player_count() == total) {
                target_players = total;
            }
        } else {
            for (long i = 0; i < 4; ++i) {
                if (pregame_setup_controller_in_use(controller_get((e_controller_index)i)))
                    ++target_players;
            }
        }
        if (target_players >= 1 && target_players <= max_coop_players) {
            long preferred = g_user_interface_globals.active_controller.peek();
            if ((unsigned long)preferred < 4 &&
                pregame_setup_controller_in_use(controller_get((e_controller_index)preferred)) &&
                saved_game_files_controller_can_persist(preferred))
            {
                new (&options_buffer) game_options;
                setup_valid = saved_game_files_read_game_options_for_player_count(
                    (e_controller_index)preferred, target_players, &options_buffer.options());
            }
            for (long controller_index = 0; !setup_valid && controller_index < 4; controller_index++) {
                if (controller_index == preferred)
                    continue;
                c_controller_interface *controller = controller_get((e_controller_index)controller_index);
                if (pregame_setup_controller_in_use(controller) &&
                    saved_game_files_controller_can_persist(controller_index))
                {
                    new (&options_buffer) game_options;
                    setup_valid = saved_game_files_read_game_options_for_player_count(
                        (e_controller_index)controller_index, target_players, &options_buffer.options());
                }
            }
        }
        if (!setup_valid) {
            bool resume_hub = false;
            if (campaign->campaign_id == k_campaign_intro_campaign_id && campaign->map_id == k_campaign_hub_map_id)
            {
                for (long i = 0; i < k_number_of_controllers && !resume_hub; ++i)
                {
                    const auto controller = (e_controller_index)i;
                    resume_hub = pregame_setup_controller_in_use(controller_get(controller)) &&
                        pregame_setup_can_resume_hub(controller);
                }
            }
            if (!(campaign->valid && campaign->campaign_id >= 0
                && campaign->difficulty >= 0 && campaign->difficulty < 4 && campaign->map_id >= 0 &&
                (campaign->map_id != k_campaign_hub_map_id || resume_hub))) {
                campaign_settings = {};
                campaign_settings.valid = 1;
                campaign_settings.campaign_id = k_campaign_intro_campaign_id;
                campaign_settings.map_id = k_campaign_intro_map_id;
                campaign_settings.difficulty = _campaign_difficulty_level_normal;
                memcpy(&request_setup, &campaign_settings, sizeof(campaign_settings));
                global_preferences_set_mode_setup(&request_mode);
            }
            difficulty = campaign->difficulty;
            insertion_point = campaign->insertion_point;
            metagame_scoring = campaign->metagame_scoring;
            primary_skulls = campaign->primary_skulls;
            secondary_skulls = campaign->secondary_skulls;
            if (resume_hub && campaign->map_id == k_campaign_hub_map_id)
            {
                campaign_id = campaign->campaign_id;
                map_id = campaign->map_id;
                pregame_setup_set_hub_from_mainmenu(payload.campaign_progression);
            }
            else if (pregame_setup_campaign_map_unlocked((e_campaign_id)campaign->campaign_id, (e_map_id)campaign->map_id))
            {
                campaign_id = campaign->campaign_id;
                map_id = campaign->map_id;
            }
        }
        else
        {
            const game_options &saved_options = options_buffer.options();
            campaign_id = saved_options.campaign_id;
            map_id = saved_options.map_id;
            difficulty = saved_options.campaign_difficulty;
            primary_skulls = saved_options.primary_skulls;
            secondary_skulls = saved_options.secondary_skulls;
            metagame_scoring = saved_options.campaign_metagame_scoring;
            insertion_point = saved_options.campaign_insertion_point;
            memcpy(payload.campaign_players, &saved_options.campaign_armaments, sizeof(payload.campaign_players));
            memcpy(payload.campaign_progression, saved_options.odst_campaign_data_1c0, sizeof(payload.campaign_progression));
            memcpy(&payload.hub_return, saved_options.odst_campaign_data_248, sizeof(payload.hub_return));
        }
        user_interface_create_new_squad(_network_session_class_offline);
        if (!pregame_setup_set_coop_map((e_campaign_id)campaign_id, (e_map_id)map_id, insertion_point,
                payload.campaign_players, payload.campaign_progression, &payload.hub_return))
            pregame_setup_set_coop_map((e_campaign_id)k_campaign_intro_campaign_id, (e_map_id)k_campaign_intro_map_id,
                insertion_point, payload.campaign_players, payload.campaign_progression, &payload.hub_return);
        network_squad_session_set_campaign_difficulty((e_campaign_difficulty_level)difficulty);
        network_squad_session_set_campaign_metagame_scoring(metagame_scoring);
        network_squad_session_set_primary_skulls(primary_skulls & controller_get_signed_in_mask1() & 0x1ff);
        network_squad_session_set_secondary_skulls(secondary_skulls & controller_get_signed_in_mask() & 0x7f);
        break;
    }
    case _gui_game_mode_survival: {
        // ODST 0x82555a58: Firefight runs a campaign map at one of its Firefight insertions with team scoring
        const s_survival_setup_data *survival = &setup->data.survival;
        if (!gui_survival_setup_valid(survival)) {
            memset(&request_setup.survival, 0, sizeof(request_setup.survival));
            request_setup.survival.campaign_id = k_campaign_intro_campaign_id;
            long default_map_id = k_campaign_intro_map_id;
            short default_insertion_point = 0;
            gui_survival_get_default_insertion(k_campaign_intro_campaign_id, &default_map_id, &default_insertion_point);
            request_setup.survival.map_id = default_map_id;
            request_setup.survival.insertion_point = default_insertion_point;
            request_setup.survival.difficulty = _campaign_difficulty_level_normal;
            request_setup.survival.metagame_scoring = 1;
            request_setup.survival.valid = 1;
            global_preferences_set_mode_setup(&request_mode);
            survival = &request_setup.survival;
        }
        long campaign_id = survival->campaign_id;
        long map_id = survival->map_id;
        short insertion_point = survival->insertion_point;
        if (!gui_survival_insertion_available(campaign_id, map_id, insertion_point)) {
            campaign_id = k_campaign_intro_campaign_id;
            map_id = k_campaign_intro_map_id;
            insertion_point = 0;
            gui_survival_get_default_insertion(k_campaign_intro_campaign_id, &map_id, &insertion_point);
        }
        user_interface_create_new_squad(_network_session_class_offline);
        if (!user_interface_squad_set_map((e_campaign_id)campaign_id, (e_map_id)map_id))
            user_interface_squad_set_map((e_campaign_id)k_campaign_intro_campaign_id, (e_map_id)k_campaign_intro_map_id);
        network_squad_session_set_campaign_difficulty((e_campaign_difficulty_level)survival->difficulty);
        network_squad_session_set_campaign_metagame_scoring(1);
        network_squad_session_set_primary_skulls(0);
        network_squad_session_set_secondary_skulls((long)(gui_survival_found_secondary_skulls() & (unsigned long)survival->secondary_skulls));
        network_squad_session_set_campaign_insertion_point(insertion_point);
        break;
    }
    case _gui_game_mode_multiplayer: {
        s_custom_setup_data *custom = &setup->data.custom();
        bool valid = true;
        valid = valid && custom->valid;
        if (valid && custom->selection_valid)
            valid = valid && (custom->selection == -1 || (custom->selection >= 0 && custom->selection < 3));
        valid = valid && game_engine_variant_is_valid(&custom->variant);
        if (valid && custom->selection1_valid)
            valid = valid && (custom->selection1 == -1 || (custom->selection1 >= 0 && custom->selection1 < 3));
        valid = valid && map_variant_is_valid((const s_map_variant_validation *)custom->map_variant_data);
        if (!valid) {
            if (c_gui_game_variant_selected_item::get_game_engine_item_count(_game_engine_slayer) > 0)
                game_engine_tag_defined_variant_get_built_in_variant(_game_engine_slayer, 0, &request_setup.custom().variant);
            else
                game_engine_variant_initialize_default(&request_setup.custom().variant, _game_engine_slayer);
            memset(&request_setup.custom().selection_valid, 0, sizeof(s_pregame_setup_item_source));
            request_setup.custom().selection_valid = 1;
            request_setup.custom().selection = 0;
            long map = levels_get_default_multiplayer_map_id();

            ((c_map_variant *)request_setup.custom().map_variant_data)->create_default((e_map_id)map);
            memset(&request_setup.custom().selection1_valid, 0, sizeof(s_pregame_setup_item_source));
            request_setup.custom().selection1_valid = 1;
            request_setup.custom().selection1 = -1;
            request_setup.custom().valid = 1;
            global_preferences_set_mode_setup(&request_mode);
            custom = &request_setup.custom();
        }
        user_interface_create_new_squad(_network_session_class_system_link);
        if (!user_interface_squad_set_game_variant_with_verify(&custom->variant)) {
            variant.engine_type = 0;
            memset(variant.variant_storage, 0, sizeof(variant.variant_storage));
            memset(variant.variant_storage, 0, sizeof(variant.variant_storage));
            if (c_gui_game_variant_selected_item::get_game_engine_item_count(_game_engine_slayer) > 0)
                game_engine_tag_defined_variant_get_built_in_variant(_game_engine_slayer, 0, &variant);
            else
                game_engine_variant_initialize_default(&variant, _game_engine_slayer);
            user_interface_squad_set_game_variant_with_verify(&variant);
        }
        if (!user_interface_squad_set_map_variant_with_verify((s_user_interface_session_privacy_request *)custom->map_variant_data)) {
            new (options_buffer.map_variant_space) c_map_variant();
            long map = levels_get_default_multiplayer_map_id();
            ((c_map_variant *)options_buffer.map_variant_space)->create_default((e_map_id)map);
            user_interface_squad_set_map_variant_with_verify((s_user_interface_session_privacy_request *)options_buffer.map_variant_space);
        }
        break;
    }
    case _gui_game_mode_matchmaking: {
        s_matchmaking_setup_data *matchmaking = &setup->data.matchmaking;
        if (!matchmaking->valid) {
            request_setup.matchmaking.valid = 1;
            request_setup.matchmaking.hopper = 0xFFFF;
            global_preferences_set_mode_setup(&request_mode);
            matchmaking = &request_setup.matchmaking;
        }
        long controller = 0;
        long next;
        const wchar_t *name;
        do {
            name = user_interface_controller_get_player_profile_name((e_controller_index)controller);
            if (name && wcslen(name)) {
                user_interface_session_set_name(name, name);
                break;
            }
            switch (controller + 1) {
            case 0: next = 0; break;
            case 1: next = 1; break;
            case 2: next = 2; break;
            case 3: next = 3; break;
            default: next = -1; break;
            }
            controller = next;
        } while (next != -1);
        ::user_interface_squad_set_start_mode(_network_game_start_mode_matchmaking);
#if defined(HALO3_64BIT)
        {
            unsigned short hopper_id = (unsigned short)matchmaking->hopper;
            if (!odst_matchmaking_is_custom_hopper(hopper_id))
                hopper_id = k_odst_matchmaking_hopper_firefight;
            long mm_diff = odst_matchmaking_get_preferred_difficulty();
            network_squad_session_set_campaign_difficulty((e_campaign_difficulty_level)mm_diff);
            user_interface_matchmaking_set_hopper((short)hopper_id);
            odst_matchmaking_refresh_game_set_for_difficulty(hopper_id, mm_diff);
        }
#else
        user_interface_matchmaking_set_hopper((short)matchmaking->hopper);
#endif
        break;
    }
    case _gui_game_mode_mapeditor: {
        s_mapeditor_setup_data *editor = &setup->data.mapeditor;
        bool valid = true;
        valid = valid && editor->valid;
        if (valid && editor->selection_valid)
            valid = valid && (editor->selection == -1 || (editor->selection >= 0 && editor->selection < 3));
        valid = valid && map_variant_is_valid((const s_map_variant_validation *)editor->map_variant_data);
        if (!valid) {
            long map = levels_get_default_multiplayer_map_id();
            ((c_map_variant *)request_setup.mapeditor.map_variant_data)->create_default((e_map_id)map);
            memset(&request_setup.mapeditor.selection_valid, 0, sizeof(s_pregame_setup_item_source));
            request_setup.mapeditor.selection_valid = 1;
            request_setup.mapeditor.selection = -1;
            request_setup.mapeditor.valid = 1;
            global_preferences_set_mode_setup(&request_mode);
            editor = &request_setup.mapeditor;
        }
        variant.engine_type = 0;
        memset(variant.variant_storage, 0, sizeof(variant.variant_storage));
        memset(variant.variant_storage, 0, sizeof(variant.variant_storage));
        user_interface_create_new_squad(_network_session_class_system_link);
        if (!user_interface_squad_set_map_variant_with_verify((s_user_interface_session_privacy_request *)editor->map_variant_data)) {
            new (options_buffer.map_variant_space) c_map_variant();
            long map = levels_get_default_multiplayer_map_id();
            ((c_map_variant *)options_buffer.map_variant_space)->create_default((e_map_id)map);
            user_interface_squad_set_map_variant_with_verify((s_user_interface_session_privacy_request *)options_buffer.map_variant_space);
        }
        if (c_gui_game_variant_selected_item::get_game_engine_item_count(_game_engine_sandbox) > 0) {
            game_engine_tag_defined_variant_get_built_in_variant(_game_engine_sandbox, 0, &variant);
            user_interface_squad_set_game_variant_with_verify(&variant);
        }
        else {
            game_engine_variant_initialize_default(&variant, _game_engine_sandbox);
            user_interface_squad_set_game_variant_with_verify(&variant);
        }
        break;
    }
    case _gui_game_mode_theater: {
        memset(&request_setup.theater.film, 0, sizeof(request_setup.theater.film));
        request_setup.theater.film.film_type = 0;
        request_setup.theater.film.campaign_id = -1;
        request_setup.theater.film.map_id = -1;
        request_setup.theater.film.difficulty = _campaign_difficulty_level_normal;
        request_setup.theater.film.controller_index = -1;
        request_setup.theater.valid = 1;
        global_preferences_set_mode_setup(&request_mode);
        long controller = 0;
        long next;
        const wchar_t *name;
        do {
            name = user_interface_controller_get_player_profile_name((e_controller_index)controller);
            if (name && wcslen(name)) {
                user_interface_session_set_name(name, name);
                break;
            }
            switch (controller + 1) {
            case 0: next = 0; break;
            case 1: next = 1; break;
            case 2: next = 2; break;
            case 3: next = 3; break;
            default: next = -1; break;
            }
            controller = next;
        } while (next != -1);
        ::user_interface_squad_set_start_mode(_network_game_start_mode_film);
        e_network_session_class session_class = network_squad_session_get_session_class();
        user_interface_squad_set_film(&request_setup.theater.film.film_type, session_class == _network_session_class_xbox_live);
        break;
    }
    // match: 0x4a2f48: unreachable hint omits dead branch check
    default: __assume(0);
    }
    for (long controller = 0; controller < 4; controller++)
        user_interface_controller_update_network_properties((e_controller_index)controller);
}

// @address 0x4c73d8 gui_pregame_setup_manager_get_film_map_title
extern "C" bool gui_pregame_setup_manager_get_film_map_title(void *context, wchar_t *output, long capacity)
{
    const s_saved_film_description *film = user_interface_game_settings_get_film();
    if (!film || film->film_type == _pregame_saved_film_none || gui_pregame_setup_manager_film_is_invalid(*film))
        return false;

    const auto *parameters = pregame_setup_get_session_parameters();
    const auto *film_options = parameters ? &parameters->saved_film_game_options : 0;
    const game_options *options = film_options && film_options->get_allowed() ? &film_options->m_data.options : 0;
    if (film->film_type == _pregame_saved_film_survival ||
        (options && options->survival_mode_enabled && options->campaign_id == film->campaign_id && options->map_id == film->map_id))
        return parse_xml_lobby_survival_map_name(context, output, capacity);
    return parse_xml_lobby_campaign_map_name(context, output, capacity);
}

// @address 0x8a3c0 ?ustrnzcpy@@YAPA_WPA_WPB_WJ@Z
// @address 0x4eb608 ?find_title_and_description@c_gui_difficulty_selected_item@@SA_NW4e_campaign_difficulty_level@@PAV?$c_static_wchar_string@$0EAA@@@1@Z
// @address 0x3b4e98 ?network_life_cycle_session_get_map@@YA_NPAW4e_campaign_id@@PAW4e_map_id@@@Z
// @address 0x495440 ?network_squad_session_get_hopper@@YAGXZ
// @address 0x46d740 ?user_interface_game_settings_get_campaign_difficulty@@YA?AW4e_campaign_difficulty_level@@XZ
// @address 0x3b5178 ?user_interface_game_settings_get_game_variant@@YAPBVc_game_variant@@XZ
// @address 0x3b52f8 user_interface_game_settings_try_and_get_map_variant
// @address 0x1e7238 levels_try_and_get_datum
// @address 0x1bfeb8 ?set@?$c_static_wchar_string@$0EAA@@@QAAXPB_W@Z
// @address 0x4835a0 user_interface_global_string_get
// @address 0x4795f8 ?user_interface_networking_get_session_advertisement@@YA?AW4e_gui_network_session_advertisement_mode@@XZ

// @address 0x4790c8 gui_pregame_setup_manager_initialize_squad_for_mode
bool gui_pregame_setup_manager_initialize_squad_for_mode(long game_mode)
{
    g_gui_digsite_lobby_requested = false; // PC: any mode chosen is not Digsite (..._for_digsite)
    bool success = true;
    bool is_new_session = false;
    if (!user_interface_squad_exists())
    {
        success = user_interface_squad_restart(
            gui_pregame_setup_manager_is_everyone_online_enabled() && online_local_xuid_is_online_enabled() ? 2 : 0);
        is_new_session = true;
    }
    if (success)
    {
        success = false;
        if (network_squad_session_set_ui_game_mode((e_gui_game_mode)game_mode))
        {
            global_preferences_get_mode_setup(&g_pregame_setup_manager, game_mode);
            if (user_interface_squad_exists())
            {
                c_gui_pregame_setup_manager::set_default_privacy((e_gui_game_mode)game_mode, is_new_session);
                success = true;
            }
        }
        g_pregame_setup_manager.m_pending_setup_valid = false;
    }
    return success;
}

// PC: the Switch Lobby's DIGSITE: the campaign mode, its setup (applied by gui_pregame_setup_manager_apply_pending_setup)
// Digsite's
extern "C" bool gui_pregame_setup_manager_initialize_squad_for_digsite(void)
{
    if (!gui_digsite_campaign_available())
        return false;
    const bool success = gui_pregame_setup_manager_initialize_squad_for_mode(_gui_game_mode_campaign);
    g_gui_digsite_lobby_requested = success;
    return success;
}

static s_pregame_campaign_setup_snapshot pregame_setup_capture_campaign()
{
    s_pregame_campaign_setup_snapshot snapshot = {};
    const auto *parameters = pregame_setup_get_session_parameters();
    const s_network_session_parameter_map *map = parameters ? parameters->map.get() : 0;
    if (map)
    {
        snapshot.settings.valid = 1;
        snapshot.settings.campaign_id = map->campaign_id;
        snapshot.settings.map_id = map->map_id;
        memcpy(snapshot.campaign_players, map->campaign_players, sizeof(snapshot.campaign_players));
        memcpy(snapshot.campaign_progression, map->campaign_progression, sizeof(snapshot.campaign_progression));
        snapshot.hub_return = map->hub_return;
    }
    snapshot.settings.insertion_point = (short)network_banhammer_find_cheaters_in_current_session();
    snapshot.settings.difficulty = user_interface_game_settings_get_campaign_difficulty();
    snapshot.settings.metagame_scoring = (short)network_life_cycle_session_get_game_variant();
    snapshot.settings.primary_skulls = network_life_cycle_session_get_primary_skulls();
    snapshot.settings.secondary_skulls = network_life_cycle_session_get_global_map_precache_status();
    return snapshot;
}

// @address 0x4a2d18 gui_pregame_setup_manager_save_current_setup
extern "C" void gui_pregame_setup_manager_save_current_setup(long mode, const void *stored_setup, s_pregame_setup_params *storage)
{
    const s_pregame_stored_setup_layout *source = static_cast<const s_pregame_stored_setup_layout *>(stored_setup);
    switch (mode)
    {
    case _gui_game_mode_campaign:
    {
        s_pregame_campaign_setup_snapshot campaign = pregame_setup_capture_campaign();
        if (campaign.settings.valid)
            campaign.settings.valid = k_campaign_setup_session_snapshot;
        memcpy(&storage->data, &campaign, sizeof(campaign));
        break;
    }
    case _gui_game_mode_survival:
    {
        // ODST 0x8255535c: the session's Firefight arena, difficulty, scoring and skulls
        s_survival_setup_data *survival = &storage->data.survival;
        network_life_cycle_session_get_map((e_campaign_id *)&survival->campaign_id, (e_map_id *)&survival->map_id);
        survival->insertion_point = (short)network_banhammer_find_cheaters_in_current_session(); // the insertion point
        survival->difficulty = user_interface_game_settings_get_campaign_difficulty();
        survival->metagame_scoring = network_life_cycle_session_get_game_variant(); // the scoring parameter
        survival->primary_skulls = network_life_cycle_session_get_primary_skulls();
        survival->secondary_skulls = network_life_cycle_session_get_global_map_precache_status(); // secondary skulls
        survival->valid = 1;
        break;
    }
    case _gui_game_mode_multiplayer:
    {
        s_custom_setup_data *custom = &storage->data.custom();
        const c_game_variant *game_variant = user_interface_game_settings_get_game_variant();
        const c_map_variant *map_variant = (const c_map_variant *)user_interface_game_settings_try_and_get_map_variant();
        custom->selection_valid = 0;
        if (game_variant != 0)
        {
            custom->variant.copy_from_and_validate(game_variant);
            if (source->custom.variant.is_equal_to(game_variant))
                memcpy(&custom->selection_valid, &source->custom.selection_valid, sizeof(s_pregame_setup_item_source));
        }
        custom->selection1_valid = 0;
        if (map_variant != 0)
        {
            memcpy(custom->map_variant_data, map_variant, sizeof(*map_variant));
            if (map_variant_test_equal(source->custom.map_variant_data, map_variant))
                memcpy(&custom->selection1_valid, &source->custom.selection1_valid, sizeof(s_pregame_setup_item_source));
        }
        else
        {
            ((c_map_variant *)custom->map_variant_data)->create_default((e_map_id)levels_get_default_multiplayer_map_id());
        }
        custom->valid = 1;
        break;
    }
    case _gui_game_mode_matchmaking:
    {
        s_matchmaking_setup_data *matchmaking = &storage->data.matchmaking;
        matchmaking->hopper = network_squad_session_get_hopper();
        matchmaking->valid = 1;
        break;
    }
    case _gui_game_mode_mapeditor:
    {
        s_mapeditor_setup_data *editor = &storage->data.mapeditor;
        const c_map_variant *map_variant = (const c_map_variant *)user_interface_game_settings_try_and_get_map_variant();
        editor->selection_valid = 0;
        if (map_variant != 0)
        {
            memcpy(editor->map_variant_data, map_variant, sizeof(*map_variant));
            if (map_variant_test_equal(source->mapeditor.map_variant_data, map_variant))
                memcpy(&editor->selection_valid, &source->mapeditor.selection_valid, sizeof(s_pregame_setup_item_source));
        }
        else
        {
            ((c_map_variant *)editor->map_variant_data)->create_default((e_map_id)levels_get_default_multiplayer_map_id());
        }
        editor->valid = 1;
        break;
    }
    case _gui_game_mode_theater:
    {
        s_theater_setup_data *theater = &storage->data.theater;
        const s_saved_film_description *film = ((s_saved_film_description *)::user_interface_game_settings_get_film());
        if (film != 0)
        {
            memcpy(&theater->film, film, sizeof(*film));
            theater->valid = 1;
        }
        break;
    }
    }
}

__forceinline e_gui_selected_item_type c_gui_selected_item::get_selection_type() const
{
    return m_type;
}


static __forceinline bool gui_pregame_setup_manager_any_online_user()
{
    bool result = false;
    for (long user_index = 0; user_index < 4; user_index++)
    {
        if (online_cached_user_is_silver_or_gold(user_index))
        {
            result = true;
            break;
        }
    }
    return result;
}


// @address 0x4a1f10 ?set_selected_item@c_gui_pregame_setup_manager@@QAAXW4e_controller_index@@PBVc_gui_selected_item@@_NJ@Z
void c_gui_pregame_setup_manager::set_selected_item(
    e_controller_index controller_index, const c_gui_selected_item *selected_item, bool locked, long parent_screen_index)
{
    const c_gui_simple_selected_item *selection = (const c_gui_simple_selected_item *)selected_item;
    const c_gui_pregame_selected_item_calls *calls = (const c_gui_pregame_selected_item_calls *)selected_item;
    const s_pregame_setup_storage *last_setup = (const s_pregame_setup_storage *)global_preferences_get_game_setup_storage();
    bool setup_changed = false;
    s_pregame_setup_selection setup;
    setup.mode = network_life_cycle_squad_session_get_ui_game_mode();
    switch (selected_item->get_selection_type())
    {
    case _gui_selected_item_campaign:
    {
        if (setup.mode == _gui_game_mode_survival)
        {
            // ODST 0x825540ec: a Firefight arena is a campaign map and one of its insertions. The port also refuses an
            // arena no local profile has unlocked (survival_level_locked entries).
            const c_gui_level_selected_item *arena = (const c_gui_level_selected_item *)selected_item;
            if (!arena->m_locked && user_interface_squad_set_map((e_campaign_id)arena->m_sort_key, arena->m_map_id))
            {
                setup.survival = *global_preferences_get_survival_setup();
                setup_changed = true;
                setup.survival.campaign_id = arena->m_sort_key;
                setup.survival.map_id = arena->m_map_id;
                setup.survival.insertion_point = (short)arena->m_extra;
                m_item_locked[selected_item->get_selection_type()] = locked;
                network_squad_session_set_campaign_insertion_point(arena->m_extra);
            }
            else
            {
                user_interface_play_sound(_ui_sound_error, -1);
            }
            break;
        }
        const auto *mission = static_cast<const c_gui_level_selected_item *>(selected_item);
        const auto campaign_id = (e_campaign_id)mission->m_sort_key;
        const e_map_id map_id = mission->m_map_id;
        const short insertion_point = (short)mission->m_extra;
        const bool valid_controller = VALID_INDEX(controller_index, k_number_of_controllers);
        const bool resume_hub = campaign_id == _campaign_id_pre_game_fallback && map_id == k_campaign_hub_map_id &&
            valid_controller && pregame_setup_can_resume_hub(controller_index);
        levels_map_datum level;
        bool map_set = false;
        if (levels_try_and_get_datum(g_level_globals.map_levels, map_id, (s_datum *)&level) &&
            (test_bit(level.flags, 2) || resume_hub))
        {
            s_pregame_campaign_setup_snapshot payload = {};
            if (valid_controller && user_interface_squad_get_player_count() == 1 && campaign_id != k_digsite_campaign_id)
            {
                // The PC stores solo GPDT in the checkpoint's game options.
                game_options saved_options;
                if (saved_game_files_read_game_options_for_player_count(controller_index, 1, &saved_options))
                    memcpy(payload.campaign_progression, saved_options.odst_campaign_data_1c0,
                        sizeof(payload.campaign_progression));
            }
            if (resume_hub)
                pregame_setup_set_hub_from_mainmenu(payload.campaign_progression);
            map_set = pregame_setup_set_coop_map(campaign_id, map_id, insertion_point, payload.campaign_players,
                payload.campaign_progression, &payload.hub_return);
        }
        if (map_set && campaign_id == k_digsite_campaign_id)
        {
            // PC: a Digsite mission is remembered for the Digsite lobby, not stored as the campaign's setup
            g_gui_digsite_map_id = map_id;
            m_item_locked[selected_item->get_selection_type()] = locked;
        }
        else if (map_set)
        {
            setup.campaign = last_setup->campaign;
            setup_changed = true;
            setup.campaign.campaign_id = campaign_id;
            setup.campaign.map_id = map_id;
            setup.campaign.insertion_point = insertion_point;
            m_item_locked[selected_item->get_selection_type()] = locked;
        }
        else
        {
            user_interface_play_sound(_ui_sound_error, -1);
        }
        break;
    }
    case _gui_selected_item_difficulty:
        if (network_squad_session_set_campaign_difficulty((e_campaign_difficulty_level)((const c_gui_difficulty_selected_item *)selected_item)->m_difficulty))
        {
#if defined(HALO3_64BIT)
            if (setup.mode == _gui_game_mode_matchmaking)
            {
                long mm_diff = ((const c_gui_difficulty_selected_item *)selected_item)->m_difficulty;
                odst_matchmaking_set_preferred_difficulty(mm_diff);
                odst_matchmaking_refresh_game_set_for_difficulty(network_squad_session_get_hopper(), mm_diff);
                m_item_locked[selected_item->get_selection_type()] = locked;
                break;
            }
#endif
            if (setup.mode == _gui_game_mode_survival)
            {
                // ODST 0x82554260: the difficulty goes into the Firefight record
                setup.survival = *global_preferences_get_survival_setup();
                setup_changed = true;
                setup.survival.difficulty = ((const c_gui_difficulty_selected_item *)selected_item)->m_difficulty;
                m_item_locked[selected_item->get_selection_type()] = locked;
                break;
            }
            setup.campaign = last_setup->campaign;
            setup_changed = true;
            setup.campaign.difficulty = ((const c_gui_difficulty_selected_item *)selected_item)->m_difficulty;
            m_item_locked[selected_item->get_selection_type()] = locked;
        }
        else
        {
            user_interface_play_sound(_ui_sound_error, -1);
        }
        break;
    case _gui_selected_item_map:
    {
        s_pregame_setup_map *map_setup;
        if (setup.mode == _gui_game_mode_multiplayer)
        {
            memcpy(&setup.custom(), &last_setup->custom, sizeof(setup.custom()));
            map_setup = &setup.custom().map;
        }
        else
        {
            memcpy(&setup.mapeditor, &last_setup->mapeditor, sizeof(setup.mapeditor));
            map_setup = &setup.mapeditor.map;
        }
        c_map_variant *map_variant = (c_map_variant *)map_setup->variant;
        setup_changed = true;
        memset(&map_setup->source, 0, sizeof(map_setup->source));
        map_setup->source.valid = true;
        map_setup->source.location = calls->get_location();
        switch (map_setup->source.location)
        {
        case _gui_stored_item_location_saved_game_file:
        case _gui_stored_item_location_autosave_queue:
            ((const c_gui_map_selected_item *)selected_item)->get_map_variant(map_variant);
            calls->get_name(map_setup->source.name, 256);
            break;
        default:
            map_variant->create_default((e_map_id)selection->m_metadata.map_id);
            map_setup->source.name[0] = 0;
            break;
        }
        controller_get((e_controller_index)controller_index)->get_player_identifier(&map_setup->source.owner);
        if (map_variant_is_valid((const s_map_variant_validation *)map_variant))
        {
            if (user_interface_squad_set_map_variant_with_verify((s_user_interface_session_privacy_request *)map_variant))
            {
                m_item_locked[selected_item->get_selection_type()] = locked;
            }
            else
            {
                user_interface_play_sound(_ui_sound_error, -1);
            }
            break;
        }
        g_gui_error_manager.post_error(0x2004e, k_any_controller, false);
        parent_screen_index = -1;
        break;
    }
    case _gui_selected_item_game_variant:
    {
        c_game_variant game_variant;
        if (!((const c_gui_game_variant_selected_item *)selected_item)->get_game_variant(&game_variant))
            break;
        if (network_life_cycle_squad_local_peer_is_leader())
        {
            if (game_engine_variant_is_valid(&game_variant))
            {
                if (user_interface_squad_set_game_variant_with_verify(&game_variant))
                {
                    setup.custom() = last_setup->custom;
                    setup_changed = true;
                    memset(&setup.custom().variant_source, 0, sizeof(setup.custom().variant_source));
                    setup.custom().variant_source.valid = true;
                    game_variant_set_from(&setup.custom().variant, &game_variant);
                    setup.custom().variant_source.location = calls->get_location();
                    calls->get_name(setup.custom().variant_source.name, 256);
                    controller_get((e_controller_index)controller_index)->get_player_identifier(&setup.custom().variant_source.owner);
                    m_item_locked[selected_item->get_selection_type()] = locked;
                }
                else
                {
                    user_interface_play_sound(_ui_sound_error, -1);
                }
                break;
            }
            g_gui_error_manager.post_error(0x2004f, k_any_controller, false);
            parent_screen_index = -1;
            break;
        }
        user_interface_play_sound(_ui_sound_error, -1);
        break;
    }
    case _gui_selected_item_advertisement:
    {
        e_network_session_class session_class = network_squad_session_get_session_class();
        switch (((const c_gui_network_mode_selected_item *)selected_item)->m_choice)
        {
        case _network_mode_choice_xbox_live_advertise_anyone:
            if (gui_pregame_setup_manager_any_online_user() && !online_local_xuid_is_online_enabled())
            {
                g_gui_error_manager.post_error(0x20067, controller_index, false);
                parent_screen_index = -1;
                break;
            }
            change_advertisement_mode(_network_advertise_xbox_live_open, session_class, _network_session_class_xbox_live, parent_screen_index);
            parent_screen_index = -1;
            break;
        case _network_mode_choice_xbox_live_advertise_friends:
            if (gui_pregame_setup_manager_any_online_user() && !online_local_xuid_is_online_enabled())
            {
                g_gui_error_manager.post_error(0x20067, controller_index, false);
                parent_screen_index = -1;
                break;
            }
            change_advertisement_mode(_network_advertise_xbox_live_friends_only, session_class, _network_session_class_xbox_live, parent_screen_index);
            parent_screen_index = -1;
            break;
        case _network_mode_choice_xbox_live_advertise_invite_only:
            if (gui_pregame_setup_manager_any_online_user() && !online_local_xuid_is_online_enabled())
            {
                g_gui_error_manager.post_error(0x20067, controller_index, false);
                parent_screen_index = -1;
                break;
            }
            change_advertisement_mode(_network_advertise_xbox_live_invite_only, session_class, _network_session_class_xbox_live, parent_screen_index);
            parent_screen_index = -1;
            break;
        case _network_mode_choice_system_link_advertise:
            if (get_alpha_is_internal_beta())
            {
                g_gui_error_manager.post_error(0x20001, controller_index, false);
                parent_screen_index = -1;
                break;
            }
            change_advertisement_mode(_network_advertise_system_link, session_class, _network_session_class_system_link, parent_screen_index);
            parent_screen_index = -1;
            break;
        case 5:
            if (get_alpha_is_internal_beta())
            {
                g_gui_error_manager.post_error(0x20001, controller_index, false);
                parent_screen_index = -1;
                break;
            }
            change_advertisement_mode(_network_advertise_offline, session_class, _network_session_class_offline, parent_screen_index);
            parent_screen_index = -1;
            break;
        case _network_mode_choice_system_link_browse:
        {
            if (get_alpha_is_internal_beta())
            {
                g_gui_error_manager.post_error(0x20001, controller_index, false);
                parent_screen_index = -1;
                break;
            }
            void *memory = user_interface_malloc_tracked(sizeof(c_load_game_browser_screen_message), 0, 0);
            if (memory)
            {
                c_load_game_browser_screen_message *message = new (memory) c_load_game_browser_screen_message(0x10334,
                    controller_index, _console_window, 0x1000c, 0, _browser_type_default);
                user_interface_messaging_post(message);
            }
            break;
        }
        }
        break;
    }
    case _gui_selected_item_hopper:
        if (user_interface_matchmaking_set_hopper(((const c_gui_hopper_selected_item *)selected_item)->m_information.id))
        {
            setup_changed = true;
            setup.matchmaking = last_setup->matchmaking;
            user_interface_matchmaking_squad_set_search_preference(0);
            setup.matchmaking.hopper_identifier = ((const c_gui_hopper_selected_item *)selected_item)->m_information.id;
            m_item_locked[selected_item->get_selection_type()] = locked;
        }
        else
        {
            user_interface_play_sound(_ui_sound_error, -1);
        }
        break;
    case _gui_selected_item_film:
    {
        bool film_valid = true;
        setup.theater() = last_setup->theater;
        setup_changed = true;
        if (((const c_gui_saved_film_selected_item *)selected_item)
                ->get_variants(&setup.theater().options, (c_game_variant *)&setup.theater().game_engine_index,
                    (c_map_variant *)&setup.theater().game_variant_index))
        {
            setup.theater().location = calls->get_location();
            controller_get((e_controller_index)controller_index)->get_player_identifier(&setup.theater().owner);
            setup.theater().controller_index = controller_index;
            setup.theater().film_category = ((const c_gui_saved_film_selected_item *)selected_item)->get_saved_film_category();
            setup.theater().campaign_id = selection->m_metadata.campaign_id;
            setup.theater().difficulty = selection->m_metadata.campaign_difficulty;
            setup.theater().map_id = selection->m_metadata.map_id;
            setup.theater().length_seconds = selection->m_metadata.length_seconds;
            memset(setup.theater().name, 0, sizeof(setup.theater().name));
            calls->get_name(setup.theater().name, 256);
            memset(setup.theater().description, 0, sizeof(setup.theater().description));
            wchar_t *description = setup.theater().description;
            ustrnzcpy_inline(description, calls->get_description(), 128);
            m_item_locked[selected_item->get_selection_type()] = locked;
            if (saved_film_can_load(controller_index, setup.theater().name))
            {
                user_interface_squad_set_film(&setup.theater().film_category, network_squad_session_get_session_class() == 2);
                network_squad_session_set_game_options(setup.theater().game_engine_index, setup.theater().game_variant_index, &setup.theater().options);
                if (setup.theater().options.campaign_id == -1)
                {
                    user_interface_squad_set_game_variant_with_verify(&setup.theater().options.game_variant);
                    if (setup.theater().options.map_variant.m_map_id != _map_id_none)
                    {
                        user_interface_squad_set_map_variant_with_verify((s_user_interface_session_privacy_request *)&setup.theater().options.map_variant);
                    }
                    else if (setup.theater().options.map_id != _map_id_none)
                    {
                        c_map_variant map_variant;
                        map_variant.create_default(setup.theater().options.map_id);
                        user_interface_squad_set_map_variant_with_verify((s_user_interface_session_privacy_request *)&map_variant);
                    }
                    else
                    {
                        film_valid = false;
                    }
                }
                else
                {
                    user_interface_squad_set_map((e_campaign_id)setup.theater().options.campaign_id, setup.theater().options.map_id);
                    network_squad_session_set_campaign_difficulty((e_campaign_difficulty_level)setup.theater().options.campaign_difficulty);
                    network_squad_session_set_primary_skulls(setup.theater().options.primary_skulls);
                    network_squad_session_set_secondary_skulls(setup.theater().options.secondary_skulls);
                    network_squad_session_set_campaign_metagame_scoring(setup.theater().options.campaign_metagame_scoring);
                    network_squad_session_set_campaign_insertion_point(setup.theater().options.campaign_insertion_point);
                }
            }
            else
            {
                film_valid = false;
            }
        }
        else
        {
            film_valid = false;
        }
        if (!film_valid)
        {
            g_gui_error_manager.post_error(0x20050, k_any_controller, false);
            parent_screen_index = -1;
        }
        break;
    }
    default:
        // match: 0x4a1f10: unreachable hint omits dead branch check
        __assume(0);
    }
    if (setup_changed)
        global_preferences_set_mode_setup((int *)&setup);
    if (parent_screen_index != -1)
    {
        c_gui_screen_widget *screen = g_window_manager.get_screen_by_screen_index(parent_screen_index);
        if (screen)
        {
            screen->transition_out_with_transition_type(0, _screen_transition_normal);
        }
    }
}

// ODST 0x825562a0: keep the solo session's progression in sync with the controller's campaign save.
static void pregame_setup_refresh_solo_progression(e_controller_index controller)
{
    if (user_interface_squad_get_player_count() != 1 || (unsigned long)controller >= 4 ||
        !saved_game_files_controller_can_persist(controller))
        return;

    const auto *parameters = pregame_setup_get_session_parameters();
    const s_network_session_parameter_map *map = parameters ? parameters->map.get() : 0;
    if (!map)
        return;
    unsigned char progression[0x80];
    memcpy(progression, map->campaign_progression, sizeof(progression));
    game_options options;
    if (saved_game_files_read_game_options_for_player_count(controller, 1, &options) &&
        map->campaign_id == options.campaign_id && map->map_id == options.map_id)
        memcpy(progression, options.odst_campaign_data_1c0, sizeof(progression));

    e_map_id map_id = map->map_id;
    if (map->campaign_id == _campaign_id_pre_game_fallback && map_id == k_campaign_hub_map_id)
    {
        if (pregame_setup_can_resume_hub(controller))
            pregame_setup_set_hub_from_mainmenu(progression);
        else
            map_id = _map_id_pre_game_fallback;
    }
    if (map_id != map->map_id || memcmp(map->campaign_progression, progression, sizeof(progression)))
    {
        const short insertion_point = (short)network_banhammer_find_cheaters_in_current_session();
        pregame_setup_set_coop_map(map->campaign_id, map_id, insertion_point, map->campaign_players, progression, &map->hub_return);
    }
}

enum e_pregame_campaign_setting
{
    _pregame_campaign_setting_scoring,
    _pregame_campaign_setting_primary_skulls,
    _pregame_campaign_setting_secondary_skulls,
};

static void pregame_setup_save_campaign_setting(e_controller_index controller, bool changed,
    e_pregame_campaign_setting setting, long value)
{
    if (!changed)
    {
        user_interface_play_sound(_ui_sound_error, -1);
        return;
    }

    const e_gui_game_mode mode = network_life_cycle_squad_session_get_ui_game_mode();
    s_game_preferences_snapshot snapshot;
    snapshot.type = mode;
    if (mode == _gui_game_mode_campaign)
    {
        pregame_setup_refresh_solo_progression(controller);
        s_pregame_stored_campaign_setup campaign;
        memcpy(&campaign, game_preferences_get_mode_settings()->campaign_settings, sizeof(campaign));
        switch (setting)
        {
        case _pregame_campaign_setting_scoring: campaign.metagame_scoring = (short)value; break;
        case _pregame_campaign_setting_primary_skulls: campaign.primary_skulls = value; break;
        case _pregame_campaign_setting_secondary_skulls: campaign.secondary_skulls = value; break;
        }
        memcpy(snapshot.data, &campaign, sizeof(campaign));
    }
    else if (mode == _gui_game_mode_survival)
    {
        s_survival_setup_data survival = *global_preferences_get_survival_setup();
        switch (setting)
        {
        case _pregame_campaign_setting_scoring: survival.metagame_scoring = value; break;
        case _pregame_campaign_setting_primary_skulls: survival.primary_skulls = value; break;
        case _pregame_campaign_setting_secondary_skulls: survival.secondary_skulls = value; break;
        }
        memcpy(snapshot.data, &survival, sizeof(survival));
    }
    else
        return;
    global_preferences_set_mode_setup(&snapshot.type);
}

void gui_pregame_setup_manager_set_campaign_metagame_scoring(e_controller_index controller, long scoring)
{
    pregame_setup_save_campaign_setting(controller, network_squad_session_set_campaign_metagame_scoring((short)scoring),
        _pregame_campaign_setting_scoring, scoring);
}

void gui_pregame_setup_manager_set_primary_skulls(e_controller_index controller, long skulls)
{
    pregame_setup_save_campaign_setting(controller, network_squad_session_set_primary_skulls(skulls),
        _pregame_campaign_setting_primary_skulls, skulls);
}

void gui_pregame_setup_manager_set_secondary_skulls(e_controller_index controller, long skulls)
{
    pregame_setup_save_campaign_setting(controller, network_squad_session_set_secondary_skulls(skulls),
        _pregame_campaign_setting_secondary_skulls, skulls);
}

c_gui_pregame_setup_manager g_pregame_setup_manager;
