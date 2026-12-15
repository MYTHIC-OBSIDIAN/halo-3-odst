#ifndef INTERFACE_GUI_PREGAME_SETUP_MANAGER_H
#define INTERFACE_GUI_PREGAME_SETUP_MANAGER_H

// Functions defined in src/interfacelibxbox/gui_pregame_setup_manager.cpp that other units call.

struct s_gui_game_setup_storage;
class c_gui_pregame_setup_manager;
enum e_controller_index;
struct s_saved_film_description;

extern c_gui_pregame_setup_manager g_pregame_setup_manager;

void global_preferences_set_last_game_setup(const s_gui_game_setup_storage *last_game_setup);
extern "C" bool gui_pregame_setup_manager_get_film_map_title(void *context, wchar_t *output, long capacity);
extern "C" bool gui_pregame_setup_manager_initialize_squad_for_mode(long game_mode);

// PC: the Digsite lobby, the campaign lobby holding the Digsite missions (odst_campaign_maps.h), opened from the Switch
// Lobby's DIGSITE row. Choosing it marks the squad's campaign setup as Digsite's until another mode (or Campaign) is
// chosen; the campaign lobby then lists, shows and starts Digsite's missions.
extern "C" bool gui_pregame_setup_manager_initialize_squad_for_digsite(void);
extern "C" bool gui_digsite_lobby_requested(void);   // the squad's campaign setup is Digsite's
extern "C" bool gui_digsite_lobby_active(void);      // the Digsite lobby: requested, and the squad on a Digsite mission
extern "C" bool gui_digsite_session_stale(void);     // a campaign squad on a Digsite mission, not in the Digsite lobby
extern "C" bool gui_digsite_campaign_available(void); // the Digsite add-on's campaign has been loaded
extern "C" bool gui_digsite_session_map_missing(void); // the squad's Digsite mission has no .map file yet

enum e_pregame_saved_film_type
{
    _pregame_saved_film_none = 0,
    _pregame_saved_film_survival = 6,
    _pregame_saved_film_invalid = 7,
};

bool gui_pregame_setup_manager_film_is_invalid(const s_saved_film_description &film);
void gui_pregame_setup_manager_sync_coop_campaign(e_controller_index controller, long player_count);
void gui_pregame_setup_manager_set_campaign_metagame_scoring(e_controller_index controller, long scoring);
void gui_pregame_setup_manager_set_primary_skulls(e_controller_index controller, long skulls);
void gui_pregame_setup_manager_set_secondary_skulls(e_controller_index controller, long skulls);

// ODST Firefight (ui game mode 5): arena unlocks and the default arena (retail 0x8253bb88, 0x825a7ee8, 0x825a7f90,
// 0x825a7d30, 0x8257f2a8).
class c_player_profile_interface;
extern "C" bool gui_survival_insertion_unlocked(const c_player_profile_interface *profile, long map_index, unsigned char flags);
extern "C" bool gui_survival_insertion_available(long campaign_id, long map_id, short insertion_point);
extern "C" bool gui_survival_get_default_insertion(long campaign_id, long *map_id, short *insertion_point);
extern "C" unsigned long gui_survival_found_secondary_skulls(void);
extern "C" void gui_pregame_setup_manager_survival_validate_squad_setup(void);

#endif // INTERFACE_GUI_PREGAME_SETUP_MANAGER_H
