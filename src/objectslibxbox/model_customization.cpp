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

// PC: Firefight's Variant choice for Romeo and Buck, the looks Halo: MCC added: the injured Romeo and the
// bug-splattered Buck (the campaign's romeo_damaged and sergeant_splatter variants), made from parts the original's
// Firefight variant (odst_mp) already has: the broken chest for Romeo, the splatter on the armor and helmet for Buck.
// It takes the left shoulder region, which has one choice in ODST and no row on its appearance screen but is saved
// in the profile and sent over System Link like the others: 0 no, 1 yes. The tags are read-only, so the character
// is answered with a copy whose left shoulder region holds the two choices. Romeo's unlocks with NMPD HQ, Buck's
// with Data Hive (model_customization_variant_unlockable); other characters have none.
namespace {
enum { k_variant_region = 1, k_body_region = 3, k_romeo_body = 3, k_buck_body = 4, k_max_regions = 8 };
s_multiplayer_customized_model_permutation g_variant_choices[2];
s_multiplayer_customized_model_region g_variant_regions[k_max_regions];
s_multiplayer_customized_model_character g_variant_character;
const void *g_variant_source = NULL;          // the tag's character and regions the copy was made from
const void *g_variant_source_regions = NULL;

s_multiplayer_customized_model_character *model_customization_add_variant(s_multiplayer_customized_model_character *character)
{
    const long count = character->regions.count();
    if (count <= k_body_region || count > k_max_regions)
        return character;
    if (g_variant_source == character && g_variant_source_regions == (const void *)character->regions.address)
        return &g_variant_character; // made for this map's tag
    const s_multiplayer_customized_model_region &shoulder = character->regions[k_variant_region];
    if (shoulder.permutations.count() != 1 || shoulder.permutations[0].overrides.count() != 0)
        return character; // not the retail region
    s_multiplayer_customized_model_permutation choices[2];
    choices[0] = shoulder.permutations[0];
    choices[0].name = k_port_string_id_survival_variant_no;
    choices[0].description = k_port_string_id_survival_variant_no_description;
    choices[0].flags = 0;
    choices[0].unlockable = 0;
    choices[1] = choices[0];
    choices[1].name = k_port_string_id_survival_variant_yes;
    choices[1].description = k_port_string_id_survival_variant_yes_description;
    memcpy(g_variant_choices, choices, sizeof(choices));
    for (long i = 0; i < count; ++i)
        g_variant_regions[i] = character->regions[i];
    g_variant_regions[k_variant_region].permutations.address = (void *)g_variant_choices;
    g_variant_regions[k_variant_region].permutations.s_tag_block::count = 2;
    g_variant_character = *character;
    g_variant_character.regions.address = (void *)g_variant_regions;
    g_variant_source = character;
    g_variant_source_regions = (const void *)character->regions.address;
    return &g_variant_character;
}
}

// The achievement (a hidden unlockable) a body's variant needs: Romeo's NMPD HQ, Buck's Data Hive; NONE: no variant.
long model_customization_variant_unlockable(long body)
{
    if (body == k_romeo_body)
        return (long)port_string_id_translate(0x60004); // _achievement_beat_sc140
    if (body == k_buck_body)
        return (long)port_string_id_translate(0x60006); // _achievement_beat_l200
    return NONE;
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
                return model_customization_add_variant(character);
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
        // PC: the Variant (the left shoulder's choice 1): Romeo's broken chest, Buck's splatter, the helmet's only with
        // the helmet on (as sergeant_splatter_nohelmet). The profile allows it only where it is unlocked.
        if (_sym_p0->player_model_choice == spartan && choices[k_variant_region] == 1) {
            const long body = choices[k_body_region];
            bool helmet_off = false;
            const long helmet = (long)port_string_id_from_name("helmet");
            const long off = (long)port_string_id_from_name("off");
            for (long i = 0; i < _sym_p1->region_permutation_count; ++i)
                if (_sym_p1->region_permutations[i].region_name == helmet && _sym_p1->region_permutations[i].permutation_name == off)
                    helmet_off = true;
            const char *parts[2][2] = { { NULL, NULL }, { NULL, NULL } };
            if (body == k_romeo_body) {
                parts[0][0] = "chest"; parts[0][1] = "broken";
            } else if (body == k_buck_body) {
                parts[0][0] = "splatter"; parts[0][1] = "on";
                if (!helmet_off) {
                    parts[1][0] = "splatterhead"; parts[1][1] = "on";
                }
            }
            for (long i = 0; i < 2 && parts[i][0]; ++i) {
                const long region_name = (long)port_string_id_from_name(parts[i][0]);
                const long permutation_name = (long)port_string_id_from_name(parts[i][1]);
                if (region_name && permutation_name &&
                    _sym_p1->region_permutation_count < (long)NUMBEROF(_sym_p1->region_permutations)) {
                    _sym_p1->region_permutations[_sym_p1->region_permutation_count].region_name = region_name;
                    _sym_p1->region_permutations[_sym_p1->region_permutation_count].permutation_name = permutation_name;
                    ++_sym_p1->region_permutation_count;
                }
            }
        }
#endif
    }
}
