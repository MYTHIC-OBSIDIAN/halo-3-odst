// probe only: Halo 3: ODST script data on the Halo 3 HaloScript runtime (see hs/hs_odst_translation.h).
//
// An ODST scenario's syntax nodes, scripts and globals carry ODST function indices, external global indices and value
// types. hs_odst_translate_scenario runs once per load from scenario_tags_fixup, after the cache is byte swapped and
// before any script is initialized or run, and rewrites them to Halo 3's numbering:
//   - value types: ODST inserts primary_skull / secondary_skull at 65 / 66, so ODST 67.. are Halo 3 65..; the two
//     skull types become short integers (Halo 3 has no skull enum);
//   - function calls: through k_hs_odst_function_map. Functions Halo 3 has no equivalent of map past Halo 3's 1465
//     onto hs_odst_function_stubs: they evaluate their arguments and return 0 (NONE for object types), except the
//     few implemented below;
//   - string id constants: into Halo 3's string numbering, as the tag conversion does for tag fields;
//   - external global references: through k_hs_odst_external_global_map (an unmapped one keeps its index and is
//     reported: no mainmenu script reads one).
#include "game/odst_arg_device.h"
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <xtl.h>
#include "cseries/cseries.h"
#include "cseries/bit_operations.h"
#include "tag_files/tag_types.h"
#include "scenario/scenario_tag.h"
#include "hs/hs.h"
#include "ai/actors.h"
#include "ai/actor_datum.h"
#include "ai/actor_globals.h"
#include "ai/squad_data.h"
#include "ai/squad_types.h"
#include "ai/squad_iterator_types.h"
#include "ai/ai_script.h"
#include "game/odst_tls_globals.h"
#include "game/game_time.h"
#include "game/game.h"
#include "effects/player_effects.h"
#include "game/players.h"
#include "interface/user_interface.h"
#include "interface/user_interface_shared_globals.h"
#include "interface/chud/chud_messaging.h"
#include "interface/chud/chud.h"
#include "interface/chud/chud_globals_definitions.h"
#include "scenario/scenario_cutscene_flag.h"
#include <math.h>
#include "hs/hs_runtime.h"
#include "hs/hs_function_definition.h"
#include "hs/hs_macro_function.h"
#define HS_ODST_TABLES_MAPS
#include "hs/hs_odst_translation.h"
#include "memory/data.h"
#include "game/player_data.h"
#include "game/players_global_data.h"
#include "game/players_globals_types.h"
#include "game/player_control.h"
#include "game/player_control_deterministic_globals.h"
#include "game/player_control_types.h"
#include "game/player_types.h"
#include "input/input_abstraction.h"
#include "input/input_abstraction_types.h"
// port/data/string_id_map.h
extern "C" unsigned int port_string_id_translate(unsigned int odst_string_id);

#include "camera/camera_scripting.h"
#include "camera/cinematic_scene_types.h"
#include "cutscene/cinematics.h"
#include "game/game_globals.h"
#include "game/game_time_inline.h"
#include "game/player_mapping_globals.h"
#include "game/player_mapping_types.h"
#include "hs/hs_value_types.h"
#include "interface/chud/chud_user_data_types.h"
#include "scenario/scenario_cutscene_title_types.h"
#include "text/string_list_strings.h"
#include "game/game_globals_storage.h"
#include "simulation/simulation.h"
#include "tag_files/tag_groups.h"
#include "hs/hs_unit_seats.h"
#include "interface/user_interface_objectives.h"
#include "memory/data_absolute_index.h"
#include "objects/objects.h"
#include "objects/object_header.h"
#include "objects/object_placement_globals.h"
#include "objects/object_runtime_globals_types.h"
#include "objects/object_lifecycle.h"
#include "scenario/scenario_objects.h"
#include "scenario/scenario_object_name_types.h"
#include "hs/hs_types.h"
#include "render/render_objects_static_lighting.h"
#include "scenario/scenario.h"
#include "scenario/scenario_object_names.h"
#include "scenario/scenario_runtime_symbols.h"
#include "units/unit_seat_source.h"
#include "units/unit_types.h"
#include "units/unit_scripting.h"
#include "units/vehicle_datum.h"
#include "ai/objectives.h"
#include "camera/director.h"
#include "effects/player_effect_tls.h"
#include "effects/rumble_globals_types.h"
#include "game/campaign_metagame.h"
#include "game/campaign_metagame_globals.h"
#include "interface/chud/chud_scripting_globals_types.h"
#include "items/equipment_globals.h"
#include "objects/lights.h"
#include "objects/object_flags.h"
#include "sound/game_sound.h"

// src/blamlibxbox/campaign_metagame.cpp
extern "C" s_campaign_metagame_damage_definition *campaign_metagame_try_and_get_kill_definition(long object_index);
extern "C" long odst_player_get_kills_by_type(long player_index, long category, long kind);
extern "C" void odst_grant_player_achievement(long player_index, long achievement);
extern "C" void odst_chud_set_object_marker(long object_index, string_id label, bool visible, float offset);
extern "C" void odst_chud_post_achievement_progress(long player_index, long achievement, long current);
extern "C" void odst_chud_lives_awarded(long count);
extern "C" void odst_chud_display_pda_message(long user_index, long type, string_id message, long parameter);
extern "C" void odst_atmosphere_fog_override_fade(long palette, float amount, float seconds);
extern "C" void odst_cinematic_set_user_input_constraints(long cinematic, long scene, long shot, long constraint);
extern "C" void odst_object_set_vision_mode_disabled(long object_index, bool disabled);
extern "C" void odst_ai_squad_patrol_set_objective_disallowed(long objective_index, bool disallowed);
extern "C" void odst_ai_grunt_kamikaze(long ai_index);
extern "C" void odst_ai_set_player_dialogue_enabled(bool enabled);
extern "C" void odst_ai_set_fast_and_dumb(bool enabled);

extern "C" void hs_objects_delete_by_name_in_table(int folder, s_tag_block *placements, void *unused, long stride);
struct s_model_customization_region;
void object_choose_variant(long object_index, long variant_name);
void object_choose_initial_permutation(long object_index, long region_mask, s_model_customization_region *regions, long region_count);

// Shared retail evaluator for ai_vehicle_get_from_starting_location and ai_vehicle_get_from_spawn_point.
void ai_vehicle_get_from_starting_location_evaluate(short function_index, long thread_index, bool initialize);

void player_control_set_player_input_scale(long player_index, float value, float duration);

void cs_move_towards_point_evaluate(short function_index, long thread_index, bool initialize);
void vs_move_towards_point_evaluate(short function_index, long thread_index, bool initialize);

namespace {

enum
{
    k_odst_type_primary_skull = 65,
    k_odst_type_secondary_skull = 66,
    k_h3_type_short_integer = 7,
    k_odst_type_count = 85,
};

short hs_odst_type(short type)
{
    if (type < k_odst_type_primary_skull || type >= k_odst_type_count)
        return type;
    if (type <= k_odst_type_secondary_skull)
        return k_h3_type_short_integer;
    return (short)(type - 2);
}

void hs_odst_empty_evaluate(short, long thread_index, bool)
{
    hs_return(thread_index, 0);
}

void hs_odst_stub_evaluate(short function_index, long thread_index, bool initialize)
{
    if (hs_macro_function_evaluate(function_index, thread_index, initialize))
        hs_return(thread_index, 0);
}

void hs_odst_stub_none_evaluate(short function_index, long thread_index, bool initialize)
{
    if (hs_macro_function_evaluate(function_index, thread_index, initialize))
        hs_return(thread_index, NONE);
}

// player_get (ODST 0x82421940): the unit of the index'th player in player-data order, NONE past the last player.
void hs_odst_player_get_evaluate(short function_index, long thread_index, bool initialize)
{
    long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);
    if (!arguments)
        return;
    long wanted = arguments[0];
    long unit_index = NONE;
    long ordinal = 0;
    for (long player_index = data_next_index(player_data, NONE); player_index != NONE;
         player_index = data_next_index(player_data, player_index), ordinal++) {
        if (ordinal == wanted) {
            unit_index = ((player_datum *)datum_get(player_data, player_index))->unit_index;
            break;
        }
    }
    hs_return(thread_index, unit_index);
}

void hs_odst_suppress_placement(e_object_type type, short placement)
{
    if (VALID_INDEX(type, k_odst_object_type_count) && VALID_INDEX(placement, object_type_definition_get(type)->maximum_placement_count))
        g_object_placement_globals_address->suppressed.set(g_scenario_object_offsets[type] + placement, true);
}

