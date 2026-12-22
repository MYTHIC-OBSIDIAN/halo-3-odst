// blamlibxbox/campaign_metagame.obj: from the records 0x118e90 0x1194c0 0x217650 0x217698 0x2176b0 0x217740 0x217770 0x217890 0x2179d8 0x217ad0 0x217bd0 0x217e10 0x217e98 0x217ee8 0x218020 0x2180e8 0x2187f0 0x218940 0x218a58 0x218b28 0x218bb0 0x218ce8 0x218da8 0x218f58 0x219140 0x219228 0x219288 0x2192b0 0x219360 0x219420 0x2195d8 0x2c8540 0x2c85d0 0x2c8640 0x2c86b0 0x4d8e00 0x4d8f08 0x4d8fb0 0x4d90b8 0x4d9118 0x4d9188 0x4d9270 0x4d92c8 0x4d9350 0x4d93d8 0x707f80 0x70bae0
// @flags /TP /O2
#include "game/campaign_metagame_globals.h"
#include "game/odst_tls_globals.h"
#include "game/odst_arg_device.h"
#include "math/real_math_functions.h"
#include "devices/devices.h"
#include "hs/hs.h"
#include "game/player_training_globals_types.h"
#include "game/player_training_tls.h"
#include "sound/game_sound.h"
#include "cseries/language.h"
#include "text/string_list_strings.h"
#include "interface/chud/chud_user_data_types.h"
#include "memory/tls_data_arrays.h"
#include "game/game_achievements_types.h"
#include "memory/data_types.h"
#include "interface/c_player_profile.h"
#include "interface/controller_types.h"
#include "interface/controller_inline.h"
#include "shell/shell.h"
#include "game/game_types.h"
#include "memory/static_arrays.h"
#include "units/unit_seat_flags.h"
// @address 0x1194c0 ?allocate@?$t_restricted_allocation_manager@$02$0A@$0A@$1?__tls_set_g_campaing_metagame_allocator@@YAXPAX@Z@@UAAPAXIPBD@Z
// @address 0x219360 ?reserve_memory@?$t_restricted_allocation_manager@$02$0A@$0A@$1?__tls_set_g_campaing_metagame_allocator@@YAXPAX@Z@@QAAPAXPBD0IJ@Z
// @address 0x217770 campaign_metagame_update_object_score
// @address 0x217ad0 campaign_metagame_set_profile_progress_bit
// @address 0x217890 campaign_metagame_set_profile_bit_and_grant_achievement
// @address 0x73e758 ?hs_function_table@@3PAPBUhs_function_definition@@A
// @address 0x807a0 ?game_is_cooperative@@YA_NXZ
// @address 0x1b7030 ?in_use@c_controller_interface@@QBA_NXZ
// @address 0x47e4f8 ?dirty_or@c_player_profile_interface@@AAAX_N@Z
// @address 0x187710 ?print@?$c_static_wchar_string@$0BAA@@@QAAPB_WPB_WZZ
// @address 0x217640 ?__tls_set_g_player_control_globals_allocator@@YAXPAX@Z
// @address 0x24dac0 ?hs_arguments_evaluate@@YAPAJJFPBF_N@Z
// @address 0xab8a0 ?hs_return@@YAXJJ@Z
#include <string.h>
#include <math.h>
#include <stdlib.h>
#include "game/game_time_types.h"
#include "game/game_time_access.h"
#include "interface/user_interface_messages.h"
#include "game/game.h"
#include "interface/gui_screens/scoreboard/gui_screen_scoreboard.h"
#include "interface/user_interface_memory.h"
#include "objects/damage_reporting.h"
#include "objects/objects.h"
#include "text/unicode.h"
#include "units/units.h"
#include "game/player_control.h"
#include "game/player_control_constants.h"
#include "hs/hs_runtime.h"
#include "cache/restricted_memory_regions.h"
#include "game/game_time.h"
#include "interface/chud/chud_messaging.h"
#include "tag_files/tag_types.h"
#include "ai/ai_information_data.h"
#include "main/levels.h"
#include "main/levels_globals.h"
#include "game/game_progression.h"
#include "game/campaign_metagame.h"
#include "saved_games/saved_film.h"
#include "interface/gui_screens/carnage_report/gui_screen_carnage_report.h"
#include "memory/data.h"
#include "memory/datum_index.h"
#include "game/game_globals_storage.h"
#include "game/game_engine_event_data.h"
#include "game/game_engine_simulation.h"
#include "game/game_engine_multiplayer_sounds.h"
#include "game/players.h"
#include "objects/object_header.h"
#include "tag_files/tag_groups.h"
#include "game/game_allegiance.h"
#include "game/player_types.h"
#include "memory/data_types.h"
#include "memory/data_types.h"
#include "game/player_types.h"
#include "memory/data_types.h"
#include "memory/data_types.h"
#include "cache/cache_files.h"
#include "game/game_results.h"
#include "game/game_skulls.h"
#include "tag_files/string_ids.h"
#include "hs/hs_function.h"
#include "game/campaign_metagame_level_types.h"
#include "game/game_achievements.h"
#include "ai/ai_dialogue.h"

// Registers a field in restricted region 3 and publishes its thread-local address.
#include "cache/restricted_memory_layout.h"
#include "cache/restricted_memory_registration.h"
#include "multithreading/thread_tls.h"

// One scored kill, kept until the player's kill window closes.

#include "game/campaign_metagame_definitions.h"

#include "scenario/scenario_tag.h"

#include "game/game_globals.h"

#include "objects/object_datum.h"
#include "units/unit_types.h"

extern "C" {
// @address 0x7e8720 g_campaign_metagame_player_globals
s_campaign_metagame_player_globals g_campaign_metagame_player_globals;
}

enum
{
    _campaign_metagame_film_ineligible = 1 << 4,
    _campaign_metagame_scoring_disabled = 1 << 5,
    _campaign_metagame_odst_flags_initialized = 1 << 7
};

static s_campaign_metagame_report g_campaign_metagame_last_report;
static bool g_campaign_metagame_report_valid;
static bool g_campaign_metagame_report_captured_for_map;
static bool g_campaign_metagame_revert_penalty;
#include "memory/tls_globals.h"
#include "game/player_mapping_types.h"
struct e_game_results_damage_type_description;
#include "scenario/scenario.h"

// 0x218020


#include "hs/hs_function_definition.h"
#include "hs/hs_value_types.h"

// Formats a multiplier ("2x", "0.75x", "1.5x"); 1.0 and 0.0 take the object's own text.
#include "interface/gui_widget.h"

#include <new>
#include "ai/actor_datum.h"
#include "units/unit_definitions.h"
#include "ai/character_definitions.h"
#include "creatures/creature_definitions.h"
#include "items/projectile_definitions.h"
#include "creatures/creature_datum.h"
#include "game/player_iterator.h"
#include "ai/actor_globals.h"
#include "ai/dialogue_event.h"
#include "game/game_globals_inline.h"
#include "game/game_time_inline.h"
#include "ai/weapon_datum_types.h"
#include "game/game_state_accessors.h"
#include "game/player_in_game_iterator.h"
#include "hs/hs_macro_function.h"
#include "interface/chud/chud_odst_hud.h"
#include "interface/c_window_manager.h"
#include "interface/gui_screens/pregame_lobby/gui_screen_pregame_lobby_campaign.h"
#include "main/main_flag_state.h"
#include "motor/action_system.h"
#include "motor/weapon_actions.h"
#include "objects/damage_dependencies.h"
#include "networking/online/online_achievements.h"
#include "units/motor_enums.h"
#include "units/vehicle_datum.h"
#include "units/vehicles.h"

#if defined(HALO3_64BIT)
#include "bitmaps/bitmap_group_definitions.h"
#include "bitmaps/bitmap_hardware_resource.h"
#include "cache/cache_file_resource_gestalt.h"
#include "cache/cache_file_tag_resource_runtime_manager_storage.h"
#include "main/main_global_declarations.h"
#include "main/main_render_resources.h"
#include "tag_files/tag_resource_cache_controller_demand_collector.h"
#include "tag_files/tag_resource_types.h"
#endif

extern "C" const c_typed_tag_block<s_chud_odst_achievement_definition> *odst_achievement_definitions();
extern "C" void odst_grant_player_achievement(long player_index, long achievement);
extern "C" void odst_chud_post_achievement_progress(long player_index, long achievement, long current);

enum
{
    _campaign_completion_used_forbidden_vehicle = 1,
    _campaign_completion_fired_weapon = 2,
    _campaign_completion_threw_grenade = 4
};

static void campaign_metagame_award_medal(long player_index, long medal_id);
static void campaign_metagame_record_player_actions();
#if defined(HALO3_64BIT)
static bool g_campaign_metagame_report_assets_demanded;
#endif


template<long k_region_index, void (*k_adopt_function)(void *), void (*k_post_copy_function)(void *), void (*k_set_allocator_function)(void *)>
void *t_restricted_allocation_manager<k_region_index, k_adopt_function, k_post_copy_function, k_set_allocator_function>::allocate(
    unsigned int size, const char *name)
{
  return reserve_memory(name, "", size, 0);
}

template void *t_restricted_allocation_manager<3, static_cast<void (*)(void *)>(0), static_cast<void (*)(void *)>(0),
    __tls_set_g_campaing_metagame_allocator>::allocate(
    unsigned int size, const char *name);

// @address 0x217650 ?campaign_metagame_initialize@@YAXXZ

static __forceinline s_campaign_metagame_definition *campaign_metagame_scale_block_get(void)
{
  s_campaign_metagame_definition *block = 0;
  s_game_globals *globals = global_game_globals;
  if (globals && globals->campaign_metagame.s_tag_block::count == 1)
    block = (s_campaign_metagame_definition *)globals->campaign_metagame.address;
  return block;
}

__declspec(thread) s_pda_map_state *g_odst_map_state;

static void set_odst_map_state(void *address)
{
    g_odst_map_state = (s_pda_map_state *)address;
}

s_pda_player_state *pda_get_player(long player_index)
{
    unsigned long slot = (unsigned short)player_index;
    if (!g_odst_map_state || slot >= 4 || !player_data || !datum_try_and_get(player_data, player_index))
        return 0;
    s_pda_player_state &player = g_odst_map_state->players[slot];
    if (player.player_index != player_index) {
        memset(&player, 0, sizeof(player));
        player.player_index = player_index;
        player.selected_beacon = player.arg_target = player.respawn_at = NONE;
        player.enabled = player.nav_enabled = player.audio_enabled = player.objectives_enabled = true;
        g_pda_player_globals->users[slot].input_mask = 0x3f;
    }
    return &player;
}

void campaign_metagame_initialize(void)
{
  restricted_region_register_member(3, "survival mode globals", "", sizeof(s_survival_mode_globals), 2,
      __tls_set_g_survival_mode_globals_allocator, 0, 0);
  restricted_region_register_member(3, "pda player globals", "", sizeof(s_pda_player_globals), 2,
      __tls_set_g_pda_player_globals_allocator, 0, 0);
  restricted_region_register_member(3, "ODST campaign state", "", sizeof(s_pda_map_state), 2,
      set_odst_map_state, 0, 0);
  g_campaing_metagame_globals = (s_campaing_metagame_globals *)g_campaing_metagame_allocator.reserve_memory("campaign meta-game globals", 0, sizeof(*g_campaing_metagame_globals), 0);
}

// Clears the thread's metagame globals pointer.
// @address 0x217698 ?campaign_metagame_dispose@@YAXXZ
void campaign_metagame_dispose(void)
{
  g_survival_mode_globals = 0;
  g_pda_player_globals = 0;
  g_odst_map_state = 0;
  g_campaing_metagame_globals = 0;
}

extern "C" void odst_atmosphere_reset_override();
// @address 0x2176b0 campaign_metagame_initialize_for_new_map
void campaign_metagame_initialize_for_new_map(void)
{
  s_campaing_metagame_globals *globals = g_campaing_metagame_globals;
  odst_atmosphere_reset_override();
  memset(g_survival_mode_globals, 0, sizeof(*g_survival_mode_globals));
  g_survival_mode_globals->set_multiplier = 1.0f;
  g_survival_mode_globals->waves_per_round = g_survival_mode_globals->rounds_per_set = 5;
  memset(g_pda_player_globals, 0, sizeof(*g_pda_player_globals));
  // The players subsystem sets the default on fresh maps and retains the scripted value on map reset.
  const float footprint_dead_zone = g_odst_map_state->footprint_dead_zone;
  memset(g_odst_map_state, 0, sizeof(*g_odst_map_state));
  g_odst_map_state->footprint_dead_zone = footprint_dead_zone;
  g_odst_map_state->definition = NONE;
  for (long i = 0; i < 4; ++i)
    g_odst_map_state->players[i].player_index = NONE;
  for (long i = 0; i < 8; ++i)
    g_odst_map_state->groups[i].name = NONE;
#if defined(HALO3_64BIT)
  const char *survival = getenv("ODST_PROBE_SURVIVAL");
  if (getenv("ODST_PROBE_MAP") && survival && strcmp(survival, "1") == 0 &&
      tls_game_globals()->options.game_mode == 1) {
    game_options &options = tls_game_globals()->options;
    // First Firefight insertion in each map's retail startup script. h100, sc130 and l200 also offer a second.
    static const struct { long map; short insertion; } arenas[] = {
        {5000, 7}, {5200, 6}, {5300, 7}, {6100, 4}, {6110, 4}, {6120, 5}, {6130, 4}, {6140, 5}
    };
    for (long i = 0; i < NUMBEROF(arenas); ++i)
      if (options.map_id == arenas[i].map) {
        options.survival_mode_enabled = true;
        options.campaign_insertion_point = arenas[i].insertion;
        const char *override_point = getenv("ODST_PROBE_INSERTION");
        if (override_point && (options.map_id == 5000 || options.map_id == 5200 || options.map_id == 6130) &&
            override_point[0] == '0' + arenas[i].insertion + 1 && override_point[1] == 0)
          ++options.campaign_insertion_point;
        break;
      }
  }
#endif
  if (tls_game_globals()->options.survival_mode_enabled)
    tls_game_globals()->options.campaign_metagame_enabled = true;
  memset(globals, 0, sizeof(*globals));
  globals->flags = 2 | _campaign_metagame_odst_flags_initialized;
  if (!saved_film_can_record(&tls_game_globals()->options))
    globals->flags |= _campaign_metagame_film_ineligible;
  for (auto &player : globals->players)
  {
    player.weapon_spree_category = NONE;
    player.last_death_tick = NONE;
    player.boarding_target = NONE;
    player.medal_counts_initialized = true;
  }
  g_campaign_metagame_report_captured_for_map = false;
#if defined(HALO3_64BIT)
  g_campaign_metagame_report_assets_demanded = false;
#endif
  memset(&g_campaign_metagame_player_globals, 0, sizeof(g_campaign_metagame_player_globals));
  g_campaign_metagame_player_globals.active = 1;
  game_results_update_network_statistics();
}

