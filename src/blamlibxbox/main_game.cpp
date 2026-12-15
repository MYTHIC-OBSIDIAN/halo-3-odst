// @address 0x59f080 XTLGetLanguage
// blamlibxbox/main_game.obj: from the records 0xd5310 0x198e00 0x199618 0x199b30 0x1b5590 0x1e3358 0x1e3508 0x1e35b0 0x1e38b8 0x1e3a10 0x1e3e38 0x1e3f70 0x1e4018 0x1e40f8 0x1e4188 0x1e4238 0x1e4320 0x1e43f0 0x1e45b0 0x1e4640 0x1e4708 0x1e4770 0x1f06c0 0x580c08
// @flags /TP /O2 /Oc
#include "main/main_game_externs.h"
#include "shell/utility_drive.h"
#include "interface/user_interface_squad_session.h"
#include "effects/effects.h"
#include "tag_files/tag_types.h"
#include "input/input.h"
#include "game/game_types.h"
#include "multithreading/synchronization.h"
#include "game/game_globals_storage.h"
#include "memory/tls_globals.h"
#include "game/game.h"
#include "game/players.h"
#include "objects/objects.h"
#include "simulation/simulation.h"
#include "cache/cache_file_tag_resource_runtime.h"
#include "cache/cache_file_tag_resource_vtable_list.h"
#include "cache/cache_file_globals.h"
#include "cache/xbox_sound_cache.h"
#include "game/game_engine_variant.h"
#include "input/input_xenon.h"
#include "main/game_preferences.h"
#include "main/main.h"
#include "main/main_game.h"
#include "networking/logic/network_life_cycle.h"
#include "text/font_cache.h"
#include "ai/ai.h"
#include "bink/bink_playback.h"
#include "game/game_engine.h"
#include "main/levels.h"
#include "main/levels_globals.h"
#include "game/game_state_accessors.h"
#include "bink/bink_playback_types.h"
#include "main/main_render.h"
#include "networking/logic/network_session_interface.h"
#include "scenario/scenario.h"
#include "main/loading.h"
#include "main/loading_progress.h"
#include "cseries/cseries.h"
#include "game/game_globals.h"
#include "cache/physical_memory_map.h"
#include "memory/physical_memory_map_types.h"
#include "saved_games/game_state.h"
#include "saved_games/campaign_autosave.h"
#include "scenario/scenario_definitions.h"
#include "scenario/scenario_tag.h"
#include "scenario/scenario_bsp_state_out_types.h"
#include "scenario/scenario_bits_state_types.h"
#include "cseries/data_mining_event_types.h"
#include "input/input_abstraction.h"
#include "cseries/language.h"
#include "memory/data_types.h"
#include "input/input_abstraction_types.h"
#include "game/game_options.h"
#include "text/text_group.h"
#include <ppcintrinsics.h>
#include "interface/controller_types.h"
#include "interface/controller_inline.h"
#include "interface/marketplace_consume_assets_task.h"
#include "memory/data.h"
#include "sound/sound_cache_inline.h"
#include <string.h>
#include "shell/shell.h"
#include "main/main_flag_state.h"
#include "math/random_math.h"
#include "cache/geometry_storage.h"
#include "saved_games/game_state_xenon_types.h"
#include "cache/cache_file_tag_resource_runtime_interface.h"
#include "saved_games/game_state_procs.h"
#include "networking/network_memory.h"
#include "interface/user_interface_memory.h"
#include "cseries/async.h"
#include "networking/online/online_files.h"
#include "saved_games/saved_film.h"
#include "game/game_progression.h"
#include "networking/session/network_session_parameter_game_types.h"
#include "tag_files/tag_groups.h"
// @address 0x1ce960 ?create_default@c_map_variant@@QAAXW4e_map_id@@@Z
// @address 0x243980 ?game_engine_variant_validate@@YA_NPAVc_game_variant@@@Z
// @address 0x1f6c58 ?generate_random_seed@@YAKXZ
// @address 0x845a8 ?levels_get_campaign_next_map_id@@YA?AW4e_map_id@@W4e_campaign_id@@W41@@Z
// @address 0x1e45b0 ?main_menu_build_game_options@@YAXPAUgame_options@@@Z
// @address 0x3b0fa0 ?network_squad_session_set_coop_game_options@@YA_NW4e_campaign_id@@W4e_map_id@@PBDFPBX@Z
// @address 0x1def00 ?players_build_persistent_player_options@@YAXPAUgame_options@@@Z
// @address 0x1df158 ?players_store_persistent_campaign_data_on_game_won@@YAXPAUs_campaign_armaments@@@Z
// @address 0x80618 ?simulation_starting_up@@YA_NXZ
// @address 0x8af98 ?is_signed_in_to_live@c_controller_interface@@QBA_NXZ
// @address 0x1cee08 ?map_variant_is_valid@@YA_NPBUs_map_variant_validation@@@Z
// @address 0x1e3f70 ?main_game_internal_pregame_load@@YAXXZ
// @address 0x1e40f8 ?main_game_internal_close_caches@@YAXXZ
// @address 0x1e3e38 ?main_game_unload_and_prepare_for_next_game@@YAXPBUgame_options@@@Z
// @address 0x1e4188 ?main_game_set_map_memory_stage@@YAXJ@Z
// @address 0x1b5590 main_game_sort_heap
// @address 0x74b7a0 ?g_loaded_language_index@@3JA
long g_loaded_language_index = -1;


#include "cache/physical_memory_map.h"


/* The release event builder fills a 24-byte local event. */

#include "game/game_system_types.h"
#include "physics/havok_monitor_storage.h"
#include "game/odst_campaign_maps.h"
extern "C" char *getenv(const char *name); // tmp/probe: the host C library's
extern "C" long atol(const char *text);
extern "C" int port_coop_4p_enabled(void); // port/sdk/xam/xam.c (ODST_COOP_4P)

// Slot 3 of the map memory callbacks has nothing to initialize.
// @address 0x5bec98 ?map_memory_initialize_empty@@YAXW4e_map_memory_configuration@@@Z
void map_memory_initialize_empty(e_map_memory_configuration)
{
}

// @address 0x394f8 k_main_game_map_memory_callbacks
// @rdata 0x820394f8..0x82039538
const main_game_callback k_main_game_map_memory_callbacks[8] =
{
    { game_state_procs_reset_current_handler, game_state_procs_set_mode_handler },
    { network_memory_shared_dispose, network_memory_shared_initialize },
    { user_interface_memory_dispose, user_interface_memory_initialize },
    { async_block_until_content_finished, map_memory_initialize_empty },
    { online_files_memory_dispose, online_files_memory_initialize },
    { bink_playback_cancel_prediction, bink_playback_set_recording_enabled },
    { saved_film_close, saved_film_initialize_history_storage },
    { saved_film_dispose_playback, saved_film_new_playback }
};
// @rdata-end