// A zone switch on PC can finish placing objects after the script has run. Preserve a literal scenario name
// when its cast to a live object yields NONE, using retail's unplaced-name suppression (0x82466c70).
void hs_odst_suppress_unplaced_name(long thread_index)
{
    const hs_thread *thread = datum_get<hs_thread>(g_hs_thread_deterministic_data, thread_index);
    const hs_stack_frame *frame = (const hs_stack_frame *)(thread->stack + thread->stack_offset);
    const hs_syntax_node *call = datum_get<hs_syntax_node>(g_hs_syntax_data, frame->expression_index);
    const hs_syntax_node *function = datum_get<hs_syntax_node>(g_hs_syntax_data, call->value);
    const hs_syntax_node *argument = datum_get<hs_syntax_node>(g_hs_syntax_data, function->next_node_index);
    if ((argument->flags & 5) != 1 || argument->constant_type < _hs_type_object_name ||
        argument->constant_type > _hs_type_effect_scenery_name || !VALID_INDEX(argument->short_value, global_scenario->object_names.count))
        return;
    const s_scenario_object_name *names = (const s_scenario_object_name *)global_scenario->object_names.address;
    const s_scenario_object_name &name = names[argument->short_value];
    hs_odst_suppress_placement(name.object_type, name.placement_index);
}

// ODST object_destroy (0x824443e8) suppresses scenario placements before deletion (0x82465f60).
void hs_odst_object_destroy_evaluate(short function, long thread, bool initialize)
{
    long *args = hs_macro_function_evaluate(function, thread, initialize);
    if (!args)
        return;
    long index = args[0];
    if (index == NONE) {
        hs_odst_suppress_unplaced_name(thread);
    } else if (!object_is_or_contains_player(index)) {
        const object_datum *object = object_get(index);
        if ((unsigned long)object->object_identifier.get_source() < 2)
            hs_odst_suppress_placement(object->object_identifier.get_type(), object->scenario_datum_index);
        object_delete(index);
    }
    hs_return(thread, 0);
}

void hs_odst_folder_placements(long folder, bool create, s_tag_block *placements, s_tag_block *palette, long stride)
{
    // The existing table operation preserves occupied vehicles and carried items.
    if (!create)
        hs_objects_delete_by_name_in_table(folder, placements, palette, stride);
    for (long i = 0; i < placements->count; ++i) {
        const s_scenario_object *entry = (const s_scenario_object *)((const char *)placements->address + i * stride);
        if (entry->editor_folder != folder)
            continue;
        e_object_type type = entry->object_identifier.get_type();
        if (!VALID_INDEX(type, k_odst_object_type_count) || !VALID_INDEX(i, object_type_definition_get(type)->maximum_placement_count))
            continue;
        long first = object_globals->first_name_index[type];
        if (first != NONE && object_globals->object_indices[first + i] != NONE)
            continue;
        g_object_placement_globals_address->suppressed.set(g_scenario_object_offsets[type] + i, !create);
        if (create) {
            objects_garbage_collection();
            long object = object_new_from_scenario_internal(type, (short)i, entry, palette, NONE, true, false, false);
            // Retail cleans up unnamed startup placements outside active clusters, leaving them eligible for activation.
            if (object != NONE && TEST_BIT(entry->placement_flags, 10) && entry->name_index == NONE) {
                const s_object_header *header = object_header_get(object);
                if (!(header->flags & 0x80) && !game_test_cluster_activation(&header->cluster_reference))
                    object_delete(object);
            }
        }
    }
}

void hs_odst_object_folder(long folder, bool create)
{
    // Retail folder traversal order (0x82466ab8 / 0x82467088). Device strides come from the ODST placement table.
    static const e_object_type types[] = {
        _object_type_crate, _object_type_scenery, _object_type_biped, _object_type_vehicle, _object_type_equipment,
        _object_type_weapon, _object_type_machine, _object_type_terminal, _object_type_control, _object_type_sound_scenery,
        _object_type_giant, _object_type_effect_scenery
    };
    for (long i = 0; i < NUMBEROF(types); ++i) {
        long stride;
        s_tag_block *placements = scenario_get_object_type_scenario_datums(global_scenario, types[i], &stride);
        const object_type_definition *definition = object_type_definition_get(types[i]);
        s_tag_block *palette = (s_tag_block *)((char *)global_scenario + definition->scenario_palette_offset);
        hs_odst_folder_placements(folder, create, placements, palette, stride);
    }
    hs_odst_folder_placements(folder, create, &global_scenario->light_volumes, &global_scenario->light_volume_palette, 0x8c);
}

template<long opcode>
void hs_odst_folder_evaluate(short function, long thread, bool initialize)
{
    long *args = hs_macro_function_evaluate(function, thread, initialize);
    if (!args)
        return;
    if (VALID_INDEX(args[0], global_scenario->editor_folders.count)) {
        if (opcode == 78 || opcode == 84)
            hs_odst_object_folder(args[0], false);
        if (opcode == 77 || opcode == 78)
            hs_odst_object_folder(args[0], true);
    }
    hs_return(thread, 0);
}

// The drop pod changes its existing object's variant when the hatch blows (0x82424b88).
void hs_odst_object_set_variant_evaluate(short function_index, long thread_index, bool initialize)
{
    long *args = hs_macro_function_evaluate(function_index, thread_index, initialize);
    if (!args)
        return;
    long object = args[0];
    if (object != NONE) {
        object_choose_variant(object, args[1]);
        object_choose_initial_permutation(object, 0, 0, 0);
        object_set_initial_change_colors(object, 0, 0);
        render_object_update_change_colors(object, true);
    }
    hs_return(thread_index, 0);
}

const unit_datum *odst_script_unit(long index)
{
    return (const unit_datum *)object_try_and_get_and_verify_type(index, _object_mask_unit);
}

long odst_unit_player_slot(long unit_index)
{
    const unit_datum *unit = odst_script_unit(unit_index);
    if (!unit || unit->unit.player_index == NONE)
        return NONE;
    long slot = DATUM_INDEX_TO_ABSOLUTE_INDEX(unit->unit.player_index);
    return slot < k_odst_maximum_players ? slot : NONE;
}

// ODST 0x8233e958 tests whether any bit in the inclusive range is set.
const unsigned long k_odst_look_directions_mask = 0xfu << _odst_test_look_up;
const unsigned long k_odst_move_directions_mask = 0xfu << _odst_test_move_forward;

s_player_action_test_state *odst_unit_action_tests(long unit_index)
{
    long slot = odst_unit_player_slot(unit_index);
    return slot != NONE && players_globals ? &players_globals->action_tests[slot] : 0;
}

template<unsigned long mask>
void hs_odst_unit_action_test_evaluate(short function_index, long thread_index, bool initialize)
{
    long *args = hs_macro_function_evaluate(function_index, thread_index, initialize);
    if (args) {
        s_player_action_test_state *state = odst_unit_action_tests(args[0]);
        if constexpr (mask == (1u << _odst_test_accept)) {
            // Only fall back to the serialized Halo 3 accept flag during film playback or when no live
            // local controller is being sampled by players_sample_action_tests. Using it during live play
            // causes every subsequent unit_confirm_message prompt (and Repeat Tutorial) to auto-skip on
            // the stale latched flag.
            long slot = odst_unit_player_slot(args[0]);
            bool live_controller = false;
            if (slot != NONE && game_globals && !game_globals->options.game_playback && player_mapping_globals) {
                long controller = player_mapping_globals->player_input_controller_mapping[slot];
                live_controller = VALID_INDEX(controller, k_number_of_controllers) &&
                    input_abstraction_globals.controller_active[controller];
            }
            if (state && !live_controller && (state->confirm & mask) && !game_campaign_is_multiplayer() &&
                (g_player_control_globals_deterministic->action_test_flags & (1u << 2))) {
                state->confirm &= ~mask;
                state->latched |= mask;
            }
        }
        hs_return(thread_index, state && state->test(mask));
    }
}

void hs_odst_unit_action_test_reset_evaluate(short function_index, long thread_index, bool initialize)
{
    long *args = hs_macro_function_evaluate(function_index, thread_index, initialize);
    if (args) {
        if (s_player_action_test_state *state = odst_unit_action_tests(args[0]))
            state->reset();
        if (player_control_globals)
            player_control_globals->input_flags &= ~(1u << 2);
        if (g_player_control_globals_deterministic)
            g_player_control_globals_deterministic->action_test_flags &= ~(1u << 2);
        hs_return(thread_index, 0);
    }
}