// @address 0x217740 campaign_metagame_dispose_from_old_map
void campaign_metagame_dispose_from_old_map(void)
{
  pda_stop_arg_sound();
  g_campaing_metagame_globals->flags &= ~2u;
  g_campaign_metagame_player_globals.active = 0;
}

static __forceinline long campaign_metagame_seconds_to_ticks_round(float seconds)
{
    return (long)((float)tls_game_time_globals()->ticks_per_second * seconds + 0.5f);
}

static float campaign_metagame_quantize_scale(float scale)
{
    return dequantize_real(quantize_real(scale, 0.0f, 256.0f, 10, false, false), 0.0f, 256.0f, 10, false);
}

static long campaign_metagame_score_kill(float scale, short points)
{
    // The retail fmadds rounds once to float before truncating to integer.
    const float scaled = (float)((double)campaign_metagame_quantize_scale(scale) * points + 0.5);
    return (long)scaled;
}

static void campaign_metagame_initialize_medal_counts(s_campaing_metagame_player &player);

static bool campaign_metagame_has_odst_medals(const s_campaign_metagame_definition *config)
{
    return config && config->medals.address && config->medals.count() == k_campaign_metagame_medal_count;
}

static void campaign_metagame_add_points(long player_index, short points, const s_campaign_metagame_definition &config)
{
    s_campaing_metagame_player *slot = campaign_metagame_try_and_get_owner_slot(g_campaing_metagame_globals, player_index, 1);
    if (!slot)
        return;
    const float scale = campaign_metagame_quantize_scale(campaign_metagame_get_score_scale());
    const long delta = (long)(scale * points);
    slot->last_delta = delta;
    slot->timer2 = campaign_metagame_seconds_to_ticks_round(config.window_seconds);
    slot->score += delta;
}

void campaign_metagame_update_object_score(long object_index, short score_delta)
{
    const auto *config = campaign_metagame_scale_block_get();
    const auto *unit = object_index != NONE ?
        (const unit_datum *)object_try_and_get_and_verify_type(object_index, _object_mask_unit) : nullptr;
    if (config && g_campaing_metagame_globals && unit && unit->unit.player_index != NONE)
        campaign_metagame_add_points(unit->unit.player_index, score_delta, *config);
}

static bool campaign_metagame_is_firefight()
{
    const auto *game = tls_game_globals();
    return game && (game->initializing || game->active) &&
        game->options.game_mode == 1 && game->options.survival_mode_enabled;
}

// @address 0x2a6618 ?game_grant_achievement_to_local_player@@YAXW4e_controller_index@@W4e_achievement@@_N@Z

// ODST achi entries 0..7 name the eight gpdt maps with the completion flag set.
// The array index is the achievement ID passed at 0x8232e0a0.
static const long k_campaign_achievement_maps[] = {
    6100, 6110, 6120, 6130, 6140, 6150, // sc100 through sc150
    5200, 5300,                         // l200, l300
};

// ODST 0x8239c090. Completion is evaluated after the profile's map bit is set.
static void campaign_metagame_grant_completion_achievements(const game_options &options)
{
    auto *globals = g_campaing_metagame_globals;
    campaign_metagame_record_player_actions();
    const long player_count = players_get_active_and_in_game_count(false);
    const bool legendary = options.campaign_difficulty == _campaign_difficulty_level_legendary;
    bool deja_vu = legendary && options.map_id == 5300 && player_count == 4 && (options.primary_skulls & 1);
    if (deja_vu)
    {
        c_player_in_game_iterator players;
        players.begin();
        while (players.next())
        {
            const auto *slot = campaign_metagame_try_and_get_owner_slot(globals, players.get_index(), 1);
            if (!slot || (slot->completion_flags & _campaign_completion_used_forbidden_vehicle))
                deja_vu = false;
        }
    }
    constexpr long weapon_flags = _campaign_completion_fired_weapon | _campaign_completion_threw_grenade;
    for (auto index = first_controller(); index != _controller_none; index = next_controller(index))
    {
        const auto *controller = controller_get(index);
        if (!controller->in_use() || controller->is_guest() || controller->is_unsigned_in_user())
            continue;
        if ((options.primary_skulls & 0x1ff) || (options.secondary_skulls & 0x7f))
            gamer_grant_achievement(index, (e_achievement)22);
        const long player_index = tls_player_mapping_globals()->user_controller_mapping[index];
        if (player_index == NONE || !(tls_player_data() && datum_try_and_get(tls_player_data(), player_index)) ||
            (globals->flags & _campaign_metagame_scoring_disabled))
            continue;
        if (deja_vu)
            odst_grant_player_achievement(player_index, 41);
        const auto *slot = campaign_metagame_try_and_get_owner_slot(globals, player_index, 1);
        // Vidmaster Challenge: Classic. Retail also required the player to be signed in to Xbox LIVE
        // (controller->is_signed_in_to_live()); on PC, offline profiles count too, as Halo 3's Annual counts any co-op.
        if (slot && legendary && player_count == 1 && !(slot->completion_flags & weapon_flags))
            odst_grant_player_achievement(player_index, 43);
    }
}

// @address 0x2179d8 campaign_metagame_grant_map_achievement
extern "C" void campaign_metagame_grant_map_achievement(long player_index, long map_id)
{
    for (long achievement = 0; achievement < NUMBEROF(k_campaign_achievement_maps); ++achievement) {
        if (k_campaign_achievement_maps[achievement] == map_id) {
            game_grant_achievement_to_local_player((e_controller_index)player_index, (e_achievement)achievement, false);
            return;
        }
    }
}

void campaign_metagame_set_profile_progress_bit(long object_index, short p1)
{
    if (game_is_cooperative() || object_index == -1)
        return;

    s_object_header *header = object_header_get(object_index);
    if (((1 << header->object_type) & 0x1003) == 0)
        return;

    unit_datum *datum = (unit_datum *)header->datum;
    if (datum->unit.player_index == -1)
        return;
    long player_index = datum->unit.player_index;

    long absolute_player_index = player_index & 0xffff;
    long controller_index = tls_player_mapping_globals()->player_input_controller_mapping[absolute_player_index];
    if (controller_index == -1)
        return;

    c_player_profile_interface *profile = controller_get((e_controller_index)controller_index)->get_player_profile_interface();
    int old_flags = profile->campaign.secondary_skulls_found;
    short p1_short = (short)p1;
    if (p1_short >= 0 && p1_short < 5) {
        int new_flags = (1 << p1_short) | old_flags;
        if (new_flags != old_flags) {
            profile->dirty_or(old_flags - new_flags);
            profile->campaign.secondary_skulls_found = new_flags;
        }
    }
}

void campaign_metagame_set_profile_bit_and_grant_achievement(long object_index, short p1)
{
    if (game_is_cooperative() || object_index == -1)
        return;

    s_object_header *header = object_header_get(object_index);
    if (((1 << header->object_type) & 0x1003) == 0)
        return;

    unit_datum *datum = (unit_datum *)header->datum;
    if (datum->unit.player_index == -1)
        return;
    long player_index = datum->unit.player_index;

    long absolute_player_index = player_index & 0xffff;
    long controller_index = tls_player_mapping_globals()->player_input_controller_mapping[absolute_player_index];
    if (controller_index == -1)
        return;

    c_player_profile_interface *profile = controller_get((e_controller_index)controller_index)->get_player_profile_interface();
    int old_flags = profile->campaign.primary_skulls_found;
    short p1_short = (short)p1;
    if (p1_short >= 0 && p1_short < 9) {
        int new_flags = (1 << p1_short) | old_flags;
        if (new_flags != old_flags) {
            profile->dirty_or(old_flags - new_flags);
            profile->campaign.primary_skulls_found = new_flags;
        }
        long achievements[9] = { 22, 23, 24, 25, 26, 27, 28, 29, 30 };
        game_grant_achievement_to_local_player((e_controller_index)controller_index, (e_achievement)achievements[p1_short], false);
    }
}

// The highest valid level (0..3) among the active players' options, 4 when none.
// @address 0x217e10 campaign_metagame_get_highest_level
c_level campaign_metagame_get_highest_level(void)
{
  c_level result(4);
  s_game_options *options = &tls_game_globals()->options;
  for (long i = 0; i < 16; i++) {
    game_player_options *player = &options->players[i];
    if (player->valid) {
      unsigned char level = player->configuration.client.bungienet_user_role;
      bool valid = false;
      switch (player->configuration.client.bungienet_user_role) {
      case 0: case 1: case 2: case 3:
        valid = true;
        break;
      }
      if (valid && (result.value == 4 || (signed char)level > result.value))
        result.value = level;
    }
  }
  return result;
}

// @address 0x217e98 campaign_metagame_is_enabled
bool campaign_metagame_is_enabled(void)
{
  if (!g_campaing_metagame_globals || !tls_game_globals()->options.campaign_metagame_enabled)
    return false;
  const long flags = g_campaing_metagame_globals->flags;
  if (!(flags & _campaign_metagame_odst_flags_initialized))
    return !(flags & 0x10);
#if defined(HALO3_64BIT)
  // PC runs scoring and reports alongside film recording.
  return !(flags & _campaign_metagame_scoring_disabled);
#else
  return (flags & _campaign_metagame_film_ineligible) && !(flags & _campaign_metagame_scoring_disabled);
#endif
}

// @address 0x218940 campaign_metagame_compute_medal
int campaign_metagame_compute_medal(unsigned char flags)
{
  int result = -1;
  unsigned int index = flags >> 2;
  e_game_results_damage_breakdown_type type = damage_reporting_type_get_category(index);
  switch (flags & 3) {
  case 1:
    result = 1;
    break;
  case 2:
    if (index == 7) result = 6;
    else if (type == _game_results_damage_breakdown_type_grenade) result = 0;
    else if (type == _game_results_damage_breakdown_type_melee) result = 3;
    break;
  case 3:
    switch (index) {
    case _damage_reporting_type_banshee:
    case _damage_reporting_type_ghost:
    case _damage_reporting_type_mongoose:
    case _damage_reporting_type_scorpion:
    case _damage_reporting_type_spectre_driver:
    case _damage_reporting_type_warthog_driver:
    case _damage_reporting_type_wraith:
    case _damage_reporting_type_tank:
    case _damage_reporting_type_chopper:
    case _damage_reporting_type_hornet:
    case _damage_reporting_type_mantis:
    case _damage_reporting_type_mauler:
      result = 4;
      break;
    }
    break;
  case 0:
    if (type == _game_results_damage_breakdown_type_melee) result = 2;
    if (index == _damage_reporting_type_spartan_laser) result = 37;
    else if (index == _damage_reporting_type_flame_thrower || index == _damage_reporting_type_firebomb_grenade) result = 36;
    break;
  }
  return result;
}

// The scenario's curve value at the given game time (the first entry later than it), 1 when there is none.
// @address 0x218a58 campaign_metagame_get_time_multiplier
float campaign_metagame_get_time_multiplier(long ticks, float *time)
{
  float result = 1.0f;
  float minutes = tls_game_time_globals()->tick_length * (float)ticks * 0.016666668f;
  if (time)
    *time = -1.0f;
  scenario *scenario = global_scenario;
  if (scenario->time_curve.count && !tls_game_globals()->options.campaign_insertion_point) {
    s_campaign_metagame_time_curve *curve = (s_campaign_metagame_time_curve *)scenario->time_curve.address;
    if (curve && curve->entries.s_tag_block::count) {
      for (long i = 0; i < curve->entries.s_tag_block::count; i++) {
        s_campaign_metagame_time_entry *entries = (s_campaign_metagame_time_entry *)curve->entries.address;
        s_campaign_metagame_time_entry *entry = &entries[i];
        if (entry->time > minutes) {
          result = entry->value;
          if (time)
            *time = entry->time;
          break;
        }
      }
    }
  }
  return result;
}


static void campaign_metagame_reset_sprees(s_campaing_metagame_player &slot)
{
    slot.kill_spree_count = 0;
    slot.weapon_spree_category = NONE;
    slot.weapon_spree_count = 0;
}