static __forceinline void main_game_physical_memory_stage_push(void)
{
    long next_stage = g_physical_memory_globals.current_stage + 1;
    g_physical_memory_globals.stages[next_stage] = g_physical_memory_globals.stages[g_physical_memory_globals.current_stage];
    g_physical_memory_globals.current_stage = next_stage;
}


// @address 0x1e4238 ?main_game_configure_map_memory@@YAXPBUgame_options@@@Z

struct s_datum;
struct s_map_variant_validation;
// generate_random_seed stays an out-of-line call here.
// @address 0x1f6c58 ?generate_random_seed@@YAKXZ

static __forceinline const game_options *main_game_options_get()
{
    return &tls_game_globals()->options;
}

// The gpdt definition matg + 0x58c names (ODST 0x823f557c..0x823f55ac), or null.
static __forceinline const s_game_progression_definition *main_game_progression_definition()
{
    if (!global_game_globals || global_game_globals->game_progression_globals.index == NONE)
        return 0;
    return TAG_GET('gpdt', const s_game_progression_definition, global_game_globals->game_progression_globals.index);
}
// @address 0x1e38b8 ?main_game_goto_next_level@@YA_NXZ

static __forceinline void main_game_user_interface_enter_game_shell()
{
    long milliseconds = g_user_interface_globals.milliseconds.peek();
    __lwsync();
    _InterlockedExchange(&g_user_interface_globals.last_input.value, milliseconds);
}

// @address 0x1e4640 ?main_menu_launch@@YAXXZ


bool main_game_load_map(const game_options *)
{
    bool result;
    s_game_globals *tr11;
    tr11 = global_game_globals;
    int tr29;
    tr29 = g_current_language;
    s_game_globals *tr28;
    tr28 = tr11;
    if (tr29 == -1) {
        tr29 = ::get_e_language_from_xbox_language(XTLGetLanguage());
        tr11 = global_game_globals;
        g_current_language = (e_language)tr29;
    }
    result = false;
    int tr10;
    tr10 = g_loaded_language_index;
    if (tr10 != -1) {
        if (tr11 != 0) {
            c_language_pack *pack = &tr11->language_packs[tr10];
            if (pack->string_count != 0) {
                pack->strings = 0;
                pack->data = 0;
                pack->string_count = 0;
            }
        }
        g_loaded_language_index = -1;
    }
    if (tr29 != -1) {
        if ((unsigned char)tr28->language_packs[tr29].load_data() != 0) {
            g_loaded_language_index = tr29;
            result = true;
        }
    } else {
        result = true;
    }
    return result;
}

// ODST: the hub return state (game_options + 0x248) is the map parameter's (+ 0x180), byte for byte.
typedef s_network_session_parameter_map_hub_return main_game_hub_return;
static_assert(sizeof(((game_options *)0)->odst_campaign_data_248) == sizeof(main_game_hub_return), "hub return block");
static_assert(sizeof(((game_options *)0)->odst_campaign_data_1c0) == sizeof(((game_globals_storage *)0)->campaign_progression),
    "campaign progression block");
static_assert(sizeof(((main_game_hub_return *)0)->campaign_players) == sizeof(s_campaign_armaments), "hub armaments");

static __forceinline main_game_hub_return *main_game_options_hub_return(game_options *options)
{
    return reinterpret_cast<main_game_hub_return *>(options->odst_campaign_data_248);
}

static __forceinline const main_game_hub_return *main_game_options_hub_return(const game_options *options)
{
    return reinterpret_cast<const main_game_hub_return *>(options->odst_campaign_data_248);
}

// ODST copies the live campaign progression (game_globals + 0xefdc, 0x80 bytes) into every next game's options
// (+ 0x1c0) before it builds them (0x823075d4, 0x82307700, 0x82307808, 0x82307988).
static __forceinline void main_game_options_store_campaign_progression(game_options *options)
{
    memcpy(options->odst_campaign_data_1c0, tls_game_globals()->campaign_progression, sizeof(options->odst_campaign_data_1c0));
}

// ODST 0x82307648: hand the next campaign game to the squad session with its progression (+ 0x1c0) and hub return
// state (+ 0x248); without a squad session to take them, start it locally.
static void main_game_submit_campaign_options(game_options *options)
{
    if (!network_squad_session_set_coop_game_options(options->campaign_id, options->map_id, options->scenario_path,
            options->campaign_insertion_point, &options->campaign_armaments, options->odst_campaign_data_1c0,
            options->odst_campaign_data_248))
    {
        game_options_validate_variants(options);
        main_game_set_pending_options(options);
    }
}

// ODST 0x82307520. Unlike Halo 3 it carries the live campaign progression, clears the zone set before the session
// call (Halo 3 cleared it only on the local path) and clears the byte at + 0x144, not + 0x143 (Firefight).
bool main_game_goto_next_level(void)
{
    char next_scenario_path[256];
    next_scenario_path[0] = 0;
    ::data_mine_insert_single_player_game_options("level completed");
    const game_options *current = main_game_options_get();
    if (current->campaign_id == _campaign_id_none)
        return false;
    e_map_id next_map_id = levels_get_campaign_next_map_id(current->campaign_id, current->map_id);
    if (next_map_id == _map_id_none)
        return false;
    s_datum next_level;
    if (levels_try_and_get_datum(g_level_globals.map_levels, next_map_id, (s_datum *)&next_level))
        csstrnzcpy(next_scenario_path, next_level.name, sizeof(next_scenario_path));
    if (!next_scenario_path[0])
        return false;
    game_options options;
    (game_options &)options = *current;
    main_game_options_store_campaign_progression(&options);
    options.map_id = next_map_id;
    options.campaign_insertion_point = 0;
    options.initial_zone_set_index = 0;
    csstrnzcpy(options.scenario_path, next_scenario_path, sizeof(options.scenario_path));
    options.odst_campaign_flag_144 = false;
    options.random_seed = generate_random_seed();
    players_build_persistent_player_options(&options);
    players_store_persistent_campaign_data_on_game_won(&options.campaign_armaments);
    main_game_submit_campaign_options(&options);
    return true;
}