template<e_odst_action_test button>
void hs_odst_unit_confirm_evaluate(short function_index, long thread_index, bool initialize)
{
    long *args = hs_macro_function_evaluate(function_index, thread_index, initialize);
    if (args) {
        if (s_player_action_test_state *state = odst_unit_action_tests(args[0]))
            state->arm_confirmation(1u << button);
        if constexpr (button == _odst_test_accept) {
            if (player_control_globals)
                player_control_globals->input_flags &= ~(1u << 2);
            if (g_player_control_globals_deterministic)
                g_player_control_globals_deterministic->action_test_flags &= ~(1u << 2);
        }
        hs_return(thread_index, 0);
    }
}

void hs_odst_player_action_test_reset_evaluate(short, long thread_index, bool)
{
    // Native Halo 3 global tests (including look training) still use the shared collector.
    if (player_control_globals)
        player_control_globals->input_flags = player_control_globals->input_locked_flags = 0;
    if (players_globals)
        for (long slot = 0; slot < NUMBEROF(players_globals->action_tests); ++slot)
            players_globals->action_tests[slot].reset();
    hs_return(thread_index, 0);
}

template<e_odst_action_test button>
void hs_odst_player_action_test_evaluate(short, long thread_index, bool)
{
    bool result = false;
    if (players_globals)
        for (long slot = 0; slot < NUMBEROF(players_globals->action_tests); ++slot)
            result |= players_globals->action_tests[slot].test(1u << button);
    hs_return(thread_index, result);
}

// ODST 0x82448180 permits the seated player to interact with the four pod bolts.
void hs_odst_player_set_look_training_hack_evaluate(short function_index, long thread_index, bool initialize)
{
    hs_value *args = (hs_value *)hs_macro_function_evaluate(function_index, thread_index, initialize);
    if (args) {
        if (game_globals->options.game_mode == 1) {
            const unit_datum *unit = odst_script_unit(args[0].long_value);
            if (unit && unit->unit.player_index != NONE) {
                player_datum *player = (player_datum *)datum_try_and_get(player_data, unit->unit.player_index);
                if (player)
                    SET_BIT(player->flags, k_player_look_training_flag, args[1].boolean_value);
            }
        }
        hs_return(thread_index, 0);
    }
}

template<bool fade_in>
void hs_odst_unit_input_fade_evaluate(short function_index, long thread_index, bool initialize)
{
    hs_value *args = (hs_value *)hs_macro_function_evaluate(function_index, thread_index, initialize);
    if (args) {
        const unit_datum *unit = odst_script_unit(args[0].long_value);
        if (unit && unit->unit.player_index != NONE)
            player_control_set_player_input_scale(unit->unit.player_index, fade_in ? 1.0f : 0.0f, args[1].real_value);
        hs_return(thread_index, 0);
    }
}

// ODST 0x82338378 resolves this player's input user, the scenario text and the authored display time.
void hs_odst_chud_show_cinematic_title_evaluate(short function_index, long thread_index, bool initialize)
{
    hs_value *args = (hs_value *)hs_macro_function_evaluate(function_index, thread_index, initialize);
    if (!args)
        return;
    long slot = odst_unit_player_slot(args[0].long_value);
    short index = (short)args[1].short_value;
    if (slot != NONE && index >= 0 && global_scenario && index < global_scenario->cutscene_titles.count &&
        global_scenario->cutscene_titles.address && global_scenario->cutscene_title_strings.index != NONE) {
        long user = player_mapping_globals->player_input_user_mapping[slot];
        if (user >= 0 && user < 4 && c_chud_manager::x_persistent_user_data) {
            const s_scenario_cutscene_title &title = ((const s_scenario_cutscene_title *)global_scenario->cutscene_titles.address)[index];
            c_static_wchar_string<256> text;
            string_list_get_normal_string(global_scenario->cutscene_title_strings.index, title.name, &text);
            chud_set_user_cutscene_title(user, text.get_string(), title.start_time);
        }
    }
    hs_return(thread_index, 0);
}

// 0x825414e8 removes every matching flag, including duplicates swapped in from the end.
void odst_update_scripted_navpoint(c_chud_navpoint_manager &manager, short flag, float offset, bool show)
{
    if (flag == NONE)
        return;
    if (show) {
        manager.add_scripted_navpoint(0, flag, offset);
    } else {
        for (long i = 0; i < manager.scripted_navpoint_count;) {
            if (manager.scripted_navpoint_cutscene_flag_indices[i] != flag) {
                ++i;
                continue;
            }
            long last = --manager.scripted_navpoint_count;
            manager.scripted_navpoint_cutscene_flag_indices[i] = manager.scripted_navpoint_cutscene_flag_indices[last];
            manager.scripted_navpoint_offsets[i] = manager.scripted_navpoint_offsets[last];
        }
    }
}

void hs_odst_chud_show_navpoint_evaluate(short function_index, long thread_index, bool initialize)
{
    hs_value *args = (hs_value *)hs_macro_function_evaluate(function_index, thread_index, initialize);
    if (!args)
        return;
    long slot = odst_unit_player_slot(args[0].long_value);
    if (slot != NONE && c_chud_manager::x_persistent_user_data) {
        unsigned char users = player_mapping_globals->player_masks.masks[slot];
        for (long user = 0; user < 4; ++user) {
            if (users & (1 << user))
                odst_update_scripted_navpoint(c_chud_manager::x_persistent_user_data[user].m_navpoint_manager,
                    (short)args[1].short_value, args[2].real_value, args[3].boolean_value);
        }
    }
    hs_return(thread_index, 0);
}

// ODST 0x8242d5d8 indexes a squad's spawned vehicles in linked-list order.
void hs_odst_ai_vehicle_get_from_squad_evaluate(short function_index, long thread_index, bool initialize)
{
    hs_value *args = (hs_value *)hs_macro_function_evaluate(function_index, thread_index, initialize);
    if (!args)
        return;
    long reference = args[0].long_value;
    short squad_index = (short)reference;
    short ordinal = (short)args[1].short_value;
    long vehicle = NONE;
    if ((unsigned long)reference >> 29 == 1 && ai_globals->enabled && ordinal >= 0 &&
        VALID_INDEX(squad_index, global_scenario->squads.count)) {
        vehicle = datum_get<squad_datum>(squad_data, squad_index)->first_vehicle_index;
        for (short i = 0; i < ordinal && vehicle != NONE; ++i)
            vehicle = ((vehicle_datum *)object_get_and_verify_type(vehicle, _object_mask_vehicle))->vehicle.next_vehicle_index;
    }
    hs_return(thread_index, vehicle);
}

void hs_odst_enable_vision_mode_evaluate(short function_index, long thread_index, bool initialize)
{
    hs_value *args = (hs_value *)hs_macro_function_evaluate(function_index, thread_index, initialize);
    if (args) {
        if (odst_script_unit(args[0].long_value))
            unit_scripting_enable_vision_mode(args[0].long_value, args[1].boolean_value);
        hs_return(thread_index, 0);
    }
}

// Training waits for the light to reach full intensity (0x824491b8).
void hs_odst_unit_flashlight_on_evaluate(short function_index, long thread_index, bool initialize)
{
    long *args = hs_macro_function_evaluate(function_index, thread_index, initialize);
    if (args) {
        const unit_datum *unit = odst_script_unit(args[0]);
        hs_return(thread_index, unit && fabsf(unit->unit.vision_mode_fraction - 1.0f) < 0.0001f);
    }
}

// ODST 0x82446790 writes the byte consulted by 0x82487408 when resolving a scene object.
bool cinematic_debug_mode;

enum e_odst_scene_object_flag {
    k_create_by_scenario_name = 1,
    k_existing_object = 2,
    k_player_object = 4,
    k_disable_animation = 8,
    k_force_visible = 16,
};

const s_cinematic_scene_object *active_scene_object(long cinematic, const s_cinematic_scene *scene, long index)
{
    if (!scene || index < 0 || index >= scene->objects.count || !scene->objects.address)
        return 0;
    if (cinematic >= 0 && cinematic <= 1000 &&
        (cinematic >= 32 || !(g_active_cinematic_zone_mask & (1u << cinematic))))
        return 0;
    return &((const s_cinematic_scene_object *)scene->objects.address)[index];
}