// @address 0x217ee8 campaign_metagame_update_scores_before_revert
extern "C" void campaign_metagame_update_scores_before_revert(void)
{
    // A loss-driven revert has already charged the death penalty. Capture the
    // reason here because restoring a checkpoint can clear the lost state.
    const auto *game = tls_game_globals();
    g_campaign_metagame_revert_penalty = game && game->options.game_mode == 1 &&
        !game->lost && !main_globals.game_change_requested;
}

// ODST 0x8239c9f8
void campaign_metagame_update_scores_after_revert(bool apply_penalty, bool preserve_sprees)
{
    auto *globals = g_campaing_metagame_globals;
    if (!globals || !tls_player_data())
        return;

    const auto *config = campaign_metagame_scale_block_get();
    if (game_is_campaign() && !(globals->flags & 1) && config)
    {
        const float penalty = campaign_metagame_quantize_scale(campaign_metagame_get_score_scale()) * config->suicide_points;
        c_data_iterator<player_datum> players;
        players.begin(tls_player_data());
        while (players.next())
        {
            if (apply_penalty)
                campaign_metagame_update_player_score(players.get_index(), penalty);
            campaign_metagame_update_player_score(players.get_index(), 0.0f);
        }
    }
    if (!preserve_sprees)
    {
        c_data_iterator<player_datum> players;
        players.begin(tls_player_data());
        while (players.next())
            if (auto *slot = campaign_metagame_try_and_get_owner_slot(globals, players.get_index(), 1))
                campaign_metagame_reset_sprees(*slot);
    }
}

// @address 0x218020 campaign_metagame_update_scores_after_revert
extern "C" void campaign_metagame_update_scores_after_revert(void)
{
    // Retail's scripted zone revert preserves sprees. Manual and loss-driven
    // reverts reset them, with the penalty reserved for the manual path.
    campaign_metagame_update_scores_after_revert(g_campaign_metagame_revert_penalty, main_globals.zone_change_requested);
    g_campaign_metagame_revert_penalty = false;
}

static __forceinline short campaign_metagame_player_count_get(void)
{
  long count;
  if (tls_game_globals()->options.game_mode == 1)
    count = tls_game_globals()->options.campaign_difficulty;
  else
    count = 1;
  return count;
}

// @address 0x218b28 campaign_metagame_get_player_count_scale
float campaign_metagame_get_player_count_scale(void)
{
  s_campaign_metagame_definition *block = campaign_metagame_scale_block_get();
  long count = campaign_metagame_player_count_get();
  float result = 1.0f;
  if (block && count >= 0 && count < block->player_count_multipliers.s_tag_block::count)
    result = block->player_count_multipliers.begin()[count];
  return result;
}


static float survival_skull_bonus(unsigned long primary, unsigned long secondary)
{
    s_campaign_metagame_definition *block = campaign_metagame_scale_block_get();
    float bonus = 0.0f;
    if (block) {
        for (long i = 0; i < 9 && i < block->primary_skull_multipliers.count(); ++i)
            if (primary & (1u << i))
                bonus += block->primary_skull_multipliers.begin()[i];
        for (long i = 0; i < 7 && i < block->secondary_skull_multipliers.count(); ++i)
            if (secondary & (1u << i))
                bonus += block->secondary_skull_multipliers.begin()[i];
    }
    return bonus;
}

float campaign_metagame_get_skull_bonus()
{
    const game_options &options = tls_game_globals()->options;
    return options.game_mode == 1 ? survival_skull_bonus(options.primary_skulls, options.secondary_skulls) : 0.0f;
}

void survival_mode_begin_round()
{
    s_survival_mode_globals &state = *g_survival_mode_globals;
    ++state.rounds_started;
    if (campaign_metagame_get_skull_bonus() > survival_skull_bonus(state.best_primary_skulls, state.best_secondary_skulls)) {
        state.best_primary_skulls = tls_game_globals()->options.primary_skulls;
        state.best_secondary_skulls = tls_game_globals()->options.secondary_skulls;
    }
}

long survival_mode_get_player_score(long player_index)
{
    if (player_index == NONE)
        return 0;
    s_campaing_metagame_player *owner = campaign_metagame_try_and_get_owner_slot(g_campaing_metagame_globals, player_index, 0);
    s_campaign_metagame_player_slot *slot = campaign_metagame_try_and_get_player_slot(&g_campaign_metagame_player_globals, player_index, 0);
    if (!owner || !slot)
        return 0;
    float time;
    return (long)((owner->score - slot->score + owner->awarded_bonus) *
        campaign_metagame_get_time_multiplier(g_campaign_metagame_player_globals.ticks, &time));
}

void survival_mode_award_hero(long player_index)
{
    s_pda_player_state *state = pda_get_player(player_index);
    if (state && campaign_metagame_has_odst_medals(campaign_metagame_scale_block_get()))
    {
        ++state->hero_medals;
        campaign_metagame_award_medal(player_index, 35);
    }
}

void survival_mode_event_new(long name)
{
    if (!global_game_globals || global_game_globals->survival_globals.index == NONE ||
        tls_game_globals()->options.simulation_type == 4)
        return;
    const s_survival_globals_definition *globals = TAG_TRY_AND_GET('smdt', s_survival_globals_definition,
        global_game_globals->survival_globals.index);
    if (!globals || !globals->events.address)
        return;
    for (long i = 0; i < globals->events.count; ++i) {
        const s_survival_event_definition &event = ((const s_survival_event_definition *)globals->events.address)[i];
        if (event.type != 12 || event.name != name)
            continue;
        if (!(event.flags & 2) && event.display_string && globals->strings.index != NONE && chud_persistent_user_data()) {
            c_static_wchar_string<256> text;
            string_list_get_normal_string(globals->strings.index, event.display_string, &text);
            for (long user = 0; user < 4; ++user)
                if (player_mapping_globals && player_mapping_globals->player_indices[user] != NONE)
                    chud_messaging_set_text(&chud_persistent_user_data()[user].m_messaging_manager,
                        text.get_string(), game_seconds_to_ticks_round(event.display_seconds), NONE, 3);
        }
        long language = get_current_language();
        long sound = event.sounds[(unsigned long)language < 12 ? language : 0].index;
        if (sound == NONE)
            sound = event.sounds[0].index;
        if (sound != NONE) {
            s_game_engine_event_data event_data;
            game_engine_initialize_event(12, i, &event_data);
            game_engine_queue_multiplayer_sound(sound, 0, &event_data, true);
        }
        break;
    }
}

static long survival_team_score()
{
    long total = 0;
    for (long i = data_next_index(player_data, NONE); i != NONE; i = data_next_index(player_data, i))
        total += survival_mode_get_player_score(i);
    return total;
}

void survival_mode_show_bonus_timer(bool show)
{
    if (show && !g_odst_map_state->bonus_timer_visible) {
        g_odst_map_state->bonus_start_score = survival_team_score();
        g_odst_map_state->bonus_score = 0;
    }
    g_odst_map_state->bonus_timer_visible = show;
    if (show)
        for (long i = 0; i < 4; ++i)
            g_campaing_metagame_globals->players[i].bonus_difference = 0;
}
void survival_mode_set_bonus_timer(long ticks) { g_odst_map_state->bonus_timer = ticks; }
void survival_mode_set_bonus_target(long score) { g_odst_map_state->bonus_target = score; }

// The player-count scale for the game mode: the larger of the 1.0 floor and the skull bonus, times the count scale.
// @address 0x218ce8 campaign_metagame_get_score_scale
float campaign_metagame_get_score_scale(void)
{
  short count = campaign_metagame_player_count_get();
  float scale = campaign_metagame_get_player_count_scale();
  float bonus = campaign_metagame_get_skull_bonus();
  float result = 0.0f;
  switch (count) {
  case 0:
  case 1:
    result = (bonus < 1.0f ? 1.0f : bonus) * scale;
    break;
  case 2:
  case 3:
    result = bonus + scale;
    break;
  }
  if (tls_game_globals()->options.survival_mode_enabled && g_survival_mode_globals)
    result += g_survival_mode_globals->set_multiplier + g_survival_mode_globals->bonus_multiplier;
  return result;
}

// @address 0x218f58 campaign_metagame_grant_score_achievements
// 0x218f58
extern "C" void campaign_metagame_grant_score_achievements(void)
{
    game_globals_storage *g = tls_game_globals();
    bool enabled = campaign_metagame_is_enabled();
    if (enabled && !game_is_cooperative()) {
        int amount = 0;
        long value = -1;
        scenario *current_scenario = global_scenario;
        if (current_scenario->time_curve.count != 0 && current_scenario->time_curve.address != 0)
            amount = (int)((s_campaign_metagame_time_curve *)current_scenario->time_curve.address)->score_threshold;
        if (g->options.map_id != -1) {
            long table[11];
            table[0] = -1;
            table[10] = -1;
            table[1] = 13; table[2] = 14; table[3] = 15; table[4] = 16; table[5] = 17;
            table[6] = 18; table[7] = 19; table[8] = 20; table[9] = 21;
            int index = levels_get_campaign_progress_map_index(g->options.campaign_id, g->options.map_id);
            if (index >= 0 && (unsigned)index < 11)
                value = table[index];
        }
        if (amount > 0 && value != -1) {
            int i = 0;
            do {
                if (controller_get((e_controller_index)i)->in_use() && i != -1) {
                    long handle = tls_player_mapping_globals()->user_controller_mapping[i];
                    if (handle != -1) {
                        s_campaing_metagame_player *object = campaign_metagame_try_and_get_owner_slot(g_campaing_metagame_globals, handle, 1);
                        if (object != 0 && object->scaled >= amount)
                            game_grant_achievement_to_local_player((e_controller_index)i, (e_achievement)value, false);
                    }
                }
                int next = -1;
                if ((unsigned)i <= 2)
                    next = i + 1;
                i = next;
            } while (i != -1);
        }
    }
}

// @address 0x219228 campaign_metagame_reset_finished
// 0x219228
extern "C" void campaign_metagame_reset_finished(void)
{
    if (g_campaing_metagame_globals)
        g_campaing_metagame_globals->flags &= ~8u;
    if (const auto *game = tls_game_globals())
    {
        const auto simulation = game->options.game_simulation;
        if (simulation != 2 && simulation != 4 && !campaign_metagame_is_firefight())
            game_time_set_pause_reason(false, 8);
    }
}

// @address 0x219288 campaign_metagame_set_disabled_flag
void campaign_metagame_set_disabled_flag(unsigned int flags)
{
  if ((int)(flags & 0x400) == 0)
    return;
  g_campaing_metagame_globals->flags |=
      (g_campaing_metagame_globals->flags & _campaign_metagame_odst_flags_initialized) ?
      _campaign_metagame_scoring_disabled : 0x10;
}

// @address 0x2192b0 campaign_metagame_update_player_score
extern "C" void campaign_metagame_update_player_score(long player_index, float points)
{
    s_campaing_metagame_player *owner_slot = campaign_metagame_try_and_get_owner_slot(g_campaing_metagame_globals, player_index, 0);
    s_campaign_metagame_player_slot *player_slot = campaign_metagame_try_and_get_player_slot(
        &g_campaign_metagame_player_globals, player_index, 1);
    // ODST 0x8239ec30. A checkpoint can predate the player's first scoring event.
    if (!owner_slot || !player_slot)
        return;
    int limit = owner_slot->score + owner_slot->awarded_bonus;
    const long rounded_points = (long)(points + 0.5f);
    int total = player_slot->score + rounded_points;
    player_slot->score = total > limit ? limit : total;
    owner_slot->score_balance = MAX(owner_slot->score_balance - rounded_points, 0L);
}

template<long k_region_index, void (*k_adopt_function)(void *), void (*k_post_copy_function)(void *), void (*k_set_allocator_function)(void *)>
void *t_restricted_allocation_manager<k_region_index, k_adopt_function, k_post_copy_function, k_set_allocator_function>::reserve_memory(
    const char *name, const char *type, unsigned int size, long alignment_bits)
{
  int field_index = restricted_memory_register_member(&g_restricted_regions[3], name, type, size, 0,
                                __tls_set_g_player_control_globals_allocator, 0, 0);
  unsigned int offset = g_restricted_regions[3].get_member_offset(field_index);
  void *address = restricted_region_get_base_address(3) + offset;
  int owner_thread = get_current_thread_index();
  m_thread_id = owner_thread;
  m_member_index = field_index;
  g_campaing_metagame_globals = (s_campaing_metagame_globals *)address;
  return restricted_region_get_base_address(3) + g_restricted_regions[3].get_member_offset(field_index);
}

template void *t_restricted_allocation_manager<3, static_cast<void (*)(void *)>(0), static_cast<void (*)(void *)>(0),
    __tls_set_g_campaing_metagame_allocator>::reserve_memory(
    const char *name, const char *type, unsigned int size, long alignment_bits);

// Finds the owner's slot whose key equals the player's; when asked and none matches, claims the first slot no active
// player's key is using and copies the player's key into it (0 when none is free).
// @address 0x219420 campaign_metagame_try_and_get_owner_slot
s_campaing_metagame_player *campaign_metagame_try_and_get_owner_slot(s_campaing_metagame_globals *globals, long index, unsigned char allocate)
{
    s_data_array *players = (s_data_array *)tls_player_data();
    player_datum *player = &((player_datum *)players->data)[datum_index_to_absolute_index(index)];
    long found = -1;
    long i;
    for (i = 0; i < 4; i++) {
        if (memcmp(&player->player_identifier, globals->players[i].identifier, sizeof(globals->players[i].identifier)) == 0)
            found = i;
    }
    if (allocate) {
        if (found == -1) {
            c_data_iterator<player_datum> iterator;
            unsigned long used = 0;
            iterator.m_iterator.data = players;
            iterator.m_iterator.absolute_index = -1;
            iterator.m_iterator.index = -1;
            iterator.m_datum = (player_datum *)::data_iterator_next(&iterator.m_iterator);
            while (iterator.m_datum) {
                unsigned long flags = iterator.m_datum->flags & 2;
                for (i = 0; i < 4; i++) {
                    if (flags == 0 && memcmp(&iterator.m_datum->player_identifier, globals->players[i].identifier, sizeof(globals->players[i].identifier)) == 0)
                        used |= 1 << i;
                }
                iterator.m_datum = (player_datum *)::data_iterator_next(&iterator.m_iterator);
            }
            for (i = 0; ; i++) {
                if (i >= 4)
                    return 0;
                if (((1 << i) & used) == 0) {
                    found = i;
                    memcpy(globals->players[i].identifier, &player->player_identifier, sizeof(globals->players[i].identifier));
                    break;
                }
            }
        }
    }
    if (found == -1)
        return 0;
    return &globals->players[found];
}