// The shared head of the three gpdt transitions: the current options with the live progression, retargeted at
// the map progression entry. Retail returns false without a game globals block or when the entry does not resolve.
static __forceinline bool main_game_build_progression_map_options(long map_progression_index, game_options *options)
{
    if (!tls_game_globals())
        return false;
    (game_options &)*options = *main_game_options_get();
    main_game_options_store_campaign_progression(options);
    if (!game_progression_get_map_scenario(map_progression_index, &options->campaign_id, &options->map_id,
        options->scenario_path, sizeof(options->scenario_path)))
        return false;
#if !defined(_XBOX) || defined(__clang__)
    // PC: an add-on campaign's progression entry (Digsite's, set by the map conversion) names one of its maps by id;
    // the scenario path is where the add-on was found (the levels). An entry naming no map of it ends the game as the
    // campaign's last mission does: back to the lobby.
    if (options->campaign_id == k_digsite_campaign_id) {
        levels_get_map_scenario_path(options->campaign_id, options->map_id, options->scenario_path,
            sizeof(options->scenario_path));
        return options->scenario_path[0] != 0;
    }
#endif
    return true;
}

// ODST 0x823076b0 (level advance type 1, gpdt type Default): go to another campaign map with the current armaments
// and no hub to return to. Retail leaves the initial zone set index as the current game's.
bool main_game_goto_progression_map(long map_progression_index)
{
    game_options options;
    if (!main_game_build_progression_map_options(map_progression_index, &options))
        return false;
    options.campaign_insertion_point = 0;
    options.odst_campaign_flag_144 = false;
    options.random_seed = generate_random_seed();
    players_build_persistent_player_options(&options);
    players_store_persistent_campaign_data_on_game_won(&options.campaign_armaments);
    memset(main_game_options_hub_return(&options), 0, sizeof(main_game_hub_return));
    main_game_submit_campaign_options(&options);
    return true;
}

// ODST 0x823077b8 (level advance type 2, gpdt type ReturnsToHub): leave the hub for a flashback. The flashback
// starts with no armaments; the hub player's armaments are saved in the hub return state together with the hub
// insertion point to come back to: the hub insertion flagged as a return point (mapinfo flag 0x8) whose return map is
// the flashback (0x823078bc..0x823078f8), else 0.
bool main_game_goto_flashback(long map_progression_index)
{
    game_options options;
    if (!main_game_build_progression_map_options(map_progression_index, &options))
        return false;
    options.campaign_insertion_point = 0;
    options.initial_zone_set_index = 0;
    options.odst_campaign_flag_144 = false;
    options.random_seed = generate_random_seed();
    players_build_persistent_player_options(&options);
    memset(&options.campaign_armaments, 0, sizeof(options.campaign_armaments));
    main_game_hub_return *hub_return = main_game_options_hub_return(&options);
    players_store_persistent_campaign_data_on_game_won(reinterpret_cast<s_campaign_armaments *>(hub_return->campaign_players));
    long return_point = NONE;
    levels_insertion_datum hub_insertion;
    if (levels_try_and_get_insertion(main_game_options_get()->map_id, &hub_insertion)) {
        for (long index = 0; index < hub_insertion.insertion_count; index++) {
            if ((hub_insertion.flags[index] & 0x8) && hub_insertion.return_map_ids[index] == options.map_id) {
                return_point = index;
                break;
            }
        }
    }
    hub_return->valid = true;
    hub_return->insertion_point = return_point == NONE ? 0 : return_point;
    main_game_submit_campaign_options(&options);
    return true;
}

// ODST 0x82307938 (level advance type 3, gpdt type IsHub): back to the hub from a flashback. With a saved hub
// return state the hub player gets the saved armaments back and starts at the saved insertion point, in that
// insertion's zone set; without one, insertion 0 with no armaments. The return state is used up either way.
bool main_game_return_to_hub(long map_progression_index)
{
    game_options options;
    if (!main_game_build_progression_map_options(map_progression_index, &options))
        return false;
    options.campaign_insertion_point = 0;
    options.odst_campaign_flag_144 = false;
    options.random_seed = generate_random_seed();
    players_build_persistent_player_options(&options);
    const main_game_hub_return *saved = main_game_options_hub_return(main_game_options_get());
    if (saved->valid) {
        options.campaign_insertion_point = (short)(saved->insertion_point == NONE ? 0 : saved->insertion_point);
        memcpy(&options.campaign_armaments, saved->campaign_players, sizeof(options.campaign_armaments));
        short zone_set_index = 0;
        long insertion_point = options.campaign_insertion_point;
        levels_insertion_datum insertion;
        // Retail compares the zero-extended zone set byte with -1 (0x82307a64), which never matches.
        if (levels_try_and_get_insertion(options.map_id, &insertion) && insertion_point >= 0 &&
            insertion_point < insertion.insertion_count)
        {
            zone_set_index = insertion.zone_sets[insertion_point];
        }
        options.initial_zone_set_index = zone_set_index;
    } else {
        options.initial_zone_set_index = 0;
        memset(&options.campaign_armaments, 0, sizeof(options.campaign_armaments));
    }
    memset(main_game_options_hub_return(&options), 0, sizeof(main_game_hub_return));
    main_game_submit_campaign_options(&options);
    return true;
}

// ODST 0x823f5570.
long game_progression_find_map(long name)
{
    const s_game_progression_definition *definition = main_game_progression_definition();
    if (!definition)
        return NONE;
    const s_game_progression_map *maps = (const s_game_progression_map *)definition->maps.address;
    for (long index = 0; index < definition->maps.count; index++) {
        if (maps[index].name == name)
            return index;
    }
    return NONE;
}

const s_game_progression_map *game_progression_get_map(long index)
{
    const s_game_progression_definition *definition = main_game_progression_definition();
    if (!definition || index < 0 || index >= definition->maps.count)
        return 0;
    return &((const s_game_progression_map *)definition->maps.address)[index];
}

// ODST 0x823f57b0 (retail passes the path as a c_wrapped_array<char> of 0x104).
bool game_progression_get_map_scenario(long index, e_campaign_id *campaign_id, e_map_id *map_id, char *scenario_path,
    long scenario_path_size)
{
    const s_game_progression_map *map = game_progression_get_map(index);
    if (!map)
        return false;
    *campaign_id = (e_campaign_id)map->campaign_id;
    *map_id = (e_map_id)map->map_id;
    strncpy(scenario_path, map->scenario_path, scenario_path_size);
    scenario_path[scenario_path_size - 1] = 0;
    return true;
}

void main_game_internal_pregame_load(void)
{
    main_game_physical_memory_stage_push();
    main_game_physical_memory_stage_push();
    main_game_globals.status = 6;
}