// 0x82487408 uses absolute player slots for names player0..3, including gaps in co-op.
long odst_scene_object_index(const s_cinematic_scene_object &entry)
{
    if (entry.flags & k_player_object) {
        if (cinematic_debug_mode)
            return cinematic_object_get(entry.name);
        static const char *const names[] = { "player0", "player1", "player2", "player3" };
        for (long slot = 0; slot < k_odst_maximum_players; slot++) {
            if (strcmp(entry.name, names[slot]) == 0) {
                const player_datum *player = (const player_datum *)datum_try_and_get_absolute(player_data, slot);
                return player ? player->unit_index : NONE;
            }
        }
        return NONE;
    }
    if ((entry.flags & k_existing_object) && cinematic_debug_mode)
        return cinematic_object_get(entry.name);
    if (entry.flags & (k_create_by_scenario_name | k_existing_object)) {
        short name = scenario_object_name_index_from_string(global_scenario, entry.name);
        return name >= 0 && name < 2048 ? scenario_object_name_get_object_index(name) : NONE;
    }
    return cinematic_object_get(entry.name);
}

void hs_odst_cinematic_object_create_and_animate_evaluate(short function_index, long thread_index, bool initialize)
{
    long *args = hs_macro_function_evaluate(function_index, thread_index, initialize);
    if (!args)
        return;
    bool no_animation = function_index == k_hs_odst_function_map[932];
    long animation = no_animation ? 0 : args[3];
    bool create = (args[no_animation ? 3 : 4] & 0xff) != 0;
    s_cinematic_scene *scene = scripted_camera_get_scene(args[0], args[1]);
    const s_cinematic_scene_object *entry = active_scene_object(args[0], scene, args[2]);
    if (entry && create && scripted_camera_is_object_valid_for_players(args[0], args[1], args[2])) {
        if (entry->flags & k_existing_object) {
            if (cinematic_debug_mode)
                cinematic_activate_scene_object(args[0], args[1], args[2]);
        } else if (entry->flags & k_create_by_scenario_name) {
            short name = scenario_object_name_index_from_string(global_scenario, entry->name);
            if (name >= 0)
                scripted_camera_set_animation_relative(args[0], args[1], args[2], name);
        } else {
            cinematic_activate_scene_object(args[0], args[1], args[2]);
        }

        long object_index = odst_scene_object_index(*entry);
        if (object_index != NONE) {
            if (entry->flags & k_force_visible) {
                object_get(object_index)->flags |= 0x10000;
                object_update_visibility_culling(object_index);
            }
            if (scene->scene_type == 2 || (scene->scene_type == 0 && scene->objects.count < 100))
                render_object_invalidate_render_state(object_index);
            if (!(entry->flags & k_disable_animation))
                scripted_camera_start_object_animation(args[0], args[1], args[2], object_index, animation);
        }
    }
    hs_return(thread_index, 0);
}

template<bool destroy>
void hs_odst_scene_object_evaluate(short function_index, long thread_index, bool initialize)
{
    long *args = hs_macro_function_evaluate(function_index, thread_index, initialize);
    if (!args)
        return;
    const s_cinematic_scene_object *entry = active_scene_object(args[0], scripted_camera_get_scene(args[0], args[1]), args[2]);
    long object = entry ? odst_scene_object_index(*entry) : NONE;
    if (destroy && object != NONE)
        scripted_camera_hide_object(args[0], args[1], args[2], object);
    hs_return(thread_index, destroy ? 0 : object);
}

void hs_odst_cinematic_debug_evaluate(short function_index, long thread_index, bool initialize)
{
    long *args = hs_macro_function_evaluate(function_index, thread_index, initialize);
    if (args) {
        cinematic_debug_mode = (args[0] & 0xff) != 0;
        hs_return(thread_index, 0);
    }
}

// ODST 0x8242ecb0 calls 0x8232dc70, which tests the current campaign's Firefight option.
void hs_odst_campaign_survival_enabled_evaluate(short, long thread_index, bool)
{
    bool enabled = game_globals && (game_globals->initializing || game_globals->map_active) &&
        game_globals->options.game_mode == 1 && game_globals->options.survival_mode_enabled;
    hs_return(thread_index, enabled);
}

// ODST 0x82428730 checks for any occupied seat in the script's seat mapping.
void hs_odst_vehicle_test_seat_evaluate(short function_index, long thread_index, bool initialize)
{
    long *args = hs_macro_function_evaluate(function_index, thread_index, initialize);
    if (args) {
        unit_seat_source seats[64];
        bool occupied = args[0] != NONE && hs_get_unit_seats(args[0], args[1], _vehicle_seat_desire_any,
            _unit_seat_occupancy_occupied, seats, 64) > 0;
        hs_return(thread_index, occupied);
    }
}

template<signed char state>
void hs_odst_objective_evaluate(short function_index, long thread_index, bool initialize)
{
    long *args = hs_macro_function_evaluate(function_index, thread_index, initialize);
    if (args) {
        if (args[0] >= 0 && args[0] < 10)
            g_objectives_state[args[0]] = state;
        hs_return(thread_index, 0);
    }
}

// ODST vehicle_test_seat_unit (0x82428640): whether the unit sits in one of the vehicle's occupied seats in the mapping.
void hs_odst_vehicle_test_seat_unit_evaluate(short function_index, long thread_index, bool initialize)
{
    long *args = hs_macro_function_evaluate(function_index, thread_index, initialize);
    if (!args)
        return;
    bool result = false;
    const unit_datum *unit = odst_script_unit(args[2]);
    if (args[0] != NONE && unit) {
        unit_seat_source seats[64];
        long count = hs_get_unit_seats(args[0], args[1], _vehicle_seat_desire_any, _unit_seat_occupancy_occupied, seats, 64);
        for (long i = 0; i < count && !result; i++)
            result = unit->object.parent_object_index == seats[i].unit_index && unit->unit.parent_seat_index == seats[i].seat_index;
    }
    hs_return(thread_index, result);
}

// ODST unit_in_vehicle_type (0x82427d28): the unit's vehicle (its first parent not rigidly attached to another) has
// this campaign metagame category.
void hs_odst_unit_in_vehicle_type_evaluate(short function_index, long thread_index, bool initialize)
{
    hs_value *args = (hs_value *)hs_macro_function_evaluate(function_index, thread_index, initialize);
    if (!args)
        return;
    bool result = false;
    const unit_datum *unit = odst_script_unit(args[0].long_value);
    if (unit && unit->object.parent_object_index != NONE) {
        long vehicle_index = unit->object.parent_object_index;
        while (vehicle_index != NONE) {
            const object_datum *vehicle = (const object_datum *)object_try_and_get_and_verify_type(vehicle_index, _object_mask_all);
            if (!vehicle) {
                vehicle_index = NONE;
                break;
            }
            if (!TEST_BIT(vehicle->flags, _object_data_flag_26))
                break;
            vehicle_index = vehicle->parent_object_index;
        }
        long category = NONE;
        if (vehicle_index != NONE) {
            const s_campaign_metagame_damage_definition *kill = campaign_metagame_try_and_get_kill_definition(vehicle_index);
            if (kill)
                category = kill->category;
        }
        result = category == args[1].long_value;
    }
    hs_return(thread_index, result);
}

// ODST cinematic_lights_destroy_shot (0x8243d370): clear the lighting that does not persist across shots.
void hs_odst_cinematic_lights_destroy_shot_evaluate(short, long thread_index, bool)
{
    lights_reset_cinematic_lighting_for_shot();
    hs_return(thread_index, 0);
}

template<bool start>
void hs_odst_cinematic_screen_effect_evaluate(short function_index, long thread_index, bool initialize)
{
    long *args = hs_macro_function_evaluate(function_index, thread_index, initialize);
    if (!args)
        return;
    if (start)
        scripted_camera_start_screen_effect(args[0], args[1], args[2], args[3]);
    else
        scripted_camera_stop_screen_effect(args[0], args[1], args[2], args[3]);
    hs_return(thread_index, 0);
}