// ODST 0x8239daa8 looks up the owner by player identifier, including before their first kill.
extern "C" long odst_player_get_kills_by_type(long player, long category, long kind)
{
    if (!g_campaing_metagame_globals || !tls_player_data() ||
        !VALID_INDEX(category, NUMBEROF(g_campaing_metagame_globals->players[0].values)) ||
        !VALID_INDEX(kind, NUMBEROF(g_campaing_metagame_globals->players[0].values[0])) ||
        !datum_try_and_get(tls_player_data(), player))
        return 0;
    const s_campaing_metagame_player *slot = campaign_metagame_try_and_get_owner_slot(g_campaing_metagame_globals, player, 1);
    return slot ? slot->values[category][kind] : 0;
}

// Look up the persistent score by player identifier. An allocating lookup may reclaim an unused slot.
// @address 0x2195d8 campaign_metagame_try_and_get_player_slot
extern "C" s_campaign_metagame_player_slot *campaign_metagame_try_and_get_player_slot(s_campaign_metagame_player_globals *globals, long player_index, int allocate)
{
    s_data_array *players = (s_data_array *)tls_player_data();
    player_datum *player = &((player_datum *)players->data)[datum_index_to_absolute_index(player_index)];
    long found = -1;
    for (long i = 0; i < 4; i++) {
        if (memcmp(&player->player_identifier, globals->slots[i].key, sizeof(globals->slots[i].key)) == 0)
            found = i;
    }
    if (found == -1 && allocate) {
        unsigned long used = 0;
        c_data_iterator<player_datum> iterator;
        iterator.m_iterator.data = players;
        iterator.m_iterator.absolute_index = -1;
        iterator.m_iterator.index = -1;
        iterator.m_datum = (player_datum *)::data_iterator_next(&iterator.m_iterator);
        while (iterator.m_datum) {
            for (long i = 0; i < 4; i++) {
                if ((iterator.m_datum->flags & 2) == 0 && memcmp(&iterator.m_datum->player_identifier,
                    globals->slots[i].key, sizeof(globals->slots[i].key)) == 0)
                    used |= 1 << i;
            }
            iterator.m_datum = (player_datum *)::data_iterator_next(&iterator.m_iterator);
        }
        for (long i = 0; i < 4; i++) {
            if ((used & (1 << i)) == 0) {
                found = i;
                memcpy(globals->slots[found].key, &player->player_identifier,
                    sizeof(globals->slots[found].key));
                break;
            }
        }
    }
    return (found != -1) ? &globals->slots[found] : 0;
}

// 0x2c8540: enables or disables campaign metagame scoring from the script argument.
// @address 0x2c8540 campaign_metagame_set_enabled_evaluate
extern "C" void campaign_metagame_set_enabled_evaluate(short function_index, long thread_index, bool initialize)
{
    const hs_function_definition *definition = hs_function_table[function_index];
    hs_value *arguments = (hs_value *)hs_arguments_evaluate(thread_index, definition->formal_parameter_count,
        definition->formal_parameters, initialize);
    if (arguments) {
        if (arguments[0].boolean_value)
            g_campaing_metagame_globals->flags |= 1;
        else
            g_campaing_metagame_globals->flags &= ~1u;
        hs_return(thread_index, 0);
    }
}

// 0x2c85d0: adds the first argument's score delta to its object.
// @address 0x2c85d0 ?campaign_metagame_update_object_score_evaluate@@YAXFJ_N@Z
void campaign_metagame_update_object_score_evaluate(short function_index, long thread_index, bool initialize)
{
    const hs_function_definition *definition = hs_function_table[function_index];
    hs_value *arguments = (hs_value *)hs_arguments_evaluate(thread_index, definition->formal_parameter_count,
        definition->formal_parameters, initialize);
    if (arguments) {
        campaign_metagame_update_object_score(arguments[0].long_value, arguments[1].short_value);
        hs_return(thread_index, 0);
    }
}

// 0x2c8640: adds the first argument's score delta to its object.
// @address 0x2c8640 campaign_metagame_grant_profile_achievement_evaluate
extern "C" void campaign_metagame_grant_profile_achievement_evaluate(short function_index, long thread_index, bool initialize)
{
    const hs_function_definition *definition = hs_function_table[function_index];
    hs_value *arguments = (hs_value *)hs_arguments_evaluate(thread_index, definition->formal_parameter_count,
        definition->formal_parameters, initialize);
    if (arguments) {
        campaign_metagame_set_profile_bit_and_grant_achievement(arguments[0].long_value, arguments[1].short_value);
        hs_return(thread_index, 0);
    }
}

// 0x2c86b0: adds the first argument's score delta to its object, non-cooperative.
// @address 0x2c86b0 ?campaign_metagame_set_profile_bit_evaluate@@YAXFJ_N@Z
void campaign_metagame_set_profile_bit_evaluate(short function_index, long thread_index, bool initialize)
{
    const hs_function_definition *definition = hs_function_table[function_index];
    hs_value *arguments = (hs_value *)hs_arguments_evaluate(thread_index, definition->formal_parameter_count,
        definition->formal_parameters, initialize);
    if (arguments) {
        campaign_metagame_set_profile_progress_bit(arguments[0].long_value, arguments[1].short_value);
        hs_return(thread_index, 0);
    }
}


// The elapsed campaign time as minutes:seconds.
// @address 0x4d8e00 parse_xml_campaign_time
extern "C" bool parse_xml_campaign_time(long unused, wchar_t *buffer, unsigned long buffer_length)
{
    bool result = false;
    if (tls_game_globals()->options.game_mode == 1) {
        s_campaign_metagame_player_globals *globals = 0;
        if (g_campaign_metagame_player_globals.active)
            globals = &g_campaign_metagame_player_globals;
        c_static_wchar_string<256> string;
        long ticks = globals->ticks;
        if (ticks <= 0)
            ticks = 0;
        long seconds = (long)(tls_game_time_globals()->tick_length * (float)ticks);
        string.print(L"%2i:%02i", seconds / 60, seconds % 60);
        string.copy_to(buffer, buffer_length);
        result = true;
    }
    return result;
}

// The number of primary skulls the campaign options turn on.
// @address 0x4d8f08 parse_xml_campaign_skull_count
extern "C" bool parse_xml_campaign_skull_count(long unused, wchar_t *buffer, unsigned long buffer_length)
{
    bool result = false;
    if (tls_game_globals()->options.game_mode == 1) {
        long skulls = tls_game_globals()->options.primary_skulls;
        c_static_wchar_string<256> string;
        short count = 0;
        for (short skull = 0; skull < 9; skull++) {
            if ((1 << skull) & skulls)
                count++;
        }
        string.print(L"%i", count);
        string.copy_to(buffer, buffer_length);
        result = true;
    }
    return result;
}

// @address 0x484d20 ?print@?$c_static_wchar_string@$0EAA@@@QAAPB_WPB_WZZ

// ODST 0x82559d68: a multiplier of 1 (or 0) is the literal "1x". Halo 3 took a string from the screen's list; its
// string id (0x105b6) is "story9" in ODST, which no carnage report string list has, so those multipliers were blank.
// @address 0x4d8fb0 campaign_metagame_set_multiplier_string
extern "C" void campaign_metagame_set_multiplier_string(
    c_gui_widget *source, float multiplier, wchar_t *buffer, unsigned long buffer_length)
{
    c_static_wchar_string<1024> string;
    if (fabs(multiplier - 1.0f) >= 0.0001f && fabs(multiplier) >= 0.0001f)
    {
        if (multiplier >= 100.0f)
            string.print(L"%ix", (long)multiplier);
        else if (multiplier < 1.0f)
            string.print(L"%.2gx", multiplier);
        else
            string.print(L"%.3gx", multiplier);
    }
    else
    {
        string.set(L"1x");
    }
    string.copy_to(buffer, buffer_length);
}

static float campaign_metagame_report_base_scale(long difficulty, float player_scale, float skull_scale)
{
    const float nonzero_skull_scale = fabs(skull_scale) < 0.0001f ? 1.0f : skull_scale;
    switch (difficulty)
    {
    case _campaign_difficulty_level_easy:      return player_scale * nonzero_skull_scale;
    case _campaign_difficulty_level_normal:    return nonzero_skull_scale;
    case _campaign_difficulty_level_heroic:
    case _campaign_difficulty_level_legendary: return player_scale + skull_scale;
    default:                                 return 0.0f;
    }
}

// ODST 0x82559eb0 reads the skull factor at report +0x3714.
// @address 0x4d90b8 parse_xml_campaign_player_scale
extern "C" bool parse_xml_campaign_player_scale(c_gui_widget *source, wchar_t *buffer, unsigned long buffer_length)
{
    const auto *report = campaign_metagame_get_last_report();
    if (!report)
        return false;
    campaign_metagame_set_multiplier_string(source, report->skull_scale, buffer, buffer_length);
    return true;
}

// ODST 0x82559e48: <difficulty-multiplier-value> is the difficulty factor at report +0x3710.
extern "C" bool parse_xml_campaign_difficulty_factor(c_gui_widget *source, wchar_t *buffer, unsigned long buffer_length)
{
    const auto *report = campaign_metagame_get_last_report();
    if (!report)
        return false;
    campaign_metagame_set_multiplier_string(source, report->player_scale, buffer, buffer_length);
    return true;
}

// ODST 0x82559f80 formats the difficulty-dependent combination of the two factors.
// @address 0x4d9118 parse_xml_campaign_skull_bonus
extern "C" bool parse_xml_campaign_skull_bonus(c_gui_widget *source, wchar_t *buffer, unsigned long buffer_length)
{
    const auto *report = campaign_metagame_get_last_report();
    if (!report)
        return false;
    const float scale = campaign_metagame_report_base_scale(report->difficulty, report->player_scale, report->skull_scale);
    campaign_metagame_set_multiplier_string(source, scale, buffer, buffer_length);
    return true;
}

// @address 0x4d9188 campaign_metagame_get_difficulty_scale

static __forceinline short campaign_metagame_difficulty_level_get(void)
{
    return (tls_game_globals()->options.game_mode == 1) ? tls_game_globals()->options.campaign_difficulty : _campaign_difficulty_level_normal;
}

extern "C" float campaign_metagame_get_difficulty_scale(void)
{
    if (g_campaign_metagame_report_captured_for_map || (tls_game_globals() && game_is_ui_shell()))
        if (const auto *report = campaign_metagame_get_last_report())
            return campaign_metagame_report_base_scale(report->difficulty, report->player_scale, report->skull_scale);
    return campaign_metagame_report_base_scale(campaign_metagame_difficulty_level_get(),
        campaign_metagame_get_player_count_scale(), campaign_metagame_get_skull_bonus());
}

// ODST 0x8255a1f8 includes the captured time multiplier at report +0x15e8.
// @address 0x4d9270 parse_xml_campaign_difficulty_scale
extern "C" bool parse_xml_campaign_difficulty_scale(c_gui_widget *source, wchar_t *buffer, unsigned long buffer_length)
{
    const auto *report = campaign_metagame_get_last_report();
    if (!report)
        return false;
    const float scale = campaign_metagame_report_base_scale(report->difficulty, report->player_scale, report->skull_scale);
    campaign_metagame_set_multiplier_string(source, scale * report->time_multiplier, buffer, buffer_length);
    return true;
}

// 0x4d92c8: the current metagame multiplier, formatted.
// @address 0x4d92c8 parse_xml_campaign_time_multiplier
extern "C" bool parse_xml_campaign_time_multiplier(c_gui_widget *source, wchar_t *buffer, unsigned long buffer_length)
{
    bool result = false;
    if (tls_game_globals()->options.game_mode == 1) {
        s_campaing_metagame_globals *globals = 0;
        s_campaing_metagame_globals *metagame = g_campaing_metagame_globals;
        if (metagame && (metagame->flags & 2))
            globals = metagame;
        campaign_metagame_set_multiplier_string(source, globals->time_multiplier, buffer, buffer_length);
        result = true;
    }
    return result;
}

// 0x4d9350: the campaign difficulty's score multiplier times the metagame's, formatted.
// @address 0x4d9350 parse_xml_campaign_total_multiplier
extern "C" bool parse_xml_campaign_total_multiplier(c_gui_widget *source, wchar_t *buffer, unsigned long buffer_length)
{
    bool result = false;
    if (tls_game_globals()->options.game_mode == 1) {
        float multiplier = campaign_metagame_get_difficulty_scale();
        s_campaing_metagame_globals *globals = 0;
        s_campaing_metagame_globals *metagame = g_campaing_metagame_globals;
        if (metagame && (metagame->flags & 2))
            globals = metagame;
        campaign_metagame_set_multiplier_string(source, globals->time_multiplier * multiplier, buffer, buffer_length);
        result = true;
    }
    return result;
}