void main_game_set_map_memory_stage(long state)
{
    main_game_physical_memory_stage_push();
    main_game_globals.state = state;
    for (unsigned long index = 0; index < 8; index++) {
        if (k_main_game_map_memory_callbacks[index].initialize) {
            k_main_game_map_memory_callbacks[index].initialize(static_cast<e_map_memory_configuration>(state));
        }
    }
}

void main_game_configure_map_memory(const game_options *options)
{
    long stage = 0;
    if (options)
    {
        long mode = options->game_mode;
        if (mode != 1)
        {
            if (mode != 2)
            {
                if (mode == 3)
                    stage = 1;
            }
            else
            {
                stage = 2;
                if (options->game_playback != 0)
                    stage = 3;
            }
        }
        else
        {
            stage = 4;
            if (options->game_playback != 0)
                stage = 5;
            else if (options->map_id == 0xc3a)
                stage = 6;
        }
    }
    if (main_game_globals.state != stage)
    {
        if (main_game_globals.state > 0)
        {
            for (long index = NUMBEROF(k_main_game_map_memory_callbacks) - 1; index >= 0; index--)
            {
                if (k_main_game_map_memory_callbacks[index].dispose)
                    k_main_game_map_memory_callbacks[index].dispose();
            }
            physical_memory_pop_stage(4);
            main_game_globals.state = 0;
        }
        if (stage > 0)
            main_game_set_map_memory_stage(stage);
    }
}

void main_menu_build_game_options(game_options *options)
{
    game_options_initialize_default(options);
    options->game_mode = 3;
    internal_critical_section_enter(22);
    levels_map_datum map = g_level_globals.default_map;
    internal_critical_section_leave(22);
    csstrnzcpy(options->scenario_path, map.name, sizeof(options->scenario_path));
    // ODST_PROBE_MAP=<campaign map file> (c100, h100, sc100..sc150, l200, l300) launches that ODST level directly
    // instead of the main menu. The level list is not enumerated yet at the first launch.
    if (const char *probe_map = getenv("ODST_PROBE_MAP")) {
        long campaign_map_id = NONE;
        // ODST uses letter-prefixed filenames. The IDs are the levl chunk's
        // map IDs in maps/info/*.mapinfo, available before level enumeration.
        static const struct { const char *name; long id; } odst_campaign_maps[] = {
            { "c100", 4100 }, { "c200", 4200 }, { "h100", 5000 },
            { "l200", 5200 }, { "l300", 5300 }, { "sc100", 6100 },
            { "sc110", 6110 }, { "sc120", 6120 }, { "sc130", 6130 },
            { "sc140", 6140 }, { "sc150", 6150 },
        };
        for (const auto &map : odst_campaign_maps) {
            if (strcmp(probe_map, map.name) == 0) {
                campaign_map_id = map.id;
                break;
            }
        }
        if (campaign_map_id != NONE) {
            options->game_mode = 1;
            options->campaign_id = (e_campaign_id)1;
            options->map_id = (e_map_id)campaign_map_id;
            options->campaign_difficulty = 1;
            options->campaign_insertion_point = 0;
            if (const char *probe_difficulty = getenv("ODST_PROBE_DIFFICULTY")) {
                const long diff = atol(probe_difficulty);
                if (diff >= 0 && diff < 4)
                    options->campaign_difficulty = (short)diff;
            }
            if (const char *probe_p_skulls = getenv("ODST_PROBE_PRIMARY_SKULLS"))
                options->primary_skulls = (long)strtoul(probe_p_skulls, 0, 0);
            if (const char *probe_s_skulls = getenv("ODST_PROBE_SECONDARY_SKULLS"))
                options->secondary_skulls = (long)strtoul(probe_s_skulls, 0, 0);
            if (const char *probe_meta = getenv("ODST_PROBE_METAGAME")) {
                if (atol(probe_meta) != 0) {
                    options->campaign_metagame_scoring = 1;
                    options->campaign_metagame_enabled = true;
                }
            }
            if (const char *probe_film = getenv("ODST_PROBE_RECORD_FILM"))
                options->record_saved_film = atol(probe_film) != 0;
            // ODST_PROBE_INSERTION=<n> (0..3) starts at the level's insertion point n with the insertion's zone set.
            if (const char *probe_insertion = getenv("ODST_PROBE_INSERTION")) {
                const long insertion_point = atol(probe_insertion);
                if (insertion_point >= 0 && insertion_point < 4) {
                    options->campaign_insertion_point = (short)insertion_point;
                    levels_insertion_datum insertion;
                    if (levels_try_and_get_insertion(options->map_id, &insertion) && insertion_point < insertion.insertion_count &&
                        insertion.zone_sets[insertion_point] != 0xff)
                        options->initial_zone_set_index = insertion.zone_sets[insertion_point];
                }
            }
            csnzprintf(options->scenario_path, sizeof(options->scenario_path), "%s%s", "d:\\maps\\", probe_map);
        }
    }
    game_options_setup_default_players(1, options);
    // Match retail Campaign Lobby's user_interface_controller_get_campaign_progress() default (4 = none)
    // instead of memset's 0 (Easy completed).
    if (getenv("ODST_PROBE_MAP") != 0)
        options->players[0].configuration.client.bungienet_user_role = 4;
    // With ODST_PROBE_MAP, ODST_LOCAL_PLAYERS=2..4 adds local players 1..N-1 (split screen), player n on user n and
    // controller n with its own identifier, as each local player who joins the lobby is. Retail's
    // game_options_setup_default_players always makes one player. A campaign takes as many local players as the
    // campaign lobby lets start (LIFE_CYCLE_PRE_GAME_MAXIMUM_CAMPAIGN_LOCAL_PLAYERS): 2, or 4 with ODST_COOP_4P=1.
    const char *local_players = getenv("ODST_LOCAL_PLAYERS");
    if (getenv("ODST_PROBE_MAP") != 0 && local_players != 0) {
        long count = atol(local_players);
        const long maximum_campaign_local_players = port_coop_4p_enabled() ? 4 : 2;
        if (options->game_mode == 1 && count > maximum_campaign_local_players)
            count = maximum_campaign_local_players;
        for (long player_index = 1; player_index < count && player_index < k_number_of_controllers; player_index++) {
            game_player_options *player = &options->players[player_index];
            *player = options->players[0];
            player->user_index = (short)player_index;
            player->controller_index = player_index;
            player->player_identifier.data[0] = (unsigned char)player_index;
            if (options->game_mode == 2)
                player->configuration.host.team = player_index;
        }
    }
}

