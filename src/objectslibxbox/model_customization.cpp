// objectslibxbox/model_customization.obj: from the records 0x354d48 0x354de0
// @flags /TP /O2 /Oc
#include "tag_files/tag_types.h"
#include "game/game_globals.h"
#include "objects/model_customization.h"
#include "game/game_engine_survival.h"
#include "cache/cache_files.h"
#include "scenario/scenario.h"
// @address 0x354d48 ?get_multiplayer_customized_model_character@@YAPAUs_multiplayer_customized_model_character@@W4e_player_model_choice@@@Z
// @address 0x354de0 ?model_customization_get_overrides_for_placement@@YAXPBUs_player_appearance@@PAUobject_placement_data@@@Z

#include "interface/player_model_choice.h"
#include "objects/model_customization_types.h"
#include "game/player_configuration.h"
#include "tag_files/tag_groups.h"
#include "objects/object_placement.h"
#include "objects/emblems.h"
#include "game/game_state_accessors.h"
#include "interface/user_interface_utilities.h"

#if defined(HALO3_64BIT)
#include "interface/player_profile_types.h"
extern "C" unsigned int port_string_id_translate(unsigned int odst_string_id);
extern "C" unsigned int port_string_id_from_name(const char *name);

// PC: Firefight's two body choices that Halo: MCC added, the injured Romeo and the bug-splattered Buck (the
// campaign's romeo_damaged and sergeant_splatter variants), made from parts the original's Firefight variant
// (odst_mp) already has: Romeo's choice with the broken chest, Buck's with the splatter on the armor and helmet
// (model_customization_get_overrides_for_placement leaves the helmet's off when the helmet is). They follow the
// six retail choices as choices 6 and 7. The tags are read-only, so the character is answered with a copy of its
// own whose body region holds the eight; the character list, the profile's checks, spawning and the HUD all read
// it through get_multiplayer_customized_model_character. Injured Romeo unlocks with NMPD HQ,
// as Romeo does; the bug-splattered Buck with Data Hive.
namespace {
enum { k_body_region = 3, k_retail_bodies = 6, k_extra_bodies = 2, k_max_overrides = 8, k_max_regions = 8 };
struct s_extra_body {
    long base;                  // the retail choice it extends: 3 Romeo, 4 Buck
    const char *parts[2][2];    // region, permutation
    long name, description;
    unsigned int achievement;   // ODST string set 6: 0x60004 NMPD HQ, 0x60006 Data Hive
};
const s_extra_body k_extra_bodies_definition[k_extra_bodies] = {
    { 3, { { "chest", "broken" }, { NULL, NULL } },
      k_port_string_id_survival_injured_romeo, k_port_string_id_survival_injured_romeo_description, 0x60004 },
    { 4, { { "splatter", "on" }, { "splatterhead", "on" } },
      k_port_string_id_survival_splattered_buck, k_port_string_id_survival_splattered_buck_description, 0x60006 },
};
s_multiplayer_customized_model_permutation g_survival_bodies[k_retail_bodies + k_extra_bodies];
s_object_region_permutation g_survival_body_overrides[k_extra_bodies][k_max_overrides];
s_multiplayer_customized_model_region g_survival_regions[k_max_regions];
s_multiplayer_customized_model_character g_survival_character;
const void *g_survival_source = NULL;        // the tag's character and body list the copy was made from
const void *g_survival_source_bodies = NULL;

s_multiplayer_customized_model_character *model_customization_add_extra_bodies(s_multiplayer_customized_model_character *character)
{
    if (character->regions.count() <= k_body_region || character->regions.count() > k_max_regions)
        return character;
    const s_multiplayer_customized_model_region &region = character->regions[k_body_region];
    if (region.permutations.count() != k_retail_bodies)
        return character; // not the retail list
    if (g_survival_source == character && g_survival_source_bodies == (const void *)region.permutations.address)
        return &g_survival_character; // made for this map's tag
    s_multiplayer_customized_model_permutation bodies[k_retail_bodies + k_extra_bodies];
    s_object_region_permutation overrides[k_extra_bodies][k_max_overrides];
    long override_counts[k_extra_bodies];
    for (long i = 0; i < k_retail_bodies; ++i)
        bodies[i] = region.permutations[i];
    for (long e = 0; e < k_extra_bodies; ++e) {
        const s_extra_body &extra = k_extra_bodies_definition[e];
        const s_multiplayer_customized_model_permutation &base = bodies[extra.base];
        long count = 0;
        for (long i = 0; i < base.overrides.count() && count < k_max_overrides; ++i)
            overrides[e][count++] = base.overrides[i];
        for (long i = 0; i < 2 && extra.parts[i][0]; ++i) {
            const long region_name = (long)port_string_id_from_name(extra.parts[i][0]);
            const long permutation_name = (long)port_string_id_from_name(extra.parts[i][1]);
            if (!region_name || !permutation_name || count >= k_max_overrides)
                return character; // this map's strings lack a part: the retail list
            overrides[e][count].region_name = region_name;
            overrides[e][count].permutation_name = permutation_name;
            ++count;
        }
        override_counts[e] = count;
        s_multiplayer_customized_model_permutation &body = bodies[k_retail_bodies + e];
        body = base;
        body.name = extra.name;
        body.description = extra.description;
        body.flags = 1; // locked until its achievement, as the retail characters
        body.unlockable = (long)port_string_id_translate(extra.achievement);
    }
    memcpy(g_survival_body_overrides, overrides, sizeof(overrides));
    for (long e = 0; e < k_extra_bodies; ++e) {
        s_multiplayer_customized_model_permutation &body = bodies[k_retail_bodies + e];
        body.overrides.s_tag_block::count = override_counts[e];
        body.overrides.address = (void *)g_survival_body_overrides[e];
    }
    memcpy(g_survival_bodies, bodies, sizeof(bodies));
    for (long i = 0; i < character->regions.count(); ++i)
        g_survival_regions[i] = character->regions[i];
    g_survival_regions[k_body_region].permutations.address = (void *)g_survival_bodies;
    g_survival_regions[k_body_region].permutations.s_tag_block::count = k_retail_bodies + k_extra_bodies;
    g_survival_character = *character;
    g_survival_character.regions.address = (void *)g_survival_regions;
    g_survival_source = character;
    g_survival_source_bodies = (const void *)region.permutations.address;
    return &g_survival_character;
}
}
#endif