// The metagame's score scale, as a whole number.
// @address 0x4d93d8 parse_xml_campaign_total_score
extern "C" bool parse_xml_campaign_total_score(long unused, wchar_t *buffer, unsigned long buffer_length)
{
    bool result = false;
    if (tls_game_globals()->options.game_mode == 1) {
        c_static_wchar_string<256> string;
        s_campaing_metagame_globals *globals = 0;
        s_campaing_metagame_globals *metagame = g_campaing_metagame_globals;
        if (metagame && (metagame->flags & 2))
            globals = metagame;
        string.print(L"%i", (long)globals->final_score);
        string.copy_to(buffer, buffer_length);
        result = true;
    }
    return result;
}

// @address 0x707f80 campaign_metagame_initialize_atexit
extern "C" void campaign_metagame_initialize_atexit(void)
{
    atexit(campaign_metagame_dispose_atexit);
}

// @address 0x70bae0 campaign_metagame_dispose_atexit
extern "C" void campaign_metagame_dispose_atexit(void)
{
}

static void campaign_metagame_initialize_medal_counts(s_campaing_metagame_player &player)
{
    if (player.medal_counts_initialized)
        return;
    // Pre-ODST PC checkpoints tracked the legacy styles in this array.
    for (long style = 0; style < NUMBEROF(player.extra); ++style)
        if (style != 2)
            player.medal_counts[style] = (unsigned short)player.extra[style];
    player.medal_counts_initialized = true;
    player.weapon_spree_category = NONE;
    player.last_death_tick = NONE;
    player.boarding_target = NONE;
}

// ODST 0x8239e7d8
// @address 0x218da8 campaign_metagame_update_final_scores
extern "C" void campaign_metagame_update_final_scores(bool apply_time_bonus)
{
    s_campaing_metagame_globals *globals = g_campaing_metagame_globals;
    if (globals && (globals->flags & 2) && !(globals->flags & 4)) {
        float time;
        float total = 0.0f;
        globals->time_multiplier = apply_time_bonus ?
            campaign_metagame_get_time_multiplier(g_campaign_metagame_player_globals.ticks, &time) : 1.0f;
        short player;
        for (player = 0; player < 4; player = (short)(player + 1)) {
            s_campaing_metagame_player *scores =
                &globals->players[player];
            s_campaign_metagame_player_slot *other =
                &g_campaign_metagame_player_globals.slots[player];
            long player_total = 0;
            for (long kind = 0; kind < NUMBEROF(scores->sums); ++kind) {
                long sum = 0;
                for (long category = 0; category < NUMBEROF(scores->values); ++category)
                    sum += scores->values[category][kind];
                scores->sums[kind] = (unsigned short)sum;
                player_total += sum;
            }
            scores->valid = 1;
            scores->total_kills = player_total;
            campaign_metagame_initialize_medal_counts(*scores);
            short medal_total = 0;
            for (unsigned short count : scores->medal_counts)
                medal_total = (short)(medal_total + count);
            scores->extra_total = medal_total;
            int delta = scores->score - other->score + scores->awarded_bonus;
            float rate = globals->time_multiplier;
            scores->scaled = (int)((float)delta * rate);
            total = (float)scores->scaled + total;
        }
        (g_campaing_metagame_globals)->final_score = total;
        (g_campaing_metagame_globals)->flags |= 4;
#if !defined(HALO3_64BIT)
        if (apply_time_bonus)
            campaign_metagame_grant_score_achievements();
#endif
        // PC: not in ODST. That is Halo 3's (its levels' score achievements, Halo 3's 13..21); retail ODST has no
        // score achievements and no such call, and here its indices are ODST's Good Samaritan .. Trading Down, which a
        // level's score above its time curve's threshold would have granted.
    }
}

// The result outlives the map's metagame and Firefight globals.
const s_campaign_metagame_report *campaign_metagame_capture_results(bool apply_time_bonus)
{
    const s_campaing_metagame_globals *globals = g_campaing_metagame_globals;
    if (!globals || !(globals->flags & 2) || g_campaign_metagame_report_captured_for_map)
        return 0;

    campaign_metagame_update_final_scores(apply_time_bonus);
    const game_options &options = tls_game_globals()->options;
    if (apply_time_bonus && game_is_campaign() && !options.survival_mode_enabled &&
        options.campaign_insertion_point == 0 && !game_is_cooperative())
        campaign_metagame_grant_completion_achievements(options);
    s_campaign_metagame_report &report = g_campaign_metagame_last_report;
    report.campaign_id = options.campaign_id;
    report.map_id = options.map_id;
    report.difficulty = options.campaign_difficulty;
    report.insertion_point = options.campaign_insertion_point;
    report.firefight = options.survival_mode_enabled;
    report.primary_skulls = report.firefight ? g_survival_mode_globals->best_primary_skulls : options.primary_skulls;
    report.secondary_skulls = report.firefight ? g_survival_mode_globals->best_secondary_skulls : options.secondary_skulls;
    report.elapsed_ticks = g_campaign_metagame_player_globals.ticks;
    report.player_count = players_get_active_and_in_game_count(true);
    report.waves_started = report.firefight ? g_survival_mode_globals->waves_started : 0;
    report.rounds_started = report.firefight ? g_survival_mode_globals->rounds_started : 0;
    report.sets_started = report.firefight ? g_survival_mode_globals->sets_started : 0;
    report.player_scale = campaign_metagame_get_player_count_scale();
    report.skull_scale = survival_skull_bonus(options.primary_skulls, options.secondary_skulls);
    report.time_multiplier = globals->time_multiplier;
    report.final_score = globals->final_score;
    memcpy(report.players, globals->players, sizeof(report.players));
    g_campaign_metagame_report_valid = true;
    g_campaign_metagame_report_captured_for_map = true;
    return &report;
}

const s_campaign_metagame_report *campaign_metagame_get_last_report()
{
    return g_campaign_metagame_report_valid ? &g_campaign_metagame_last_report : 0;
}

static long campaign_metagame_report_screen_name(const s_campaign_metagame_report &report)
{
    return pregame_lobby_odst_string_id(report.firefight ? 0x100c9 : 0x100c8);
}

#if defined(HALO3_64BIT)
static void campaign_metagame_demand_widget_bitmaps(const s_cache_file_resource_gestalt &gestalt, long index,
    unsigned long (&visited)[625], c_tag_resource_demand_collector &collector)
{
    const auto &dependencies = gestalt.dependencies;
    if (!VALID_INDEX(index, dependencies.count()) || index >= NUMBEROF(visited) * 32)
        return;
    const unsigned long mask = 1u << (index & 31);
    auto &word = visited[index >> 5];
    if (word & mask)
        return;
    word |= mask;
    const auto &dependency = dependencies[index];
    if (dependency.tag.group_tag == 'bitm' && dependency.tag.index != NONE)
    {
        const auto *bitmap = TAG_TRY_AND_GET('bitm', bitmap_group, dependency.tag.index);
        if (bitmap && (bitmap->flags & 0x40) && bitmap->hardware_textures.address)
        {
            const auto *textures = (const s_bitmap_hardware_resource *)bitmap->hardware_textures.address;
            for (long i = 0; i < bitmap->hardware_textures.count; ++i)
            {
                const s_tag_resource resource = { textures[i].handle };
                collector.demand_required_resource(&resource);
                collector.demand_resource(&resource);
            }
        }
    }
    for (long i = 0; i < dependency.child_indices.count(); ++i)
        campaign_metagame_demand_widget_bitmaps(gestalt, dependency.child_indices[i], visited, collector);
}

static void campaign_metagame_demand_screen_bitmaps(const s_cache_file_resource_gestalt &gestalt, long tag_index,
    c_tag_resource_demand_collector &collector)
{
    const auto &dependencies = gestalt.dependencies;
    for (long i = 0; i < dependencies.count(); ++i)
        if (dependencies[i].tag.index == tag_index)
        {
            // UI templates can share children. Walk each reachable dependency once.
            unsigned long visited[625] = {};
            campaign_metagame_demand_widget_bitmaps(gestalt, i, visited, collector);
            break;
        }
}

class c_campaign_report_demand_callback : public c_main_render_demand_callback
{
public:
    c_campaign_report_demand_callback(const s_cache_file_resource_gestalt &gestalt, long screen)
        : c_main_render_demand_callback(global_scenario_index, global_scenario_game_globals_index, global_zone_set_index, false),
          m_gestalt(gestalt), m_screen(screen)
    {
    }

    void demand_callback(long priority, c_tag_resource_demand_collector *collector) override
    {
        c_main_render_demand_callback::demand_callback(priority, collector);
        if (priority != 0)
            return;
        campaign_metagame_demand_screen_bitmaps(m_gestalt, m_screen, *collector);
        const long details = c_window_manager::locate_screen_definition_tag_by_name(pregame_lobby_odst_string_id(0x100ca));
        if (details != NONE)
            campaign_metagame_demand_screen_bitmaps(m_gestalt, details, *collector);
    }

private:
    const s_cache_file_resource_gestalt &m_gestalt;
    long m_screen;
};

extern "C" void main_update_resource_demands(c_tag_resource_cache_new *cache, s_tag_resource_cache_external_access_tables *tables,
    c_tag_resource_demand_callback *callback);

// ODST 0x8239eb08. Pre-demand the selected report and its details in the shell.
static void campaign_metagame_demand_report_assets()
{
    if (!tls_game_globals() || !game_in_progress() || !game_is_ui_shell() || g_campaign_metagame_report_assets_demanded ||
        !g_main_resource_demand_update_enabled || get_current_thread_index() != 1)
        return;
    const auto *report = campaign_metagame_get_last_report();
    auto *manager = get_geometry_runtime_manager();
    if (!report || !manager || !manager->m_header || global_scenario_index == NONE)
        return;
    auto *cache = g_geometry_globals.manager->get_resource_cache();
    const auto *gestalt = manager->get_gestalt();
    if (!cache->m_controller.m_can_predict_optional || !cache->m_incremental_publishing ||
        !tag_resource_cache_is_loaded(&cache->m_page_table) || !gestalt || !gestalt->dependencies.count())
        return;
    const long screen = c_window_manager::locate_screen_definition_tag_by_name(campaign_metagame_report_screen_name(*report));
    if (screen == NONE)
        return;
    c_campaign_report_demand_callback callback(*gestalt, screen);
    s_tag_resource_cache_external_access_tables tables = { &g_geometry_globals.manager->m_external_access, nullptr };
    main_update_resource_demands(cache, &tables, &callback);
    g_campaign_metagame_report_assets_demanded = true;
}
#endif

// ODST 0x8239e9a0
// @address 0x219140 campaign_metagame_handle_game_won
extern "C" void campaign_metagame_handle_game_won(void)
{
    const auto *report = campaign_metagame_get_last_report();
    if (!report || !tls_game_globals())
        return;
    const bool campaign = game_is_campaign();
    if (!campaign && !game_is_ui_shell())
        return;
    if (campaign && (!g_campaign_metagame_report_captured_for_map || !g_campaing_metagame_globals ||
        !(g_campaing_metagame_globals->flags & 2) || (g_campaing_metagame_globals->flags & 8)))
        return;
    if (!game_is_ui_shell())
        g_window_manager.reset_screens();

    long screen = campaign_metagame_report_screen_name(*report);
    if (c_window_manager::locate_screen_definition_tag_by_name(screen) == NONE)
        screen = _string_id_carnage_report;
    if (c_window_manager::locate_screen_definition_tag_by_name(screen) == NONE)
        return;
    void *memory = user_interface_malloc_tracked(sizeof(c_load_screen_message), nullptr, 0);
    if (!memory)
        return;
    user_interface_messaging_post(new (memory) c_load_screen_message(screen, k_any_controller, _console_window, _string_id_top_most));
    if (campaign)
    {
        g_campaing_metagame_globals->flags |= 8;
        const auto simulation = tls_game_globals()->options.game_simulation;
        if (simulation != 2 && simulation != 4)
            game_time_set_pause_reason(true, 8);
    }
}
// @address 0x217bd0 campaign_metagame_get_highest_completed_difficulty
extern "C" long campaign_metagame_get_highest_completed_difficulty(long controller_index)
{
    c_controller_interface *controller = controller_get((e_controller_index)controller_index);
    if (!controller->is_signed_in_to_machine() && !controller->is_unsigned_in_user())
        return -1;

    const c_player_profile_interface *profile = controller->get_player_profile_interface();
    long map_ids[64];
    long map_count = NUMBEROF(map_ids);
    levels_get_campaign_map_ids(1, map_ids, &map_count);
    if (map_count <= 0)
        return NONE;

    const bool has_progression = game_progression_get_map(0) != 0;
    long highest = _campaign_difficulty_level_legendary;
    for (long level = 0; level < map_count; ++level) {
        s_datum map;
        if (levels_try_and_get_datum(g_level_globals.map_levels, map_ids[level], &map)) {
            bool requires_completion = false;
            if (has_progression) {
                for (long index = 0; const s_game_progression_map *entry = game_progression_get_map(index); ++index) {
                    if (entry->campaign_id == 1 && entry->map_id == map.unique_id)
                        requires_completion = (entry->flags & 1) != 0;
                }
            } else {
                // Shell maps can omit gpdt on PC. Use the ODST mission list
                // only for the eligibility check against the actual catalogue.
                for (long mission_id : k_campaign_achievement_maps)
                    if (mission_id == map.unique_id)
                        requires_completion = true;
            }
            if (!requires_completion)
                continue;
        }
        if (!VALID_INDEX(level, NUMBEROF(profile->campaign.map_completed_flags[0])))
            return NONE;
        unsigned char completed = profile->campaign.map_completed_flags[0][level] |
            profile->campaign.map_completed_flags[1][level];
        long difficulty = _campaign_difficulty_level_legendary;
        while (difficulty >= 0 && !(completed & (1 << difficulty)))
            --difficulty;
        if (difficulty < 0)
            return -1;
        if (difficulty < highest)
            highest = difficulty;
    }
    return highest;
}