// ODST evaluate (0x82421360): run a parameterless static script in place, as a script call here would. The script's
// root frame goes above this call's frame, and a scratch frame above that is what this evaluator's hs_return pops. When
// the script returns, this call runs again without initialization and hs_script_evaluate returns its value.
void hs_odst_evaluate_evaluate(short function_index, long thread_index, bool initialize)
{
    hs_value *args = (hs_value *)hs_macro_function_evaluate(function_index, thread_index, initialize);
    if (!args)
        return;
    short script_index = (short)args[0].short_value;
    long executing_thread_index = g_hs_runtime_globals->executing_thread_index;
    if (script_index >= 0 && script_index < global_scenario->scripts.count && executing_thread_index != NONE) {
        const s_hs_script_definition *script = &((const s_hs_script_definition *)global_scenario->scripts.address)[script_index];
        if (script->parameters.count <= 0 && script->type == 3) {
            hs_thread *thread = datum_get<hs_thread>(g_hs_thread_deterministic_data, executing_thread_index);
            const hs_stack_frame *frame = (const hs_stack_frame *)(thread->stack + thread->stack_offset);
            long expression_index = frame->expression_index;
            hs_script_evaluate(script_index, executing_thread_index, frame->destination.destination_type != 1);
            // 0x823953f0, the stack push of hs_evaluate.
            short stack_offset = (short)(thread->stack_offset + ((hs_stack_frame *)(thread->stack + thread->stack_offset))->size +
                sizeof(hs_stack_frame));
            if (stack_offset + sizeof(hs_stack_frame) <= sizeof(thread->stack)) {
                hs_stack_frame *scratch = (hs_stack_frame *)(thread->stack + stack_offset);
                memset(scratch, 0, sizeof(*scratch));
                scratch->previous = thread->stack_offset;
                scratch->parameters_offset = NONE;
                scratch->script_index = NONE;
                scratch->expression_index = expression_index;
                thread->stack_offset = stack_offset;
            } else {
                thread->stack_offset = 0;
                thread->flags |= 0x40;
                return;
            }
        }
    }
    hs_return(thread_index, 0);
}

// ODST chud_show_compass (0x824408f8) sets the compass class for all four users; the port keeps one set of classes.
void hs_odst_chud_show_compass_evaluate(short function_index, long thread_index, bool initialize)
{
    hs_value *args = (hs_value *)hs_macro_function_evaluate(function_index, thread_index, initialize);
    if (args) {
        if (g_chud_scripting_globals)
            g_chud_scripting_globals->show_compass = args[0].boolean_value;
        hs_return(thread_index, 0);
    }
}

// ODST 0x82440a98 / 0x82440b20 / 0x82440ba0 broadcast to all four CHUD users.
template<long type>
void hs_odst_chud_display_pda_message_evaluate(short function, long thread, bool initialize)
{
    const hs_value *args = (const hs_value *)hs_macro_function_evaluate(function, thread, initialize);
    if (!args)
        return;

    const string_id message = args[0].long_value;
    // Minimap takes a signed cutscene flag. Objectives and communications take a long.
    const long parameter = type == 1 ? (short)args[1].short_value : args[1].long_value;
    for (long user = 0; user < 4; ++user)
        odst_chud_display_pda_message(user, type, message, parameter);
    hs_return(thread, 0);
}

// ODST sound_looping_resume (0x824492f0): start the looping sound unless it is already playing. Retail also marks the
// new sound's record (flag 0x2000 at +4), which nothing in the port reads.
void hs_odst_sound_looping_resume_evaluate(short function_index, long thread_index, bool initialize)
{
    hs_value *args = (hs_value *)hs_macro_function_evaluate(function_index, thread_index, initialize);
    if (!args)
        return;
    long definition_index = args[0].long_value;
    if (definition_index != NONE && scripted_looping_sound_get_sound_index(definition_index) == NONE)
        scripted_looping_sound_start_with_effect(definition_index, args[1].long_value, args[2].real_value, 0);
    hs_return(thread_index, 0);
}

// ODST player_effect_set_max_rumble_for_player (0x82441430): the base rumble of each view the unit's player has
// (s_rumble_player +0x80/+0x84, which rumble_calculate starts from).
void hs_odst_player_effect_set_max_rumble_evaluate(short function_index, long thread_index, bool initialize)
{
    hs_value *args = (hs_value *)hs_macro_function_evaluate(function_index, thread_index, initialize);
    if (!args)
        return;
    const unit_datum *unit = odst_script_unit(args[0].long_value);
    long player_index = unit ? unit->unit.player_index : NONE;
    if (g_rumble_globals) {
        long perspective = NONE;
        while (player_index != NONE &&
            (perspective = (long)director_get_perspective(player_index, perspective)) != NONE) {
            if (VALID_INDEX(perspective, NUMBEROF(g_rumble_globals->players))) {
                player_effect_set_base_rumble(perspective, args[1].real_value, args[2].real_value);
            }
        }
    }
    hs_return(thread_index, 0);
}

template<bool stop>
void hs_odst_player_effect_for_player_evaluate(short function_index, long thread_index, bool initialize)
{
    const hs_value *args = (const hs_value *)hs_macro_function_evaluate(function_index, thread_index, initialize);
    if (args) {
        if (stop)
            player_effect_stop_for_player(args[0].long_value, args[1].real_value);
        else
            player_effect_start_for_player(args[0].long_value, args[1].real_value, args[2].real_value);
        hs_return(thread_index, 0);
    }
}

// ODST ai_reset_objective (0x8242d0a0).
void hs_odst_ai_reset_objective_evaluate(short function_index, long thread_index, bool initialize)
{
    long *args = hs_macro_function_evaluate(function_index, thread_index, initialize);
    if (args) {
        ai_reset_objective(args[0]);
        hs_return(thread_index, 0);
    }
}

// gpdt (0x823f5b48). Each variable's index is its ordinal in its typed name block.
struct s_odst_game_progression_definition {
    s_tag_block integers;
    s_tag_block booleans;
    s_tag_block boolean_regions;
    s_tag_block integer_regions;
    s_tag_block maps;
};
static_assert(sizeof(s_odst_game_progression_definition) == 0x3c, "gpdt definition");
static_assert(offsetof(s_odst_game_progression_definition, integers) == 0, "integer names");
static_assert(offsetof(s_odst_game_progression_definition, booleans) == 0x0c, "boolean names");
static_assert(offsetof(s_odst_game_progression_definition, maps) == 0x30, "map progression");

template<bool boolean, bool write>
void hs_odst_progression_evaluate(short function_index, long thread_index, bool initialize)
{
    long *args = hs_macro_function_evaluate(function_index, thread_index, initialize);
    if (!args)
        return;
    long result = boolean || write ? 0 : NONE;
    if (game_globals && global_game_globals && global_game_globals->game_progression_globals.index != NONE) {
        const s_odst_game_progression_definition *definition = (const s_odst_game_progression_definition *)
            tag_get('gpdt', global_game_globals->game_progression_globals.index);
        if (definition) {
            const s_tag_block &block = boolean ? definition->booleans : definition->integers;
            const long *names = (const long *)block.address;
            for (long i = 0; names && i < block.count; i++) {
                if (names[i] != args[0])
                    continue;
                unsigned long word = boolean ? (unsigned long)definition->integers.count + (i >> 5) : i;
                if (word < NUMBEROF(game_globals->campaign_progression)) {
                    unsigned long &value = game_globals->campaign_progression[word];
                    unsigned long mask = 1UL << (i & 31);
                    if (write) {
                        if (!boolean)
                            value = args[1];
                        else if (args[1] & 0xff)
                            value |= mask;
                        else
                            value &= ~mask;
                    } else {
                        result = boolean ? (value & mask) != 0 : (long)value;
                    }
                }
                break;
            }
        }
    }
    hs_return(thread_index, result);
}

template<bool request>
void hs_odst_prepare_level_evaluate(short function_index, long thread_index, bool initialize)
{
    long *args = hs_macro_function_evaluate(function_index, thread_index, initialize);
    if (args) {
        if (simulation_starting_up() && game_globals->options.game_mode == 1 &&
            (request || game_globals->prepared_campaign_level != args[0])) {
            game_globals->prepared_campaign_level = args[0];
            game_globals->campaign_level_prepare_requested = request;
        }
        hs_return(thread_index, 0);
    }
}

// ODST 0x8243e470 (game_level_advance <string_id>): win and leave for the named gpdt map progression entry. The
// string id constant was renumbered like the gpdt tag's names, so they compare directly.
void hs_odst_game_level_advance_evaluate(short function_index, long thread_index, bool initialize)
{
    long *args = hs_macro_function_evaluate(function_index, thread_index, initialize);
    if (args) {
        game_level_advance(args[0]);
        hs_return(thread_index, 0);
    }
}

