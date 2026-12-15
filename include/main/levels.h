#ifndef MAIN_LEVELS_H
#define MAIN_LEVELS_H

#include "cseries/async_types.h"
#include "game/game_types.h"
#include <stddef.h>

// Functions defined in src/blamlibxbox/levels.cpp that other units call.

// ODST: nine insertion points per map (Halo 3: four), each with the map it returns from, a Firefight mission and
// flags. Retail data_new("campaign insertions", 32, 0xba8) (0x820b5b94) and levels_add_map (0x82373940).
const long k_levels_maximum_insertion_points = 9;

struct levels_insertion_datum
{
    short identifier;
    short insertion_count; // visible insertions; the entries keep their mapinfo slots
    long unique_id;
    wchar_t names[k_levels_maximum_insertion_points][32];
    wchar_t descriptions[k_levels_maximum_insertion_points][128];
    unsigned char zone_sets[k_levels_maximum_insertion_points];
    // the map this insertion is reached from (the hub's return points: mapinfo flag 0x8), else -1
    long return_map_ids[k_levels_maximum_insertion_points];
    // the Firefight mission of a Firefight insertion (mapinfo flag 0x1), else -1
    long survival_mission_ids[k_levels_maximum_insertion_points];
    unsigned char flags[k_levels_maximum_insertion_points]; // the mapinfo insertion flags, bits 0-3
};
static_assert(sizeof(levels_insertion_datum) == 0xba8, "ODST levels_insertion_datum");
static_assert(offsetof(levels_insertion_datum, descriptions) == 0x248, "levels_insertion_datum.descriptions");
static_assert(offsetof(levels_insertion_datum, zone_sets) == 0xb48, "levels_insertion_datum.zone_sets");
static_assert(offsetof(levels_insertion_datum, return_map_ids) == 0xb54, "levels_insertion_datum.return_map_ids");
static_assert(offsetof(levels_insertion_datum, survival_mission_ids) == 0xb78,
    "levels_insertion_datum.survival_mission_ids");
static_assert(offsetof(levels_insertion_datum, flags) == 0xb9c, "levels_insertion_datum.flags");

struct s_cache_file_resource_element_set;
struct s_data_array;
struct s_datum;
struct s_levels_campaign_source;


extern "C" bool levels_try_and_get_insertion(long unique_id, levels_insertion_datum *result);
extern "C" long levels_find_campaign_for_map_name(const char *name);
extern "C" short levels_get_campaign_map_index(long campaign_id, long map_id);
extern "C" long levels_get_default_multiplayer_map_id(void);
extern "C" bool levels_is_map_type_allowed(long type);
extern "C" void levels_get_multiplayer_map_ids(long *unique_ids, long *count);
extern "C" char *levels_get_map_scenario_path(long campaign_id, long map_id, char *name, long name_size);
extern "C" bool levels_try_and_get_datum(s_data_array *data, int unique_id, s_datum *result);
extern "C" unsigned char levels_is_index_in_range(const s_cache_file_resource_element_set *set, long index);
extern "C" void levels_get_campaign_map_ids(long campaign_id, long *map_ids, long *count);
extern "C" void levels_update(void);
struct s_levels_enumeration_task;
extern "C" e_async_completion levels_enumerate_info_files(s_levels_enumeration_task *task);
extern "C" void levels_add_campaign(const s_levels_campaign_source *source, bool byte_swap, const char *map_directory, bool downloadable);
e_map_id levels_get_campaign_next_map_id(e_campaign_id campaign_id, e_map_id map_id);

// PC: a map flag no mapinfo sets: an add-on map whose .map file was not beside its .mapinfo when it was enumerated
const long k_levels_map_flag_port_map_missing = 15;
// PC: the index of a map in its campaign for the profiles' campaign progress, achievements and rewards: as
// levels_get_campaign_map_index, but -1 for an add-on campaign that keeps no progress (Digsite, odst_campaign_maps.h)
extern "C" short levels_get_campaign_progress_map_index(long campaign_id, long map_id);

void levels_initialize_for_new_map();
void levels_dispose_from_old_map();

extern "C" void levels_initialize(void);
extern "C" void levels_dispose(void);
#endif // MAIN_LEVELS_H