// @address 0x2187f0 campaign_metagame_try_and_get_kill_definition
extern "C" s_campaign_metagame_damage_definition *campaign_metagame_try_and_get_kill_definition(long object_index)
{
    s_campaign_metagame_damage_definition *result = 0;
    s_object_header *header = object_header_get(object_index);
    long type_0 = header->object_type;
    long type = result ? type_0 : type_0;
    long type_mask = 1 << type;
    if (type_mask & 0x1003) {
        unit_datum *unit = (unit_datum *)header->datum;
        unit_definition *definition = (unit_definition *)tag_get('unit', unit->object.definition_index);
        if (definition->campaign_metagame.count == 1)
            result = (s_campaign_metagame_damage_definition *)definition->campaign_metagame.address;
        if (unit->unit.actor_index != -1) {
            actor_datum *actor_0 = &((actor_datum *)tls_actor_data()->data)[datum_index_to_absolute_index(unit->unit.actor_index)];
            actor_datum *actor = (type_mask & 0x1003) ? actor_0 : actor_0;
            long character_index = actor->character_index;
            if (character_index != -1) {
                character_definition *character = (character_definition *)tag_get('char', character_index);
                for (;;) {
                    if (character->campaign_metagame.count == 1) {
                        result = (s_campaign_metagame_damage_definition *)character->campaign_metagame.address;
                        break;
                    }
                    if (character->parent_character.index == -1)
                        break;
                    character = (character_definition *)tag_get('char', character->parent_character.index);
                }
            }
        }
    } else if (type_mask & 0x800) {
        creature_definition *definition = (creature_definition *)tag_get('crea',
            ((unit_datum *)header->datum)->object.definition_index);
        if (definition->campaign_metagame.count == 1)
            result = (s_campaign_metagame_damage_definition *)definition->campaign_metagame.address;
    } else if (type_mask & 0x400) {
        projectile_definition *definition = (projectile_definition *)tag_get('proj',
            ((unit_datum *)header->datum)->object.definition_index);
        if (definition->campaign_metagame.count == 1)
            result = (s_campaign_metagame_damage_definition *)definition->campaign_metagame.address;
    }
    return result;
}

// 0x2180e8: score a campaign kill for the responsible player and record it in the kill log
static float campaign_metagame_style_multiplier(const s_campaign_metagame_definition *config, long style)
{
    return config->medals[style].multiplier;
}

static __forceinline float campaign_metagame_medal_multiplier(const s_campaign_metagame_definition *config, long medal)
{
    float multiplier = 1.0f;
    multiplier *= VALID_INDEX(medal, config->medals.count()) ? campaign_metagame_style_multiplier(config, medal) : 1.0f;
    if (multiplier == 0.0f)
        multiplier = 1.0f;
    return multiplier;
}
static __forceinline void campaign_metagame_set_points(s_campaing_metagame_player *player, float points)
{
    player->points = (long)points;
    player->timer1 = points > 0.0f ? tls_game_time_globals()->ticks_per_second * 2 : 0;
}

// ODST 0x8239e140. These are damage-reporting categories, including the report's delivery mode.
static long campaign_metagame_weapon_spree_category(unsigned char report)
{
    const long type = report >> 2;
    switch (report & 3)
    {
    case 3:
        switch (type)
        {
        case _damage_reporting_type_banshee:
        case _damage_reporting_type_ghost:
        case _damage_reporting_type_mongoose:
        case _damage_reporting_type_scorpion:
        case _damage_reporting_type_spectre_driver:
        case _damage_reporting_type_warthog_driver:
        case _damage_reporting_type_wraith:
        case _damage_reporting_type_tank:
        case _damage_reporting_type_chopper:
        case _damage_reporting_type_hornet:
        case _damage_reporting_type_mantis:
        case _damage_reporting_type_mauler: return 0;
        }
        break;
    case 1:
        if (type == _damage_reporting_type_sniper_rifle || type == _damage_reporting_type_beam_rifle)
            return 1;
        break;
    case 2:
        if (damage_reporting_type_get_category(type) == _game_results_damage_breakdown_type_grenade)
            return 3;
        if (type == 25)
            return 4;
        if (type == 26)
            return 5;
        break;
    case 0:
        if (type == _damage_reporting_type_sniper_rifle || type == _damage_reporting_type_beam_rifle)
            return 1;
        if (type == _damage_reporting_type_13)
            return 2;
        if (type == 25)
            return 4;
        if (type == 26)
            return 5;
        break;
    }
    return NONE;
}

static void campaign_metagame_achievement_progress(long player_index, long achievement, long count)
{
    const auto *definitions = odst_achievement_definitions();
    if (!definitions || !definitions->address)
        return;
    for (long i = 0; i < definitions->count(); ++i)
    {
        const auto &definition = (*definitions)[i];
        if (definition.achievement != achievement || definition.goal <= 0)
            continue;
        if (count == definition.goal)
            odst_grant_player_achievement(player_index, achievement);
        else if (count < definition.goal)
            odst_chud_post_achievement_progress(player_index, achievement, count);
        break;
    }
}

// ODST 0x8239db38
static void campaign_metagame_count_kill(long player_index, s_campaing_metagame_player &slot,
    const s_campaign_metagame_damage_definition &victim, unsigned char reporting_info)
{
    const long type = reporting_info >> 2;
    if (VALID_INDEX(type, NUMBEROF(slot.weapon_kill_counts)))
    {
        const long count = ++slot.weapon_kill_counts[type];
        switch (type)
        {
        case _damage_reporting_type_spartan_laser:   campaign_metagame_achievement_progress(player_index, 15, count); break;
        case _damage_reporting_type_rocket_launcher: campaign_metagame_achievement_progress(player_index, 16, count); break;
        case _damage_reporting_type_flame_thrower:  campaign_metagame_achievement_progress(player_index, 17, count); break;
        }
    }
    if (VALID_INDEX(victim.category, NUMBEROF(slot.values)) && VALID_INDEX(victim.kind, NUMBEROF(slot.values[0])))
    {
        const long count = ++slot.values[victim.category][victim.kind];
        if (victim.category == 23 && victim.kind == 5)
            campaign_metagame_achievement_progress(player_index, 11, count);
    }
}

// ODST 0x8239dc48
static void campaign_metagame_award_medal(long player_index, long medal_id)
{
    const auto *config = campaign_metagame_scale_block_get();
    if (!campaign_metagame_has_odst_medals(config) || !VALID_INDEX(medal_id, config->medals.count()) ||
        !g_campaing_metagame_globals || !tls_player_data() || !datum_try_and_get(tls_player_data(), player_index))
        return;
    auto *slot = campaign_metagame_try_and_get_owner_slot(g_campaing_metagame_globals, player_index, 1);
    if (!slot)
        return;
    campaign_metagame_initialize_medal_counts(*slot);
    const long count = ++slot->medal_counts[medal_id];
    const auto &medal = config->medals[medal_id];
    if (medal.points > 0)
        campaign_metagame_add_points(player_index, (short)medal.points, *config);
    if (medal_id >= 8 && medal_id <= 16)
        slot->timer0 = medal.uptime;
    if (campaign_metagame_is_firefight() && medal.event_name && !game_is_predicted())
    {
        s_game_engine_event_data event;
        game_engine_initialize_event(12, medal.event_name, &event);
        event.cause_player_index = player_index;
        game_engine_handle_event(&event, false);
    }
    if (medal.uptime > 0 && campaign_metagame_is_enabled())
    {
        player_iterator users;
        users.player_index = player_index;
        users.controller_index = NONE;
        while (player_iterate_output_users(&users))
            if (VALID_INDEX(users.controller_index, 4))
                chud_messaging_post_medal_for_user(users.controller_index, medal_id);
    }
    switch (medal_id)
    {
    case 0:  campaign_metagame_achievement_progress(player_index, 24, count); break;
    case 1:  campaign_metagame_achievement_progress(player_index, 14, count); break;
    case 6:  campaign_metagame_achievement_progress(player_index, 19, count); break;
    case 7:  campaign_metagame_achievement_progress(player_index, 18, count); break;
    case 41: campaign_metagame_achievement_progress(player_index, 20, count); break;
    }
}

// ODST 0x8242eb58. The script passes an object and a short medal index.
void campaign_metagame_award_event_evaluate(short function_index, long thread_index, bool initialize)
{
    long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);
    if (!arguments)
        return;
    if (!game_is_cooperative() && arguments[0] != NONE && VALID_INDEX((short)arguments[1], k_campaign_metagame_medal_count))
        if (const auto *unit = OBJECT_TRY_AND_GET(arguments[0], unit_datum, _object_mask_unit))
            if (unit->unit.player_index != NONE)
                campaign_metagame_award_medal(unit->unit.player_index, (short)arguments[1]);
    hs_return(thread_index, 0);
}

static void campaign_metagame_count_sprees(long player_index, s_campaing_metagame_player &slot,
    const s_odst_campaign_metagame_definition &config, unsigned char reporting_info)
{
    ++slot.kill_spree_count;
    const long category = campaign_metagame_weapon_spree_category(reporting_info);
    if (slot.weapon_spree_category != category)
    {
        slot.weapon_spree_category = (signed char)category;
        slot.weapon_spree_count = 1;
    }
    else
    {
        ++slot.weapon_spree_count;
        if (category != NONE)
        {
            if (slot.weapon_spree_count == config.weapon_spree_thresholds[1])
                campaign_metagame_award_medal(player_index, 24 + category * 2);
            else if (slot.weapon_spree_count == config.weapon_spree_thresholds[0])
                campaign_metagame_award_medal(player_index, 23 + category * 2);
        }
    }
    for (long i = 0; i < NUMBEROF(config.spree_thresholds) && slot.kill_spree_count >= config.spree_thresholds[i]; ++i)
        if (slot.kill_spree_count == config.spree_thresholds[i])
            campaign_metagame_award_medal(player_index, 17 + i);
}

// ODST 0x8239cbc8
bool campaign_metagame_resolve_allied_driver(long gunner_index, s_damage_owner &owner)
{
    const auto *gunner = gunner_index != NONE ? OBJECT_TRY_AND_GET(gunner_index, unit_datum, _object_mask_unit) : nullptr;
    if (!gunner || gunner->unit.actor_index == NONE || gunner->unit.parent_seat_index == NONE ||
        gunner->object.parent_object_index == NONE ||
        unit_seat_test_flag(gunner->object.parent_object_index, gunner->unit.parent_seat_index, _unit_seat_boarding_seat_bit))
        return false;
    const long vehicle_index = object_get_ultimate_parent(gunner->object.parent_object_index);
    if (!OBJECT_TRY_AND_GET(vehicle_index, unit_datum, _object_mask_unit))
        return false;
    const short seat = unit_get_driver_seat(vehicle_index);
    if (seat == NONE)
        return false;
    const long driver_index = unit_seat_get_occupant(vehicle_index, seat);
    const auto *driver = driver_index != NONE ? OBJECT_TRY_AND_GET(driver_index, unit_datum, _object_mask_unit) : nullptr;
    if (!driver || driver->unit.player_index == NONE || !game_team_is_ally(driver->unit.team, gunner->unit.team))
        return false;
    owner.player_index = driver->unit.player_index;
    owner.object_index = driver_index;
    owner.team = driver->unit.team;
    return true;
}

// ODST 0x8239f6d8
static void campaign_metagame_award_assists(long player_index, const player_datum &killer, const unit_datum &victim)
{
    if (killer.unit_index != NONE)
    {
        const long root = object_get_ultimate_parent(killer.unit_index);
        const auto *unit = root != NONE ? OBJECT_TRY_AND_GET(root, unit_datum, _object_mask_unit) : nullptr;
        if (unit && unit->unit.last_vehicle_index != NONE && unit->unit.last_vehicle_index != root)
        {
            const auto *linked = OBJECT_TRY_AND_GET(unit->unit.last_vehicle_index, unit_datum, _object_mask_unit);
            if (linked && linked->unit.player_index != NONE)
                campaign_metagame_award_medal(linked->unit.player_index, 42);
        }
    }
    for (const auto &record : victim.unit.damage_records)
        if (record.player_index != NONE && record.player_index != player_index && record.damage > 0.4f)
            campaign_metagame_award_medal(record.player_index, 42);
}
// Forced deaths reach the PC scoring hook with the direct player-only history lookup.
static long campaign_metagame_forced_death_attacker(const unit_datum &victim, const s_damage_owner &owner)
{
    if (victim.object.damage_owner.player_index != NONE || victim.object.damage_owner.object_index != owner.object_index)
        return owner.player_index;

    const unsigned long now = game_time_get();
    unsigned long direct_age = 1024;
    unsigned long best_age = 1024;
    long direct_player = NONE;
    long best_player = NONE;
    for (const auto &record : victim.unit.damage_records)
    {
        const unsigned long age = now - record.time;
        if (record.player_index != NONE && age < direct_age)
        {
            direct_age = age;
            direct_player = record.player_index;
        }
        if (age >= best_age)
            continue;
        s_damage_owner candidate = {};
        candidate.player_index = record.player_index;
        if (candidate.player_index != NONE || campaign_metagame_resolve_allied_driver(record.object_index, candidate))
        {
            best_age = age;
            best_player = candidate.player_index;
        }
    }
    return owner.player_index == direct_player ? best_player : owner.player_index;
}