// Bind by retail opcode so that regenerating the translation map can reorder the extension table.
void survival_cleanup_actors(const hs_value *args)
{
    ai_index_actor_iterator actors;
    ai_index_actor_iterator_new(args[0].long_value, &actors);
    while (actor_datum *actor = ai_index_actor_iterator_next(&actors)) {
        // ODST uses the byte between perception_timeslice and weight for deferred cleanup.
        static_assert(offsetof(actor_datum, perception_timeslice) == 0xe &&
            offsetof(actor_datum, weight) == 0x10, "ODST 0x82446658");
        ((unsigned char *)actor)[0xf] = args[1].boolean_value;
        if (args[1].boolean_value && !actor->active && args[2].boolean_value)
            actor_erase(actors.actor_index, false);
    }
}

void survival_respawn_or_award(bool respawn)
{
    long living = 0, players = 0, survivor = NONE;
    for (long i = data_next_index(player_data, NONE); i != NONE; i = data_next_index(player_data, i)) {
        player_datum *player = (player_datum *)datum_get(player_data, i);
        ++players;
        if (player->unit_index != NONE) {
            ++living;
            survivor = i;
        } else if (respawn) {
            player->flags |= 1u << 17;
        }
    }
    if (!respawn && living == 1 && players > 1 && !g_survival_mode_globals->lives &&
        !(game_globals->options.primary_skulls & 1)) {
        survival_mode_award_hero(survivor);
    }
}

template<short opcode>
void hs_odst_survival_evaluate(short function, long thread, bool initialize)
{
    const hs_value *args = 0;
    if (hs_function_table[function]->formal_parameter_count) {
        args = (const hs_value *)hs_macro_function_evaluate(function, thread, initialize);
        if (!args)
            return;
    }
    hs_value result = {};
    if (g_survival_mode_globals && game_globals) {
        s_survival_mode_globals &s = *g_survival_mode_globals;
        switch (opcode) {
        case 1068: survival_mode_show_bonus_timer(args[0].boolean_value); break;
        case 1069: g_odst_map_state->bonus_timer_running = args[0].boolean_value; break;
        case 1070: survival_mode_set_bonus_timer(game_seconds_to_ticks_round(args[0].real_value)); break;
        case 1572: survival_cleanup_actors(args); break;
        case 1612:
        case 1613: {
            short bit = (short)args[0].short_value;
            if (bit >= 0 && bit < (opcode == 1612 ? 9 : 7)) {
                long &mask = opcode == 1612 ? game_globals->options.primary_skulls : game_globals->options.secondary_skulls;
                if (args[1].boolean_value) mask |= 1u << bit;
                else mask &= ~(1u << bit);
            }
            break;
        }
        case 1617: survival_respawn_or_award(true); break;
        case 1618: result.long_value = s.lives; break;
        case 1619:
            if (args[0].long_value > s.lives)
                odst_chud_lives_awarded(args[0].long_value - s.lives);
            s.lives = args[0].long_value;
            break;
        case 1620: result.short_value = s.set; break;
        case 1621: s.set = (short)args[0].short_value; break;
        case 1622: result.short_value = s.round; break;
        case 1623: s.round = (short)args[0].short_value; break;
        case 1624: result.short_value = s.wave; break;
        case 1625: s.wave = (short)args[0].short_value; break;
        case 1626: result.real_value = s.set_multiplier; break;
        case 1627: s.set_multiplier = args[0].real_value; break;
        case 1628: result.real_value = s.bonus_multiplier; break;
        case 1629: s.bonus_multiplier = args[0].real_value; break;
        case 1631: if ((short)args[0].short_value > 1) s.rounds_per_set = args[0].short_value; break;
        case 1632: if ((short)args[0].short_value > 1) s.waves_per_round = args[0].short_value; break;
        case 1634: survival_mode_event_new(args[0].long_value); break;
        case 1635: // ODST 0x823f75c8: a new set
            ++s.sets_started;
            // Vidmaster Challenge: Endure: the 4th set passed (the 5th begun) on Heroic or Legendary with four players
            // in the game, to each local player. Retail also required each to be signed in to Xbox LIVE; on PC offline
            // profiles count too, as for Classic.
            if (s.sets_started == 5 && players_get_active_and_in_game_count(false) == 4 &&
                game_globals->options.game_mode == 1 && game_globals->options.campaign_difficulty >= 2)
                for (long player = data_next_index(player_data, NONE); player != NONE; player = data_next_index(player_data, player))
                    odst_grant_player_achievement(player, 42);
            break;
        case 1636: survival_mode_begin_round(); break;
        case 1637:
            if ((unsigned long)++s.waves_started < NUMBEROF(s.history)) {
                s.history[s.waves_started].elapsed_seconds = (short)game_time_get_safe_in_seconds();
                s.history[s.waves_started].skulls = (unsigned short)((game_globals->options.primary_skulls << 7) |
                    game_globals->options.secondary_skulls);
            }
            break;
        case 1638: survival_respawn_or_award(false); break;
        case 1639: {
            const unit_datum *unit = odst_script_unit(args[0].long_value);
            if (unit) result.long_value = survival_mode_get_player_score(unit->unit.player_index);
            break;
        }
        case 1687: survival_mode_set_bonus_target(args[0].long_value); break;
        }
    }
    hs_return(thread, result.long_value);
}

void pda_update_marker(short team, short index, long group, long type, long label, bool enable)
{
    if (team == NONE || index < 0 || group == NONE)
        return;
    s_pda_marker_group *bucket = 0;
    for (long i = 0; i < NUMBEROF(g_odst_map_state->groups); ++i) {
        s_pda_marker_group &candidate = g_odst_map_state->groups[i];
        if (candidate.name == group) {
            bucket = &candidate;
            break;
        }
        if (enable && !bucket && candidate.name == NONE)
            bucket = &candidate;
    }
    if (!bucket)
        return;
    for (long i = 0; i < bucket->count; ++i) {
        if (bucket->markers[i].index != index || bucket->markers[i].type != type)
            continue;
        if (!enable) {
            --bucket->count;
            memmove(bucket->markers + i, bucket->markers + i + 1, (bucket->count - i) * sizeof(s_pda_marker));
        }
        return;
    }
    if (!enable || bucket->count == NUMBEROF(bucket->markers))
        return;
    bucket->name = group;
    s_pda_marker &marker = bucket->markers[bucket->count++];
    marker.type = type;
    marker.index = index;
    marker.label = label;
    if (g_pda_player_globals && player_data && type == 0 && group == (long)port_string_id_translate(0x1053a)) {
        for (long i = data_next_index(player_data, NONE); i != NONE; i = data_next_index(player_data, i)) {
            s_pda_player_state *p = pda_get_player(i);
            if (p && p->selected_beacon == NONE)
                p->selected_beacon = index;
        }
    }
}

void pda_add_footprint(s_pda_player_state &player, const real_point3d &position, long duration)
{
    long now = game_time_get();
    s_pda_footprint *latest = 0, *replace = 0;
    for (long i = 0; i < NUMBEROF(player.footprints); ++i) {
        s_pda_footprint &point = player.footprints[i];
        if (point.expires <= now) {
            replace = &point;
            break;
        }
        if (!replace || point.created < replace->created)
            replace = &point;
    }
    for (long i = 0; i < NUMBEROF(player.footprints); ++i) {
        s_pda_footprint &point = player.footprints[i];
        if (point.expires > now && (!latest || point.created > latest->created))
            latest = &point;
    }
    float distance = g_odst_map_state->footprint_dead_zone;
    if (latest && fabsf(latest->position.x - position.x) < distance &&
        fabsf(latest->position.y - position.y) < distance && fabsf(latest->position.z - position.z) < distance)
        return;
    replace->created = now;
    replace->expires = now + duration;
    replace->position = position;
}