void main_menu_launch(void)
{
    if (!main_globals.main_menu_disabled) {
        if (simulation_starting_up() && main_game_options_get()->game_mode == 3) {
            main_game_user_interface_enter_game_shell();
        } else {
            game_options options;
            main_menu_build_game_options(&options);
            game_options_validate_variants(&options);
            main_game_set_pending_options(&options);
        }
    }
}

// @address 0x1e4708 main_menu_update_launch_options
extern "C" void main_menu_update_launch_options(void)
{
    game_options options;
    main_menu_build_game_options(&options);
    game_engine_variant_validate(&options.game_variant);
    if (!map_variant_is_valid((const s_map_variant_validation *)&options.map_variant))
        options.map_variant.create_default((e_map_id)options.map_variant.map_id);
    main_game_set_pending_options(&options);
}

// @address 0x1e4770 ?data_mine_insert_single_player_game_options@@YAXPBD@Z
void data_mine_insert_single_player_game_options(char const * value)
{
  if (game_in_progress() && tls_game_globals()->options.game_mode == 1 && tls_game_globals()->options.local_machine_exists) {
    c_datamine event(0, value, 2, "main", "game");
  }
}

// @address 0x580c08 ?start@c_marketplace_consume_assets_task@@UAAKPAX@Z
unsigned long c_marketplace_consume_assets_task::start(void *overlapped)
{
    unsigned long result = 0x80004005;
    if (controller_get(controller_index)->is_signed_in_to_live())
        result = main_game_submit_live_request(controller_index, 0x3e9, &offer_id, 1, &this->result, overlapped);
    return result;
}


// std::sort_heap over 24-byte elements
static __forceinline void main_game_pop_heap(s_cache_file_tag_resource_relocation *first,
    s_cache_file_tag_resource_relocation *last, s_cache_file_tag_resource_sort_predicate predicate)
{
    if (1 < last - first)
    {
        s_cache_file_tag_resource_relocation value = *(last - 1);
        *(last - 1) = *first;
        cache_file_tag_resource_sort_adjust_heap(first, 0, (last - 1) - first, value, predicate);
    }
}
extern "C" void main_game_sort_heap(s_cache_file_tag_resource_relocation *first,
    s_cache_file_tag_resource_relocation *last, s_cache_file_tag_resource_sort_predicate predicate)
{
    for (; 1 < last - first; --last)
        main_game_pop_heap(first, last, predicate);
}

// @address 0xd5310 main_game_dispose_from_old_structure_bsp
extern "C" void main_game_dispose_from_old_structure_bsp(int flags)
{
    game_globals_storage *game_globals = tls_game_globals();
    for (long index = 0; index < 16; index++)
    {
        if ((flags & (1u << index)) != 0)
        {
            for (long word = 0; word < 8; word++)
                game_globals->cluster_pvs[index][word] = 0;
        }
    }
    for (long index = 0; index < 16; index++)
    {
        if ((flags & (1u << index)) != 0)
        {
            for (long word = 0; word < 8; word++)
                game_globals->cluster_pvs_local[index][word] = 0;
        }
    }
    for (long index = 0; index < 16; index++)
    {
        if ((flags & (1u << index)) != 0)
        {
            for (long word = 0; word < 8; word++)
                game_globals->cluster_activation[index][word] = 0;
        }
    }
    g_havok_monitor_globals.lock_count_4c++;
    for (long system_index = NUMBEROF(g_game_systems) - 1; system_index >= 0; system_index--)
    {
        if (g_game_systems[system_index].dispose_from_old_structure_bsp_proc)
            g_game_systems[system_index].dispose_from_old_structure_bsp_proc(flags);
    }
    ::objects_purge_deleted_objects();
    g_havok_monitor_globals.lock_count_4c--;
    tls_game_globals()->active_structure_bsp_mask = 0;
}

// @address 0x198e00 main_game_reset_scenario_globals
extern "C" void main_game_reset_scenario_globals(void)
{
    cache_file_tag_resource_reset_active_state();
    scenario_tags_unload();
    global_scenario_index = -1;
    global_scenario = 0;
    global_game_globals = 0;
    global_zone_set_index = -1;
    g_active_structure_bsp_mask = 0;
}

// match: 0x199618: keeps the 256-byte map_file_name memcpy an out-of-line call
#pragma function(memcpy)

// @address 0x1e3508 main_game_set_pending_options
extern "C" void main_game_set_pending_options(const game_options *options)
{
    if (options != 0)
        memcpy(&main_game_globals.options, options, sizeof(main_game_globals.options));
    main_game_globals.game_change_in_progress = 1;
    main_game_globals.game_unload_pending = (options == 0);
    main_game_globals.game_change_time = GetTickCount();
    if (options == 0) {
        if (!network_life_cycle_globals_get()->initialized) network_life_cycle_end();
        else if (network_life_cycle_globals_get()->manager.m_current_state == 0) network_life_cycle_end();
        else user_interface_leave_squad(0);
    }
}

// @address 0x199618 main_game_reset_zone_state_for_unload
extern "C" void main_game_reset_zone_state_for_unload(void)
{
    c_cache_file_tag_resource_runtime_manager *manager = g_geometry_globals.manager;
    manager->m_locked = true;
    if (manager->m_game_mode == 3) {
        manager->m_first_cursor = manager->m_zone_names.m_first;
    } else {
        manager->m_second_cursor.m_value = -1;
        long index = xenon_game_state_globals.active_file_index;
        bool valid = true;
        if (index < 0 || index >= 15)
            valid = false;
        if (valid)
            memcpy(manager->m_second_cursor.m_name.get_buffer(), xenon_game_state_globals.files[index].header.source_path,
                sizeof(manager->m_second_cursor.m_name));
    }
    game_globals_storage *game = tls_game_globals();
    s_scenario_bits_state state;
    state.previous[0] = game->active_designer_zone_mask;
    state.previous[1] = game->active_cinematic_zone_mask;
    state.current[0] = 0;
    state.current[1] = 0;
    scenario_apply_zone_set_change(-1, game->active_structure_bsp_mask, 0, 0, &state, 0, true);
    cache_file_tag_resource_reset_active_state();
}


struct tag_header;
// @address 0x3bbb0 ??_7s_cache_file_tag_resource_handler_table_resolver@@6B@