static void campaign_metagame_check_stunning(long player_index, const unit_datum &victim)
{
    const long vehicle = victim.unit.parent_seat_index != NONE ? victim.object.parent_object_index : victim.unit.last_vehicle_index;
    if (vehicle != NONE)
        if (const auto *unit = OBJECT_TRY_AND_GET(vehicle, unit_datum, _object_mask_vehicle))
            if (unit->unit.stun_ticks > 0)
                odst_grant_player_achievement(player_index, 45);
}

enum
{
    _campaign_metagame_boarding_ground_medal = 1 << 1,
    _campaign_metagame_boarding_air_medal = 1 << 2,
    _campaign_metagame_vision_medal = 1 << 3,
    _campaign_metagame_kill_counted = 1 << 7
};

static void campaign_metagame_queue_kill(long player_index, const player_datum &player, const unit_datum &killer,
    long victim_index, const unit_datum *victim, const s_campaign_metagame_damage_definition &definition,
    const s_odst_campaign_metagame_definition &config, long medal, unsigned char reporting_info)
{
    auto *globals = g_campaing_metagame_globals;
    if (globals->event_count >= NUMBEROF(globals->events))
        return;
    auto *slot = campaign_metagame_try_and_get_owner_slot(globals, player_index, 1);
    if (!slot)
        return;

    campaign_metagame_initialize_medal_counts(*slot);
    auto &event = globals->events[globals->event_count++];
    event = {};
    event.definition = definition;
    event.player_index = player_index;
    event.time = game_time_get();
    event.style = (signed char)medal;
    event.special_medals = _campaign_metagame_kill_counted;
    event.emp_medal = victim && victim->unit.emp_shield_stun_ticks > 0;
    for (const auto &boarded : globals->boarded_units)
        if (boarded.object_index == victim_index && event.time < boarded.end_tick)
        {
            event.special_medals |= boarded.medal == 39 ? _campaign_metagame_boarding_ground_medal : _campaign_metagame_boarding_air_medal;
            event.emp_medal = false;
            break;
        }
    if (killer.unit.m_unit_flags.test(_unit_flag_vision_mode))
        event.special_medals |= _campaign_metagame_vision_medal;

    campaign_metagame_count_kill(player_index, *slot, definition, reporting_info);
    if (victim)
        campaign_metagame_award_assists(player_index, player, *victim);
    campaign_metagame_award_medal(player_index, medal);
    if (medal == 1 && (reporting_info >> 2) == _damage_reporting_type_magnum_pistol)
        campaign_metagame_achievement_progress(player_index, 23, ++slot->magnum_headshot_count);
    if (event.emp_medal)
        campaign_metagame_award_medal(player_index, 7);
    if (event.special_medals & _campaign_metagame_boarding_ground_medal)
        campaign_metagame_award_medal(player_index, 39);
    if (event.special_medals & _campaign_metagame_boarding_air_medal)
        campaign_metagame_award_medal(player_index, 40);
    if (event.special_medals & _campaign_metagame_vision_medal)
        campaign_metagame_award_medal(player_index, 41);
    campaign_metagame_count_sprees(player_index, *slot, config, reporting_info);
}

// ODST 0x8239d0f8 and 0x8239d27c: a betrayal counts its victim's category and kind in a byte table that the report's
// infantry and vehicle betrayal pages show.
static void campaign_metagame_count_casualty(s_campaing_metagame_player &slot, const s_campaign_metagame_damage_definition *victim)
{
    if (victim && VALID_INDEX(victim->category, NUMBEROF(slot.casualties)) &&
        VALID_INDEX(victim->kind, NUMBEROF(slot.casualties[0])) && slot.casualties[victim->category][victim->kind] < 0xff)
        ++slot.casualties[victim->category][victim->kind];
}

// ODST 0x8239cd10
// @address 0x2180e8 campaign_metagame_handle_kill
extern "C" void campaign_metagame_handle_kill(
    long object_index, long player_index, long damage_owner_index, int owner_team, unsigned char damage_flags, float, bool)
{
    const auto *config = campaign_metagame_scale_block_get();
    auto *globals = g_campaing_metagame_globals;
    if (!game_is_campaign() || !globals || (globals->flags & 1) || !campaign_metagame_has_odst_medals(config))
        return;

    const auto &odst_config = *static_cast<const s_odst_campaign_metagame_definition *>(config);
    const auto *victim = OBJECT_TRY_AND_GET(object_index, unit_datum, _object_mask_unit);
    const auto *creature = victim ? nullptr : OBJECT_TRY_AND_GET(object_index, creature_datum, _object_mask_creature);
    if (!victim && !creature)
        return;

    s_damage_owner owner;
    owner.set(damage_owner_index, player_index, owner_team);
    if (!campaign_metagame_resolve_allied_driver(damage_owner_index, owner) && victim)
    {
        const auto *vehicle = victim->object.object_type == _object_type_vehicle ?
            reinterpret_cast<const vehicle_datum *>(victim) : nullptr;
        const unsigned char forced_death_report = vehicle ? vehicle->vehicle.self_destruct_reporting_info : 0;
        if (damage_flags == 0 || damage_flags == forced_death_report)
            owner.player_index = campaign_metagame_forced_death_attacker(*victim, owner);
    }
    player_index = owner.player_index;
    const auto *player = player_index != NONE ? (const player_datum *)datum_try_and_get(tls_player_data(), player_index) : nullptr;
    const long killer_unit = player ? (player->unit_index != NONE ? player->unit_index : player->dead_unit_index) : NONE;
    const auto *killer = killer_unit != NONE ? OBJECT_TRY_AND_GET(killer_unit, unit_datum, _object_mask_unit) : nullptr;
    const long medal = campaign_metagame_compute_medal(damage_flags);
    const bool firefight = campaign_metagame_is_firefight();
    const long victim_player = victim ? victim->unit.player_index : NONE;
    const auto *definition = campaign_metagame_try_and_get_kill_definition(object_index);

    if (killer)
    {
        const e_game_team team = victim ? victim->unit.team : (e_game_team)creature->creature.team;
        const bool enemy = game_team_is_enemy(killer->unit.team, team) && !game_team_is_ally(killer->unit.team, team);
        if (definition && victim && (enemy || team == _game_team_none))
            campaign_metagame_check_stunning(player_index, *victim);
        if (definition && (enemy || team == _game_team_none) && (!(definition->flags & 1) || enemy))
            campaign_metagame_queue_kill(player_index, *player, *killer, object_index, victim, *definition, odst_config, medal, damage_flags);
        else if (victim && !enemy && team != _game_team_none)
        {
            auto *slot = campaign_metagame_try_and_get_owner_slot(globals, player_index, 1);
            if (slot && victim_player != NONE && victim_player != player_index)
            {
                const float scale = campaign_metagame_quantize_scale(
                    campaign_metagame_get_score_scale() * campaign_metagame_medal_multiplier(config, medal));
                const float points = scale * config->betrayal_points;
                campaign_metagame_set_points(slot, points);
                campaign_metagame_update_player_score(player_index, points);
                if (auto *record = campaign_metagame_try_and_get_player_slot(&g_campaign_metagame_player_globals, player_index, 1))
                    ++record->betrayals;
                if (auto *record = campaign_metagame_try_and_get_player_slot(&g_campaign_metagame_player_globals, victim_player, 1))
                    ++record->deaths;
                campaign_metagame_count_casualty(*slot, definition);
            }
            else if (slot && victim_player == NONE && victim->unit.actor_index != NONE)
            {
                ++slot->ai_kills;
                if (definition)
                {
                    campaign_metagame_count_casualty(*slot, definition);
                    const float points = campaign_metagame_quantize_scale(campaign_metagame_get_score_scale()) * abs(definition->score);
                    campaign_metagame_set_points(slot, points);
                    campaign_metagame_update_player_score(player_index, points);
                }
            }
        }

    }

    if (firefight && player && player->unit_index == NONE && victim && victim->unit.actor_index != NONE)
    {
        auto *slot = campaign_metagame_try_and_get_owner_slot(globals, player_index, 1);
        if (slot && slot->last_death_tick != NONE &&
            (game_time_get() - slot->last_death_tick) * game_tick_length() > odst_config.post_death_medal_delay)
            campaign_metagame_award_medal(player_index, 38);
    }

    if (victim_player != NONE && (player_index == NONE || player_index == victim_player))
    {
        auto *slot = campaign_metagame_try_and_get_owner_slot(globals, victim_player, 1);
        auto *record = campaign_metagame_try_and_get_player_slot(&g_campaign_metagame_player_globals, victim_player, 1);
        if (slot && record)
        {
            if (!firefight)
            {
                const float scale = campaign_metagame_quantize_scale(
                    campaign_metagame_get_score_scale() * campaign_metagame_medal_multiplier(config, medal));
                const float points = scale * config->suicide_points;
                campaign_metagame_set_points(slot, points);
                campaign_metagame_update_player_score(victim_player, points);
            }
            campaign_metagame_reset_sprees(*slot);
            slot->last_death_tick = game_time_get();
            ++record->deaths;
        }
    }
}

// 0x118e90: the owner slot as the kill scoring sees it.

#define BIT_VECTOR_TEST_FLAG(vector, index) (((vector)[(index) >> 5] & (1 << ((index) & 31))) != 0)
#define BIT_VECTOR_SET_FLAG(vector, index, value) \
    ((value) ? ((vector)[(index) >> 5] |= (1 << ((index) & 31))) : ((vector)[(index) >> 5] &= ~(1 << ((index) & 31))))

bool campaign_metagame_finished(void)
{
    bool result = false;
    s_campaing_metagame_globals *globals = g_campaing_metagame_globals;
    if (globals && (globals->flags & 2))
        result = ((unsigned long)globals->flags >> 3) & 1;
    return result;
}

// Retail 0x822d9fe8 publishes the touch before running the terminal's script. The script can remove the device.
static void pda_touch_terminal(long index, long unit_index, bool held)
{
    s_odst_arg_device *device = (s_odst_arg_device *)object_try_and_get_and_verify_type(index, _object_mask_arg_device);
    if (!device)
        return;
    short script = held ? device->hold_script : device->tap_script;
    device->last_unit = unit_index;
    device->last_tick = game_time_get();
    if ((unsigned short)script < global_scenario->scripts.count) {
        const s_hs_script_definition *scripts = (const s_hs_script_definition *)global_scenario->scripts.address;
        hs_runtime_evaluate(scripts[script].root_expression, false, true);
    }
    device = (s_odst_arg_device *)object_try_and_get_and_verify_type(index, _object_mask_arg_device);
    if (device && device->position_group_index != NONE && (device->arg_flags & 3) != 3 &&
        device_group_set_desired_value(index, device->position_group_index, 1.0f))
        device->arg_flags |= 1;
}

static long pda_find_terminal(long unit_index)
{
    const unit_datum *unit = (const unit_datum *)object_try_and_get_and_verify_type(unit_index, _object_mask_unit);
    if (!unit || unit->object.parent_object_index != NONE)
        return NONE;
    const float radius = unit->object.bounding_radius + 0.5f;
    long nearby[32];
    short count = objects_in_sphere(0, _object_mask_arg_device, &unit->object.location,
        &unit->object.bounding_center, radius, nearby, NUMBEROF(nearby));
    if (!count)
        return NONE;
    real_point3d eye;
    unit_get_camera_position(unit_index, &eye);
    float best_distance = 0;
    long best = NONE;
    for (short i = 0; i < count; ++i) {
        const s_odst_arg_device *device = (const s_odst_arg_device *)object_get(nearby[i]);
        if ((device->device_flags & 2) || (device->power_group_index != NONE && device->power <= 0))
            continue;
        float dx = device->bounding_center.x - eye.x, dy = device->bounding_center.y - eye.y, dz = device->bounding_center.z - eye.z;
        float distance = dx*dx + dy*dy + dz*dz;
        if ((best == NONE || distance < best_distance) &&
            fast_vector_intersects_sphere(&eye, &unit->unit.aiming_vector, &device->bounding_center, device->bounding_radius)) {
            best = nearby[i];
            best_distance = distance;
        }
    }
    return best;
}

static void pda_update_terminal(s_pda_player_state &state, const player_datum &player)
{
    long user = player_mapping_globals->player_input_user_mapping[(unsigned short)state.player_index];
    bool down, held, busy;
    if ((unsigned long)user < 4 && player_training_globals) {
        const player_action &action = player_training_globals->entries[user].current_action;
        down = (action.action_flags & 1) != 0;
        held = (action.action_flags & 2) != 0;
        busy = action.action_context.interaction.type != 0;
    } else {
        // player_prepare_action records the remote player's action button on the authoritative player datum.
        down = (player.previous_triggers & 1) && !(player.flags & 16);
        if (down && !state.arg_pressed)
            state.arg_pressed_at = game_time_get();
        held = down && global_game_globals->player_control.address &&
            game_ticks_to_seconds((float)(game_time_get() - state.arg_pressed_at)) >=
                global_game_globals->player_control.begin()->minimum_hold_time;
        busy = false;
        if (player.unit_index != NONE && (down || state.arg_target != NONE)) {
            s_player_action_context context;
            player_find_action_context(state.player_index, &context);
            busy = context.interaction.type != 0;
        }
    }
    if (player.unit_index == NONE || state.active || busy) {
        state.arg_target = NONE;
    } else if (down && !state.arg_pressed) {
        state.arg_target = pda_find_terminal(player.unit_index);
        state.arg_held = false;
    }
    if (state.arg_target != NONE && !state.arg_held && (!down || held)) {
        if (pda_find_terminal(player.unit_index) == state.arg_target)
            pda_touch_terminal(state.arg_target, player.unit_index, down);
        state.arg_held = true;
    }
    if (!down)
        state.arg_target = NONE;
    state.arg_pressed = down;
}