template<short opcode>
void hs_odst_pda_evaluate(short function, long thread, bool initialize)
{
    const hs_value *args = (const hs_value *)hs_macro_function_evaluate(function, thread, initialize);
    if (!args)
        return;
    bool result = false;
    if (g_odst_map_state) {
        if (opcode >= 1595 && opcode <= 1598) {
            bool beacon = opcode == 1596;
            pda_update_marker((short)args[0].short_value, (short)args[1].short_value,
                beacon ? port_string_id_translate(0x1053a) : args[2].long_value,
                opcode >= 1597, opcode == 1598 ? args[4].long_value : NONE, args[beacon ? 2 : 3].boolean_value);
        } else if (opcode == 1649) {
            g_odst_map_state->footprint_dead_zone = args[0].real_value;
        } else if (opcode == 1655 && global_scenario) {
            const s_tag_block *defs = &global_scenario->pda_definitions;
            if (global_scenario->scenario_pda.index != NONE)
                defs = TAG_TRY_AND_GET('spda', s_tag_block, global_scenario->scenario_pda.index);
            g_odst_map_state->definition = NONE;
            for (long i = 0; defs && defs->address && i < defs->count; ++i)
                if (*(const long *)tag_block_get_element_with_size(defs, i, 0xc0) == args[0].long_value) {
                    g_odst_map_state->definition = i;
                    break;
                }
        } else if (opcode == 1656) {
            const s_odst_arg_device *arg = (const s_odst_arg_device *)object_try_and_get_and_verify_type(args[0].long_value, _object_mask_arg_device);
            result = arg && args[1].long_value != NONE && arg->last_unit == args[1].long_value &&
                game_time_get() - args[2].long_value < arg->last_tick;
        } else if (opcode == 1641) {
            short controller = (short)args[0].short_value;
            if ((unsigned short)controller < 4 && player_mapping_globals) {
                long user = player_get_user_from_controller(controller);
                result = (unsigned long)user < 4 && pda_screen_is_open(player_mapping_globals->player_indices[user]);
            }
        } else {
            const unit_datum *unit = odst_script_unit(args[0].long_value);
            // The player accessor initializes the input mask when it sees a new datum.
            s_pda_player_state *p = unit && g_pda_player_globals ? pda_get_player(unit->unit.player_index) : 0;
            if (opcode == 1600 && unit && unit->unit.player_index != NONE) {
                real_point3d flag = {};
                if (p && global_scenario && (unsigned long)p->selected_beacon < (unsigned long)global_scenario->cutscene_flags.count())
                    flag = global_scenario->cutscene_flags.begin()[p->selected_beacon].position;
                const float radius = chud_globals ? chud_globals->compass_beacon_radius : 0.0f;
                const float x = unit->object.bounding_center.x - flag.x;
                const float y = unit->object.bounding_center.y - flag.y;
                result = MAX(0.0f, sqrtf(x * x + y * y) * 3.048f - radius) < 0.0001f;
            } else if (p) {
                switch (opcode) {
                case 1599: result = p->selected_beacon == (short)args[1].short_value; break;
                case 1640: pda_add_footprint(*p, unit->object.bounding_center, args[1].long_value); break;
                case 1642: result = p->active; break;
                case 1643: p->enabled = args[1].boolean_value; break;
                case 1644: p->nav_enabled = args[1].boolean_value; break;
                case 1645: p->audio_enabled = args[1].boolean_value; break;
                case 1646: p->objectives_enabled = args[1].boolean_value; break;
                case 1647:
                case 1648: {
                    const bool opening = opcode == 1647;
                    static const bool headless = [] {
                        const char *window = getenv("ODST_WINDOW");
                        return window && strcmp(window, "0") == 0;
                    }();
                    if (headless && game_globals->options.map_id == 5000 && !game_campaign_is_multiplayer()) {
                        // Headless PDA input and scripts share the simulation state used by Theater.
                        if (!opening || p->enabled)
                            p->active = opening;
                    } else if (!opening || !game_is_cooperative()) {
                        pda_set_screen(p->player_index, opening);
                    }
                    break;
                }
                case 1652: if (player_get_first_output_user(p->player_index) != NONE) pda_play_arg_sound(args[1].long_value); break;
                case 1653: if (player_get_first_output_user(p->player_index) != NONE) pda_stop_arg_sound(); break;
                case 1659: case 1660: case 1661: case 1662:
                case 1663: case 1664: case 1665: case 1666: case 1667: case 1668: {
                    const unsigned short slot = (unsigned short)p->player_index;
                    if (slot >= NUMBEROF(g_pda_player_globals->users))
                        break;
                    unsigned char &mask = g_pda_player_globals->users[slot].input_mask;
                    if (opcode == 1659)
                        mask = (mask & ~63) | (args[1].boolean_value ? 63 : 0);
                    else if (opcode <= 1662) {
                        const unsigned char input_masks[] = { 2, 16, 32 };
                        mask = (mask & ~63) | input_masks[opcode - 1660];
                    } else
                        SET_BIT(mask, opcode - 1663, args[1].boolean_value);
                    break;
                }
                }
            }
        }
    }
    hs_return(thread, result);
}

// Retail's 47 achievement names are consecutive in string set 6. Compare in the
// cache's translated namespace, just as the VM does for other string-id arguments.
long odst_achievement_by_name(string_id name)
{
    for (long i = 0; name && i < 47; ++i)
        if (port_string_id_translate(0x60000 + i) == (unsigned long)name)
            return i;
    return NONE;
}

template<long opcode>
void hs_odst_achievement_evaluate(short function, long thread, bool initialize)
{
    hs_value *args = (hs_value *)hs_macro_function_evaluate(function, thread, initialize);
    if (!args)
        return;
    long achievement = odst_achievement_by_name(args[opcode == 954 ? 0 : 1].long_value);
    if (achievement != NONE) {
        if (opcode == 954) {
            for (long player = data_next_index(player_data, NONE); player != NONE; player = data_next_index(player_data, player))
                odst_grant_player_achievement(player, achievement);
        } else {
            const unit_datum *unit = odst_script_unit(args[0].long_value);
            if (unit && unit->unit.player_index != NONE) {
                if (opcode == 953)
                    odst_grant_player_achievement(unit->unit.player_index, achievement);
                else
                    odst_chud_post_achievement_progress(unit->unit.player_index, achievement, args[2].long_value);
            }
        }
    }
    hs_return(thread, 0);
}

template<long opcode>
void hs_odst_object_navpoint_evaluate(short function, long thread, bool initialize)
{
    hs_value *args = (hs_value *)hs_macro_function_evaluate(function, thread, initialize);
    if (!args)
        return;
    if (opcode == 467) {
        ai_index_actor_iterator actors;
        ai_index_actor_iterator_new(args[0].long_value, &actors);
        while (actor_datum *actor = ai_index_actor_iterator_next(&actors))
            odst_chud_set_object_marker(actor->unit_index, args[1].long_value, args[2].boolean_value, args[3].real_value);
    } else {
        odst_chud_set_object_marker(args[0].long_value, args[1].long_value, args[2].boolean_value, args[3].real_value);
    }
    hs_return(thread, 0);
}

template<long opcode>
void hs_odst_native_evaluate(short function, long thread, bool initialize)
{
    hs_value *args = (hs_value *)hs_macro_function_evaluate(function, thread, initialize);
    if (!args)
        return;
    long result = 0;
    switch (opcode) {
    case 344: odst_ai_set_player_dialogue_enabled(args[0].boolean_value); break;
    case 346: odst_ai_set_fast_and_dumb(args[0].boolean_value); break;
    case 380: odst_ai_grunt_kamikaze(args[0].long_value); break;
    case 439: odst_ai_squad_patrol_set_objective_disallowed(args[0].long_value, args[1].boolean_value); break;
    case 1099: odst_atmosphere_fog_override_fade(args[0].long_value, args[1].real_value, args[2].real_value); break;
    case 1611:
        odst_cinematic_set_user_input_constraints(args[0].long_value, args[1].long_value, args[2].long_value, args[3].long_value);
        break;
    case 1675: odst_object_set_vision_mode_disabled(args[0].long_value, args[1].boolean_value); break;
    case 1683: {
        const unit_datum *unit = odst_script_unit(args[0].long_value);
        if (unit && unit->unit.player_index != NONE)
            result = odst_player_get_kills_by_type(unit->unit.player_index, args[1].long_value, args[2].long_value);
        break;
    }
    }
    hs_return(thread, result);
}