// @address 0x1e4018 main_game_initialize_map_resources
extern "C" bool main_game_initialize_map_resources(const game_options *options)
{
    bool success = true;
    success &= main_game_load_map(options);
    s_data_array *sounds = g_sound_cache_globals.sounds;
    sounds->valid = true;
    data_delete_all(sounds);
    s_cache_file_tags_header *header = g_cache_file_globals.tags_header;
    long game_mode = options->game_mode;
    long zone_tag_index = -1;
    for (long i = 0; i < header->global_tag_count; i++)
    {
        if (header->global_tags[i].group == 'zone')
            zone_tag_index = header->global_tags[i].index;
    }
    if (zone_tag_index != -1)
    {
        c_wrapped_array<const s_cache_file_tag_resource_vtable *> resources(g_cache_file_tag_resource_vtable_list, g_cache_file_tag_resource_vtable_count);
        s_cache_file_tag_resource_handler_table_resolver resolver;
        g_geometry_globals.manager->initialize_for_new_map((tag_header *)header, game_mode, zone_tag_index,
            resources, &resolver);
    }
    return success;
}
static __forceinline void main_game_dispose_language_pack(void)
{
    long language = g_loaded_language_index;
    if (language != -1)
    {
        s_game_globals *globals = global_game_globals;
        if (globals)
        {
            c_language_pack *pack = &globals->language_packs[language];
            if (pack->string_count)
            {
                pack->strings = 0;
                pack->data = 0;
                pack->string_count = 0;
            }
        }
        g_loaded_language_index = -1;
    }
}

void main_game_internal_close_caches(void)
{
    cache_file_tag_resource_runtime_manager_dispose_from_old_map(g_geometry_globals.manager);
    sound_cache_flush_all_sound_guaranteed();
    g_sound_cache_globals.sounds->valid = false;
    main_game_dispose_language_pack();
}


void main_game_unload_and_prepare_for_next_game(const game_options *options)
{
    unsigned long lock = ((int)::_internal_halt_render_thread_and_lock_resources("..\\main\\main_game.cpp", 970));
    if (game_in_progress())
    {
        game_record_firefight_results();
        ::data_mine_insert_single_player_game_options("game finish");
        game_engine_game_ending();
        simulation_stop();
        main_game_reset_zone_state_for_unload();
        ::game_dispose_from_old_map();
    }
    switch (main_game_globals.status)
    {
    case 0:
        break;
    case 2:
    case 5:
        main_game_internal_close_caches();
        main_game_globals.status = 4;
        csstrnzcpy(main_game_globals.scenario_path, "", sizeof(main_game_globals.scenario_path));
        main_game_reset_scenario_globals();
        physical_memory_pop_stage(5);
        main_game_globals.status = 0;
        break;
    case 6:
        physical_memory_pop_stage(5);
        physical_memory_pop_stage(4);
        main_game_globals.status = 0;
        break;
    default:
        // match: 0x3cfd4: unreachable hint omits dead branch check
        __assume(0);
    }
    main_game_configure_map_memory(options);
    unlock_resources_and_resume_render_thread(lock);
}

template<typename T> static __forceinline const T &main_game_max(const T &a, const T &b) { return a > b ? a : b; }
template<typename T> static __forceinline const T &main_game_min(const T &a, const T &b) { return a < b ? a : b; }
static __forceinline bool main_game_is_playback()
{
    bool result = false;
    if (tls_game_globals()->options.game_simulation == 4)
        result = true;
    return result;
}
static __forceinline void main_game_create_ai(e_game_create_mode mode)
{
    int lock = ::tag_resources_lock_game();
    long game_mode = tls_game_globals()->options.game_mode;
    if (!main_game_is_playback() && (game_mode == 1 || game_mode == 2))
        ai_create_initial_squads();
    ::tag_resources_unlock_game((*(long *)(&lock)));
}

// @address 0x1e43f0 ?main_game_start@@YA_NPBUgame_options@@@Z
bool main_game_start(const game_options *options)
{
    long zone_set_index = main_game_min(
        main_game_max(options->initial_zone_set_index, (short)0), (short)(global_scenario->zone_sets.count - 1));
    unsigned long lock = ((int)::_internal_halt_render_thread_and_lock_resources("..\\main\\main_game.cpp", 1832));
    bool success = false;
    game_initialize_for_new_map(options);
    s_scenario_bits_state state;
    state.previous[0] = 0;
    state.previous[1] = 0;
    state.current[0] = 0;
    state.current[1] = 0;
    scenario_apply_zone_set_change(zone_set_index, 0, 0, 0, &state, 0, true);
    game_create_objects(_game_create_mode_lock);
    game_create_players();
    bool zone_set_switched = false;
    if (scenario_switch_zone_set(zone_set_index, true))
        zone_set_switched = true;
    if (zone_set_switched)
    {
        game_start(_game_create_mode_lock);
        main_game_create_ai(_game_create_mode_lock);
        success = true;
    }
    if (success)
    {
        if (tls_game_globals()->options.game_mode != 3)
        {
            c_datamine event(0, "game start", 1, "main");
        }
    }
    else
    {
        ::game_dispose_from_old_map();
    }
    unlock_resources_and_resume_render_thread(lock);
    return success;
}

// @address 0x1f06c0 main_game_initialize_loading_progress
extern "C" void main_game_initialize_loading_progress(const char *scenario_path)
{
    struct main_game_loading_map_sizes
    {
        const char *scenario;
        unsigned long sizes[3];
    };
    g_loading_progress.scenario_path = scenario_path;
    g_loading_progress.visible = true;
    g_loading_progress.stage = -1;
    memset(g_loading_progress.maximum, 0, sizeof(g_loading_progress.maximum));
    memset(g_loading_progress.current, 0, sizeof(g_loading_progress.current));
    g_loading_progress.progress = 0.0f;
    if (scenario_path)
    {
        main_game_loading_map_sizes map_sizes[] = {
            { "005_intro", { 0xec0000, 0x150bd22, 0x3346ef4 } },
            { "010_jungle", { 0x2650000, 0xefce00, 0x418db6d } },
            { "020_base", { 0x2c60000, 0x1e28023, 0x46da671 } },
            { "030_outskirts", { 0x2d30000, 0x119dbe1, 0x25e8f9b } },
            { "040_voi", { 0x3130000, 0x13e45b2, 0x2dcfd50 } },
            { "050_floodvoi", { 0x2e50000, 0x14d678c, 0x2f78539 } },
            { "070_waste", { 0x3430000, 0x19941a3, 0x33c655c } },
            { "100_citadel", { 0x3490000, 0x17d2ac3, 0x1c8117a } },
            { "110_hc", { 0x21c0000, 0x12c183f, 0x22da39b } },
            { "120_halo", { 0x2eb0000, 0x19e8c40, 0x3c77b7f } },
            { "130_epilogue", { 0xe60000, 0x127c005, 0x29ec507 } }
        };
        for (unsigned long i = 0; i < sizeof(map_sizes) / sizeof(map_sizes[0]); ++i)
        {
            main_game_loading_map_sizes *map = &map_sizes[i];
            if (strstr(scenario_path, map->scenario))
            {
                g_loading_progress.maximum[1] = (float)map->sizes[0];
                g_loading_progress.current[1] = (float)map->sizes[0];
                g_loading_progress.maximum[2] = (float)map->sizes[g_utility_drive_mounted + 1];
                g_loading_progress.current[2] = (float)map->sizes[g_utility_drive_mounted + 1];
                break;
            }
        }
    }
}