static void survival_update_respawn(s_pda_player_state &state, player_datum &player)
{
    if (!(player.flags & 1) || (player.flags & 2))
        return;
    if (player.unit_index != NONE) {
        state.has_spawned = true;
        state.respawn_at = NONE;
        return;
    }
    if (!state.has_spawned || (player.flags & ((1 << 3) | (1 << 13))))
        return;
    // The campaign co-op queue otherwise requires a living teammate. Firefight can respawn at an insertion.
    player.coop_respawn_pending = false;
    if (game_globals->lost) {
        state.respawn_at = NONE;
        return;
    }
    const bool iron = (game_globals->options.primary_skulls & 1) != 0;
    bool forced = (player.flags & (1 << 17)) != 0;
    if (!forced && (iron || g_survival_mode_globals->lives <= 0)) {
        state.respawn_at = NONE;
        return;
    }
    const s_survival_globals_definition *settings = TAG_TRY_AND_GET('smdt', s_survival_globals_definition,
        global_game_globals->survival_globals.index);
    if (!settings)
        return;
    long now = game_time_get();
    if (forced)
        state.respawn_at = now;
    else if (state.respawn_at == NONE)
        state.respawn_at = now + game_seconds_to_ticks_round(settings->respawn_seconds);
    long remaining = state.respawn_at - now;
    long rate = tls_game_time_globals()->ticks_per_second;
    long sound = remaining == 1 ? settings->respawn_sound.index :
        (remaining > 0 && remaining <= 3*rate && !(remaining % rate) ? settings->countdown_sound.index : NONE);
    if (sound != NONE && player_get_first_output_user(state.player_index) != NONE)
        unspatialized_impulse_sound_new(sound, 1.0f);
    if (remaining <= 0 && player_spawn(state.player_index, 0, 0)) {
        if (!forced && !iron && g_survival_mode_globals->lives > 0)
            --g_survival_mode_globals->lives;
        player.flags &= ~(1u << 17);
        state.respawn_at = NONE;
    }
}

static void odst_campaign_update()
{
    if (!global_scenario || !g_odst_map_state || !player_data || !game_is_campaign() || !game_is_authoritative())
        return;
    bool survival = game_globals->options.survival_mode_enabled;
    if (survival && g_odst_map_state->bonus_timer_running && g_odst_map_state->bonus_timer > 0)
        --g_odst_map_state->bonus_timer;
    if (survival && g_odst_map_state->bonus_timer_visible)
        g_odst_map_state->bonus_score = survival_team_score() - g_odst_map_state->bonus_start_score;
    if (!survival && !global_scenario->alternate_reality_devices.count)
        return;
    for (long i = data_next_index(player_data, NONE); i != NONE; i = data_next_index(player_data, i)) {
        s_pda_player_state *state = pda_get_player(i);
        if (!state)
            continue;
        player_datum *player = (player_datum *)datum_get(player_data, i);
        if (survival)
            survival_update_respawn(*state, *player);
        else if (player_mapping_globals)
            pda_update_terminal(*state, *player);
    }
}

static void campaign_metagame_record_boarding(long unit_index, s_campaing_metagame_player &slot,
    const s_odst_campaign_metagame_definition &config)
{
    if (!action_executing(unit_index, _action_vehicle_board))
    {
        slot.boarding_target = NONE;
        return;
    }
    const auto *unit = OBJECT_GET(unit_index, unit_datum, _object_mask_unit);
    const long vehicle = unit->object.parent_object_index;
    if (vehicle == NONE)
        return;
    const auto *seat = unit_get_current_seat(unit_index);
    if (!seat || seat->index == NONE)
        return;
    const long occupant = unit_seat_get_occupant(vehicle, seat->index);
    if (occupant == NONE || occupant == slot.boarding_target || !OBJECT_TRY_AND_GET(occupant, unit_datum, _object_mask_unit))
        return;

    const long root = object_get_ultimate_parent(vehicle);
    if (!OBJECT_TRY_AND_GET(root, unit_datum, _object_mask_vehicle))
        return;
    const unsigned long type_mask = 1u << vehicle_get_type(root);
    const long kind = (type_mask & 0x94) ? 1 : (type_mask & 0x10b) ? 0 : NONE;
    if (kind == NONE)
        return;

    slot.boarding_target = occupant;
    auto &boarded_units = g_campaing_metagame_globals->boarded_units;
    auto *target = &boarded_units[0];
    for (auto &boarded : boarded_units)
    {
        if (boarded.object_index == occupant)
        {
            target = &boarded;
            break;
        }
        if (boarded.end_tick < target->end_tick)
            target = &boarded;
    }
    target->object_index = occupant;
    target->end_tick = game_time_get() + game_seconds_to_ticks_round(config.board_kill_windows[kind]);
    target->medal = 39 + kind;
}

// Observe PC actions that retail tracks at weapon fire, grenade release and seat entry.
static void campaign_metagame_record_player_actions()
{
    if (!g_campaing_metagame_globals || !tls_player_data() || !game_time_initialized())
        return;
    const auto *config = campaign_metagame_scale_block_get();
    const bool firefight = campaign_metagame_is_firefight();
    c_player_in_game_iterator players;
    players.begin();
    while (players.next())
    {
        const auto *player = players.get_datum();
        if (player->unit_index == NONE)
            continue;
        const auto *unit = OBJECT_TRY_AND_GET(player->unit_index, unit_datum, _object_mask_unit);
        if (!unit)
            continue;
        auto *slot = campaign_metagame_try_and_get_owner_slot(g_campaing_metagame_globals, players.get_index(), 1);
        if (!slot)
            continue;
        campaign_metagame_initialize_medal_counts(*slot);
        if (campaign_metagame_has_odst_medals(config))
            campaign_metagame_record_boarding(player->unit_index, *slot, *static_cast<const s_odst_campaign_metagame_definition *>(config));
        if (firefight)
            continue;

        unsigned char actions = 0;
        const long vehicle = unit->unit.parent_seat_index != NONE ? unit->object.parent_object_index : player->last_vehicle_exit_index;
        if (vehicle != NONE && OBJECT_TRY_AND_GET(vehicle, unit_datum, _object_mask_vehicle))
        {
            const auto *definition = campaign_metagame_try_and_get_kill_definition(vehicle);
            if (definition && (definition->category == 14 || definition->category == 15))
                actions |= _campaign_completion_used_forbidden_vehicle;
        }
        for (long weapon_index : unit->unit.weapon_object_indices)
        {
            const auto *weapon = weapon_index != NONE ? OBJECT_TRY_AND_GET(weapon_index, weapon_datum, _object_mask_weapon) : nullptr;
            if (weapon && (unsigned long)(game_time_get() - weapon->game_time_last_fired) <= 1 &&
                (weapon->barrels[0].shot_count || weapon->barrels[1].shot_count))
                actions |= _campaign_completion_fired_weapon;
        }
        if (unit->unit.action.offset > 0 && unit->unit.action.size >= sizeof(s_weapon_action_block))
        {
            const auto *grenade = (const s_weapon_action_block *)object_header_block_get(unit, &unit->unit.action);
            if (grenade->grenade_throw_state == 2 || grenade->grenade_throw_state == 3)
                actions |= _campaign_completion_threw_grenade;
        }
        slot->completion_flags |= actions;
    }
}

// Ages every player's timers, scores the kills whose window has closed, then drops the spent events.
// @address 0x118e90 ?campaign_metagame_update@@YAXXZ
void campaign_metagame_update()
{
#if defined(HALO3_64BIT)
    campaign_metagame_demand_report_assets();
#endif
    odst_campaign_update();
    if (tls_game_globals() && game_is_campaign() && game_is_authoritative())
        campaign_metagame_record_player_actions();
    if (campaign_metagame_finished())
        return;
    s_campaing_metagame_globals *globals = g_campaing_metagame_globals;
    if (!globals || !(globals->flags & 2) || (globals->flags & 4))
        return;
    s_campaign_metagame_definition *config = (s_campaign_metagame_definition *)campaign_metagame_scale_block_get();
    if (game_is_campaign() && campaign_metagame_has_odst_medals(config)) {
        long time = game_time_get();
        long cutoff = campaign_metagame_seconds_to_ticks_round(config->window_seconds);
        short remaining[256];
        unsigned long seen[8];
        memset(seen, 0, sizeof(seen));
        unsigned long removed[8];
        memset(removed, 0, sizeof(removed));
        c_data_iterator<player_datum> iterator;
        iterator.begin((s_data_array *)tls_player_data());
        if (!(globals->flags & 1))
            g_campaign_metagame_player_globals.ticks++;
        while (iterator.next()) {
            s_campaing_metagame_player *slot = campaign_metagame_try_and_get_owner_slot(
                g_campaing_metagame_globals, iterator.get_index(), 1);
            if (!slot)
                continue;
            bool expired = false;
            long count = 0;
            if (slot->timer0 > 0)
                --slot->timer0;
            if (slot->timer1 > 0)
                --slot->timer1;
            if (slot->timer2 > 0)
                --slot->timer2;
            campaign_metagame_try_and_get_player_slot(&g_campaign_metagame_player_globals, iterator.get_index(), 1);
            for (long i = 0; i < g_campaing_metagame_globals->event_count; ++i) {
                s_campaing_metagame_damage_event &event = g_campaing_metagame_globals->events[i];
                if (g_campaing_metagame_globals->events[i].player_index == iterator.get_index()) {
                    if (!BIT_VECTOR_TEST_FLAG(seen, i)) {
                        BIT_VECTOR_SET_FLAG(seen, i, true);
                        ++count;
                    }
                    if (event.time < time - cutoff || event.time > time)
                        expired = true;
                }
            }
            slot->pending = 0;
            long multikill = NONE;
            if (count >= config->minimum_kills) {
                const s_odst_campaign_metagame_definition *odst_cfg = (const s_odst_campaign_metagame_definition *)config;
                for (long i = NUMBEROF(odst_cfg->multikill_thresholds) - 1; i >= 0; --i) {
                    if (count >= odst_cfg->multikill_thresholds[i]) {
                        multikill = 8 + i;
                        break;
                    }
                }
            }
            const float base = multikill != NONE ? config->medals.begin()[multikill].multiplier : 0.0f;
            if (expired && count >= config->minimum_kills) {
                campaign_metagame_award_medal(iterator.get_index(), multikill);
                if (tls_actor_globals()->enabled) {
                    player_datum *record = &((player_datum *)tls_player_data()->data)[datum_index_to_absolute_index(iterator.get_index())];
                    c_dialogue_event event(126, record->unit_index, -1, -1, -1, 0);
                    ai_dialogue_event(&event);
                }
            }
            for (long i = 0; i < g_campaing_metagame_globals->event_count; ++i) {
                s_campaing_metagame_damage_event &event = g_campaing_metagame_globals->events[i];
                if (g_campaing_metagame_globals->events[i].player_index == iterator.get_index()) {
                    float multiplier = base;
                    long style = event.style;
                    if (VALID_INDEX(style, config->medals.count()))
                        multiplier += config->medals.begin()[style].multiplier;
                    const long special_medal = (event.special_medals & _campaign_metagame_boarding_air_medal) ? 40 :
                        (event.special_medals & _campaign_metagame_boarding_ground_medal) ? 39 : event.emp_medal ? 7 : NONE;
                    if (special_medal != NONE)
                        multiplier += config->medals[special_medal].multiplier;
                    if (event.special_medals & _campaign_metagame_vision_medal)
                        multiplier += config->medals[41].multiplier;
                    if (multiplier == 0.0f)
                        multiplier = 1.0f;
                    if (expired && !(event.special_medals & _campaign_metagame_kill_counted) &&
                        VALID_INDEX(event.category, NUMBEROF(slot->values)) &&
                        VALID_INDEX(event.kind, NUMBEROF(slot->values[0])))
                        slot->values[event.category][event.kind]++;
                    const float scale = campaign_metagame_get_score_scale();
                    const long score = campaign_metagame_score_kill(scale * multiplier, event.score);
                    if (expired) {
                        slot->awarded_bonus += score;
                        slot->score_balance += score;
                        const long base_points = campaign_metagame_score_kill(scale, event.score);
                        slot->bonus_difference += score - base_points;
                        BIT_VECTOR_SET_FLAG(removed, i, true);
                    } else {
                        slot->pending = score + slot->pending;
                    }
                }
            }
        }
        s_campaing_metagame_globals *metagame = g_campaing_metagame_globals;
        long event_count = metagame->event_count;
        long retained = 0;
        for (long i = 0; i < event_count; ++i) {
            if (!BIT_VECTOR_TEST_FLAG(seen, i))
                BIT_VECTOR_SET_FLAG(removed, i, true);
            if (!BIT_VECTOR_TEST_FLAG(removed, i))
                remaining[retained++] = (short)i;
        }
        for (long i = 0; i < retained; ++i)
            metagame->events[i] = metagame->events[remaining[i]];
        metagame->event_count = retained;
    }
}

t_restricted_allocation_manager<3, static_cast<void (*)(void *)>(0), static_cast<void (*)(void *)>(0),
    &__tls_set_g_campaing_metagame_allocator> g_campaing_metagame_allocator;

// @address 0x11df6c4 g_campaing_metagame_globals
__declspec(thread) s_campaing_metagame_globals *g_campaing_metagame_globals;