s_multiplayer_customized_model_character *get_multiplayer_customized_model_character(e_player_model_choice player_model_choice)
{
    if (!global_game_globals || global_game_globals->survival_globals.index == NONE)
        return NULL;
    const s_survival_globals_definition *survival = TAG_TRY_AND_GET(
        'smdt', s_survival_globals_definition, global_game_globals->survival_globals.index);
    if (!survival)
        return NULL;

    const long character_name = player_model_choice == spartan ? 197 : 198;
    const s_tag_block &characters = survival->armor_customizations;
    for (long i = 0; i < characters.count; ++i)
    {
        s_multiplayer_customized_model_character *character =
            TAG_BLOCK_GET_ELEMENT(&characters, i, s_multiplayer_customized_model_character);
        if (character->name == character_name) {
#if defined(HALO3_64BIT)
            if (player_model_choice == spartan)
                return model_customization_add_extra_bodies(character);
#endif
            return character;
        }
    }
    return NULL;
}

void model_customization_get_overrides_for_placement(struct s_player_appearance const * _sym_p0, struct object_placement_data * _sym_p1)
{
    if (game_is_ui_shell() && _sym_p1->scenario_datum_index != NONE)
    {
        const long object_index = _sym_p1->object_identifier.find_object_index();
        if (object_index != NONE)
        {
            const bool default_preview = object_index == user_interface_find_menu_character(_sym_p0, NONE);
            emblems_set_unit_preview(object_index, _sym_p0->emblem, default_preview);
        }
    }

    s_multiplayer_customized_model_character *model = get_multiplayer_customized_model_character((e_player_model_choice)_sym_p0->player_model_choice);
    if (model && _sym_p0->player_model_choice >= 0 && (unsigned long)_sym_p0->player_model_choice < 2) {
        const unsigned char *choices = _sym_p0->model_permutations[_sym_p0->player_model_choice];
        for (long region_index = 0; region_index < 4; ++region_index) {
            s_multiplayer_customized_model_region *region_data = &model->regions[region_index];
            if (choices[region_index] < region_data->permutations.count()) {
                s_multiplayer_customized_model_permutation *choice = &region_data->permutations[choices[region_index]];
                for (long i = 0; i < choice->overrides.count(); ++i) {
                    s_object_region_permutation *override_data = &choice->overrides[i];
                    _sym_p1->region_permutations[_sym_p1->region_permutation_count].region_name = override_data->region_name;
                    _sym_p1->region_permutations[_sym_p1->region_permutation_count].permutation_name = override_data->permutation_name;
                    ++_sym_p1->region_permutation_count;
                }
            }
        }
#if defined(HALO3_64BIT)
        // PC: the bug-splattered Buck without his helmet has no helmet splatter (as sergeant_splatter_nohelmet)
        const long helmet_off = (long)port_string_id_from_name("off");
        const long splatterhead = (long)port_string_id_from_name("splatterhead");
        bool no_helmet = false;
        for (long i = 0; i < _sym_p1->region_permutation_count; ++i)
            if (_sym_p1->region_permutations[i].region_name == (long)port_string_id_from_name("helmet") &&
                _sym_p1->region_permutations[i].permutation_name == helmet_off)
                no_helmet = true;
        if (no_helmet && splatterhead)
            for (long i = 0; i < _sym_p1->region_permutation_count; ++i)
                if (_sym_p1->region_permutations[i].region_name == splatterhead)
                    _sym_p1->region_permutations[i].permutation_name = helmet_off;
#endif
    }
}