// @address 0x119a3f4 g_main_game_load_panic_in_progress
char g_main_game_load_panic_in_progress;
// @address 0x1e4320 ?main_game_load_panic@@YAXXZ
void main_game_load_panic()
{
    bool main_menu_loaded = false;
    unsigned long resume_token = ((int)::_internal_halt_render_thread_and_lock_resources("..\\main\\main_game.cpp", 0x5e1));
    g_object_message_queue->clear();
    main_render_purge_effect_messages(0);
    g_decal_message_queue->clear();
    main_game_unload_and_prepare_for_next_game(0);
    if ((unsigned char)g_main_game_load_panic_in_progress == 0)
    {
        game_options options;
        g_main_game_load_panic_in_progress = 1;
        main_menu_build_game_options(&options);
        main_game_change_immediate(&options);
        main_menu_loaded = true;
        g_main_game_load_panic_in_progress = 0;
    }
    if (!main_menu_loaded)
    {
        main_game_internal_pregame_load();
        main_globals.main_menu_disabled = 1;
        main_halt_and_display_errors();
    }
    unlock_resources_and_resume_render_thread(resume_token);
}


// ODST 0x82306fd4..0x82307010. Flagged campaign maps restart at insertion zero
// unless the progression entry is the hub, which keeps its return insertion.
static void main_game_set_restart_insertion(game_options *options)
{
    const s_game_progression_definition *definition = main_game_progression_definition();
    if (!definition || global_scenario_index == NONE || !global_scenario)
        return;
    const s_game_progression_map *maps = (const s_game_progression_map *)definition->maps.address;
    for (long index = 0; index < definition->maps.count; ++index)
    {
        const s_game_progression_map &map = maps[index];
        if (map.map_id == global_scenario->map_id && map.campaign_id == global_scenario->campaign_id)
        {
            if ((map.flags & 1) && map.type != _game_progression_map_is_hub)
                options->campaign_insertion_point = 0;
            break;
        }
    }
}

// @address 0x1e3358 ?main_game_reset_map@@YAX_N@Z
void main_game_reset_map(bool reset_random_seed)
{
    unsigned long resume_token = _internal_halt_render_thread_and_lock_resources("..\\main\\main_game.cpp", 250);
    game_options options;
    main_game_globals.reset_in_progress = true;
    game_record_firefight_results();
    simulation_stop();
    players_detach_from_map();
    data_mine_insert_single_player_game_options("map reset");
    memcpy(&options, &tls_game_globals()->options, sizeof(game_options));
    const bool survival = game_is_map_active() && options.game_mode == 1 && options.survival_mode_enabled;
    if (!survival)
        main_game_set_restart_insertion(&options);
    if (options.game_mode == 1 && !options.survival_mode_enabled && !options.game_playback && !game_is_predicted()
        && network_squad_session_get_peer_count() <= 1)
    {
        game_state_delete_campaign_session_autosave(&options);
    }
    if (reset_random_seed)
        options.random_seed = generate_random_seed();
    game_globals_storage *game_globals = tls_game_globals();
    long zone_set_index = options.initial_zone_set_index;
    unsigned long old_structure_bsp_mask = game_globals->active_structure_bsp_mask;
    unsigned long zone_set_bsp_mask;
    if (zone_set_index != -1)
        zone_set_bsp_mask = ((s_scenario_zone_set *)global_scenario->zone_sets.address)[zone_set_index].bsp_active_mask;
    else
        zone_set_bsp_mask = 0;
    unsigned long active_designer_zone_mask = game_globals->active_designer_zone_mask;
    unsigned long active_cinematic_zone_mask = game_globals->active_cinematic_zone_mask;
    s_scenario_bits_state state;
    state.previous[0] = active_designer_zone_mask;
    state.previous[1] = active_cinematic_zone_mask;
    if (zone_set_index != -1)
        state.current[0] = ((s_scenario_zone_set *)global_scenario->zone_sets.address)[zone_set_index].designer_zone_required_mask;
    else
        state.current[0] = 0;
    state.current[1] = 0;
    scenario_apply_zone_set_change(zone_set_index, old_structure_bsp_mask, zone_set_bsp_mask, 0, &state, 0, true);
    long lock = tag_resources_lock_game();
    main_game_dispose_from_old_structure_bsp(g_active_structure_bsp_mask);
    tag_resources_unlock_game(lock);
    game_dispose_from_old_map();
    memset(input_globals.gamepads, 0, sizeof(input_globals.gamepads));
    g_object_message_queue->clear();
    main_render_purge_effect_messages(0);
    g_decal_message_queue->clear();
    bool started = main_game_start(&options);
    main_game_globals.reset_in_progress = false;
    if (!started)
        main_game_load_panic();
    unlock_resources_and_resume_render_thread(resume_token);
}

// @address 0x119a3f0 g_main_game_previous_game_mode
long g_main_game_previous_game_mode;