constexpr hs_evaluate_function_definition odst_evaluator(short opcode, hs_evaluate_function_definition fallback)
{
    switch (opcode) {
    case 25: return hs_odst_evaluate_evaluate;
    case 264: return hs_odst_unit_in_vehicle_type_evaluate;
    case 276: return hs_odst_vehicle_test_seat_unit_evaluate;
    case 277: return hs_odst_vehicle_test_seat_evaluate;
    case 344: return hs_odst_native_evaluate<344>;
    case 346: return hs_odst_native_evaluate<346>;
    case 380: return hs_odst_native_evaluate<380>;
    case 438: return hs_odst_ai_reset_objective_evaluate;
    case 439: return hs_odst_native_evaluate<439>;
    case 467: return hs_odst_object_navpoint_evaluate<467>;
    case 487: return campaign_metagame_award_event_evaluate;
    case 904: return hs_odst_cinematic_lights_destroy_shot_evaluate;
    case 932: return hs_odst_cinematic_object_create_and_animate_evaluate;
    case 937: return hs_odst_game_level_advance_evaluate;
    case 953: return hs_odst_achievement_evaluate<953>;
    case 954: return hs_odst_achievement_evaluate<954>;
    case 1061: return hs_odst_chud_show_compass_evaluate;
    case 1063: return hs_odst_chud_display_pda_message_evaluate<1>;
    case 1064: return hs_odst_chud_display_pda_message_evaluate<3>;
    case 1065: return hs_odst_chud_display_pda_message_evaluate<2>;
    case 1067: return hs_odst_object_navpoint_evaluate<1067>;
    case 1085: return hs_odst_player_effect_set_max_rumble_evaluate;
    case 1086: return hs_odst_player_effect_for_player_evaluate<false>;
    case 1087: return hs_odst_player_effect_for_player_evaluate<true>;
    case 1099: return hs_odst_native_evaluate<1099>;
    case 1202: return hs_odst_objective_evaluate<2>;
    case 1203: return hs_odst_objective_evaluate<3>;
    case 1579: return hs_odst_cinematic_debug_evaluate;
    case 1580: return hs_odst_scene_object_evaluate<false>;
    case 1582: return hs_odst_progression_evaluate<false, false>;
    case 1583: return hs_odst_progression_evaluate<false, true>;
    case 1584: return hs_odst_progression_evaluate<true, false>;
    case 1585: return hs_odst_progression_evaluate<true, true>;
    case 1591: return hs_odst_cinematic_screen_effect_evaluate<true>;
    case 1592: return hs_odst_cinematic_screen_effect_evaluate<false>;
    case 1593: return hs_odst_prepare_level_evaluate<true>;
    case 1594: return hs_odst_prepare_level_evaluate<false>;
    case 1611: return hs_odst_native_evaluate<1611>;
    case 1674: return hs_odst_achievement_evaluate<1674>;
    case 1675: return hs_odst_native_evaluate<1675>;
    case 1683: return hs_odst_native_evaluate<1683>;
    case 1686: return hs_odst_sound_looping_resume_evaluate;
    default: return fallback;
    }
}

constexpr hs_evaluate_function_definition hs_odst_cinematic_object_destroy_evaluate = hs_odst_scene_object_evaluate<true>;

} // namespace

#if defined(HALO3_64BIT)
// ODST opcode 910 maps to the existing evaluator at Halo 3 slot 827.
// Retail 0x8243d6a0 resolves the name through the scenario's cinematic scenes.
void cinematic_object_get_evaluate(short function_index, long thread_index, bool initialize)
{
    const hs_value *args = (const hs_value *)hs_macro_function_evaluate(function_index, thread_index, initialize);
    if (args)
        hs_return(thread_index, scripted_camera_find_scene_object(args[0].string_value, cinematic_debug_mode));
}
#endif

#define HS_ODST_STUB_DEFINITION(stub, odst_index, return_type, flags, evaluate, count, ...) \
    { return_type, flags, odst_evaluator(odst_index, evaluate), 0, count, __VA_ARGS__ },
const s_hs_odst_function_stub hs_odst_function_stubs[HS_ODST_STUB_COUNT] = {
    HS_ODST_STUBS(HS_ODST_STUB_DEFINITION)
};
#undef HS_ODST_STUB_DEFINITION

// The H3 VM places scenario variables after its 1262 externals in a 3072-datum pool.
// Give the ODST external its own scenario variable so set, read, and checkpoint use the VM's normal path.
static long hs_odst_add_performance_global(scenario *definition)
{
    const long capacity = 3072 - 1262;
    const long count = definition->globals.count;
    if ((unsigned long)count >= capacity)
        return NONE;
    hs_syntax_node *nodes = (hs_syntax_node *)definition->syntax_nodes.address;
    long false_expression = NONE;
    for (long i = 0; i < definition->syntax_nodes.count; ++i) {
        const hs_syntax_node &node = nodes[i];
        if (node.identifier != 0xffff && node.constant_type == 5 && node.type == 5 &&
            (node.flags & 5) == 1 && !(unsigned char)node.value) {
            false_expression = ((unsigned long)node.identifier << 16) | i;
            break;
        }
    }
    if (false_expression == NONE)
        return NONE;
    // Cache blocks carry 32-bit addresses on both host platforms. One scenario is active at a time.
    static s_hs_global_definition *storage;
    if (!storage)
        storage = (s_hs_global_definition *)VirtualAlloc(0, capacity * sizeof(*storage),
            MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
    if (!storage)
        return NONE;
    if (count)
        memcpy(storage, definition->globals.address, count * sizeof(*storage));
    s_hs_global_definition &global = storage[count];
    memset(&global, 0, sizeof(global));
    strcpy(global.name, "survival_performance_mode");
    global.type = 5;
    global.root_expression = false_expression;
    definition->globals.address = storage;
    definition->globals.count = count + 1;
    return count;
}

void hs_odst_translate_scenario(scenario *scenario)
{
    long unmapped_globals = 0, bad_functions = 0;
    long performance_global = NONE;
    hs_syntax_node *nodes = (hs_syntax_node *)scenario->syntax_nodes.address;
    for (long index = 0; index < scenario->syntax_nodes.count; index++) {
        hs_syntax_node *node = &nodes[index];
        if (node->identifier == 0xffff)
            continue;
        node->type = (unsigned short)hs_odst_type((short)node->type);
        if (node->flags & 1) {
            if (!(node->flags & 4)) {
                node->constant_type = hs_odst_type(node->constant_type);
                // Mission dialogue compares ai_line literals with string IDs in the mdlg tag.
                if (node->constant_type == _hs_type_string_id || node->constant_type == _hs_type_ai_line)
                    node->value = (long)port_string_id_translate((unsigned int)node->value);
            } else if (!(node->flags & 0x10) && (node->value & 0x8000)) {
                long odst_global = node->value & 0x7fff;
                if (odst_global == HS_ODST_SURVIVAL_PERFORMANCE_MODE) {
                    if (performance_global == NONE)
                        performance_global = hs_odst_add_performance_global(scenario);
                    if (performance_global == NONE) {
                        OutputDebugStringA("ODST HS: cannot allocate survival_performance_mode for this scenario");
                        __builtin_trap();
                    }
                    node->value = performance_global;
                } else if (odst_global < HS_ODST_EXTERNAL_GLOBAL_COUNT && k_hs_odst_external_global_map[odst_global] != -1)
                    node->value = (node->value & ~0x7fffL) | k_hs_odst_external_global_map[odst_global];
                else
                    unmapped_globals++;
            }
        } else if (!(node->flags & 2)) {
            if (node->constant_type >= 0 && node->constant_type < HS_ODST_FUNCTION_COUNT)
                node->constant_type = k_hs_odst_function_map[node->constant_type];
            else
                bad_functions++;
        }
    }
    s_hs_script_definition *scripts = (s_hs_script_definition *)scenario->scripts.address;
    for (long index = 0; index < scenario->scripts.count; index++) {
        scripts[index].return_type = hs_odst_type(scripts[index].return_type);
        if (!scripts[index].parameters.count)
            continue;
        // The cache deduplicates identical parameter blocks across scripts. Convert each block once.
        long first = 0;
        while (first < index && scripts[first].parameters.address != scripts[index].parameters.address)
            ++first;
        if (first != index)
            continue;
        s_hs_script_parameter *parameters = (s_hs_script_parameter *)scripts[index].parameters.address;
        for (long parameter = 0; parameter < scripts[index].parameters.count; parameter++)
            parameters[parameter].type = hs_odst_type(parameters[parameter].type);
    }
    s_hs_global_definition *globals = (s_hs_global_definition *)scenario->globals.address;
    for (long index = 0; index < scenario->globals.count; index++)
        globals[index].type = (unsigned short)hs_odst_type((short)globals[index].type);
    if (unmapped_globals || bad_functions) {
        char text[160];
        _snprintf(text, sizeof(text), "hs: ODST scripts: %ld unmapped external global references, %ld bad function indices\n",
            unmapped_globals, bad_functions);
        OutputDebugStringA(text);
    }
}