// @address 0x1e3a10 main_game_load_scenario
extern "C" unsigned char main_game_load_scenario(game_options *options)
{
    bool result = false;
    long phase = 0;
    char *path = options->scenario_path;
    long load_status = loading_get_map_load_state(-1, path);
    if (load_status == 0 || load_status == 1) {
        main_game_unload_and_prepare_for_next_game(0);
        main_game_set_map_memory_stage(1);
        main_game_physical_memory_stage_push();
        main_game_globals.status = 6;
    }
    if (main_kick_startup_masking_sequence(1) != 0) {
        bool playing_bink = bink_globals.active != 0 && bink_globals.enabled != 0;
        if (!playing_bink) {
            if (g_main_game_previous_game_mode == 1 && options->game_mode == 1)
                main_game_initialize_loading_progress(path);
            g_main_game_previous_game_mode = options->game_mode;
        }
    }
    else {
        if (g_main_game_previous_game_mode == 1 && options->game_mode == 1)
            main_game_initialize_loading_progress(path);
        g_main_game_previous_game_mode = options->game_mode;
    }
    if (cache_files_windows_is_external_map_path(path) != 0)
        content_catalogue_make_ready_for_path(path, true);
    if ((unsigned long)load_status >= 2) {
        if ((unsigned long)load_status == 3)
            phase = 1;
    }
    else {
        phase = loading_load_map_with_progress(-1, path, 2);
        if (load_status == 0 || load_status == 1) {
            physical_memory_pop_stage(5);
            main_game_globals.status = 0;
            main_game_unload_and_prepare_for_next_game(options);
        }
    }
    if ((unsigned char)phase != 0) {
        main_game_physical_memory_stage_push();
        main_game_globals.status = 1;
        if (scenario_tags_try_and_load(options->campaign_id, options->map_id, path) != 0) {
            unsigned long populate = main_game_initialize_map_resources(options);
            main_game_globals.status = 2;
            csstrnzcpy(main_game_globals.scenario_path, path, sizeof(main_game_globals.scenario_path));
            if ((populate & 1) != 0) {
                long zone_set_index = options->initial_zone_set_index;
                bool advance = true;
                scenario *scenario_definition = global_scenario;
                if (zone_set_index >= 0 && zone_set_index < scenario_definition->zone_sets.count) {
                    scenario_bsp_state_out out_state;
                    scenario_get_bsp_state(&out_state);
                    s_scenario_zone_set *entries = (s_scenario_zone_set *)scenario_definition->zone_sets.address;
                    s_scenario_zone_set *entry = &entries[zone_set_index];
                    out_state.required_structure_bsp_mask |= entry->bsp_active_mask;
                    out_state.required_cinematic_zone_mask |= entry->cinematic_zones;
                    out_state.required_designer_zone_mask |= entry->designer_zone_required_mask;
                    long zone_data = scenario_zone_set_get_data();
                    cache_file_tag_resource_set_active_state(g_geometry_globals.manager, global_scenario_index, zone_data, &out_state);
                    advance = scenario_commit_zone_resources(1);
                }
                if (advance != 0)
                    result = true;
                else
                    main_game_globals.status = 3;
            }
            else
                main_game_globals.status = 3;
        }
        if (!result) {
            if (main_game_globals.status == 3) {
                main_game_internal_close_caches();
                main_game_reset_scenario_globals();
            }
            physical_memory_pop_stage(5);
            main_game_globals.status = 0;
        }
    }
    if (!result)
        main_halt_and_display_errors();
    input_abstraction_globals.last_update_milliseconds = GetTickCount();
    input_update();
    bink_globals.ready = 1;
    if (bink_playback_is_playing()) {
        do {
            input_update();
            main_update_idle_tasks();
            cache_files_windows_idle();
        } while (bink_playback_is_playing());
    }
    if (g_loading_progress.visible) {
        g_loading_progress.stage = -1;
        memset(g_loading_progress.current, 0, sizeof(g_loading_progress.current));
        g_loading_progress.progress = 1.0f;
        if (g_main_render_loading_globals.initialized && render_is_loading_complete(1) == 0) {
            do {
                main_update_idle_tasks();
            } while (render_is_loading_complete(1) == 0);
        }
        g_loading_progress.visible = false;
        g_loading_progress.scenario_path = 0;
    }
    return result;
}

struct s_effect_message;
// The effect-message flush callback is intentionally empty.


static __forceinline void main_game_effects_flush_messages()
{
    ((t_message_queue<s_effect_message, 512> *)g_effect_message_queue)->process_messages(
        (void (*)(s_effect_message *, long))effects_dispose_from_old_structure_bsp, 0);
}

// @address 0x1e35b0 ?main_game_change_immediate@@YA_NPBUgame_options@@@Z
bool main_game_change_immediate(const game_options *options)
{
    bool success = false;
    // The shared halt signals the render thread before acquiring the map's regions and device.
    const unsigned long lock = ::_internal_halt_render_thread_and_lock_resources("..\\main\\main_game.cpp", 526);
    g_object_message_queue->clear();
    main_render_purge_effect_messages(0);
    g_decal_message_queue->clear();
    main_game_effects_flush_messages();
    main_game_unload_and_prepare_for_next_game(options);
    main_game_effects_flush_messages();
    main_reset_global_requests(0);
    main_game_effects_flush_messages();
    main_set_status_value("map", 0);
    if (!options)
    {
        main_game_internal_pregame_load();
        success = true;
    }
    else
    {
        memset(input_globals.gamepads, 0, sizeof(input_globals.gamepads));
        main_set_status_value("map", "loading %s", options->scenario_path);
        main_game_effects_flush_messages();
        if (main_game_load_scenario((game_options *)options) && (main_game_effects_flush_messages(), main_game_start(options)))
            {
                main_set_status_value("map", "loaded %s", options->scenario_path);
                long minor_version = -1;
                if (global_scenario)
                    minor_version = g_cache_file_globals.header.minor_version;
                main_set_status_value("minor_version", "%i", minor_version);
                c_datamine event(0, "map loaded", 2, "main", "game");
                global_preferences_flush();
                if (options->game_mode == 1)
                {
                    data_mine_insert_single_player_game_options("game start");
                    if (options->game_mode == 1 && options->map_id != -1)
                        user_interface_set_last_campaign_level(options->campaign_id, options->map_id);
                    if (!options->game_playback)
                    {
                        // PC local co-op also has checkpoint saves. Multi-machine sessions write the
                        // profile snapshot but share their game state through simulation.
                        if (!game_is_predicted() && network_squad_session_get_peer_count() <= 1)
                        {
                            long controller_index = g_user_interface_globals.active_controller.peek();
                            if (controller_index != -1)
                            {
                                if (!options->survival_mode_enabled)
                                    game_state_try_and_load_from_persistent_storage((e_controller_index)controller_index);
                                __lwsync();
                                _InterlockedExchange(&g_user_interface_globals.active_controller.value, -1);
                            }
                        }
                        game_update_campaign_map_entry_profiles(tls_game_globals()->options);
                    }
                }
                else if (options->game_mode == 3)
                {
                    if (!main_startup_sequence())
                        main_game_user_interface_enter_game_shell();
                    XNotifyDelayUI(0);
                }
                success = true;
            }
            else
        {
            main_set_status_value("map", "load-failed %s", options->scenario_path);
            main_game_load_panic();
        }
    }
    // The shared resume signals after releasing the regions and restoring the render state.
    unlock_resources_and_resume_render_thread(lock);
    return success;
}

// @address 0x19a840 ??0game_options@@QAA@XZ
s_main_game_globals main_game_globals;


// @address 0x948f78 main_globals
// @address 0x74b910 g_havok_monitor_globals
// @address 0x11df878 g_object_message_queue
// @address 0x8a1ead g_utility_drive_mounted
// @address 0x81ac8 cache_files_windows_idle
// @address 0x59ff68 main_game_submit_live_request
