#ifndef GAME_CAMPAIGN_METAGAME_GLOBALS_H
#define GAME_CAMPAIGN_METAGAME_GLOBALS_H

#include <stddef.h>
#include "memory/static_arrays.h"
#include "objects/damage_reporting_types.h"

enum { k_campaign_metagame_medal_count = 43 };

// match: 0x219420: byte alignment keeps the identifier copy as a byte loop instead of two word copies.
#pragma pack(push, 1)
struct s_campaing_metagame_player
{
  unsigned char identifier[8];
  long pending;
  union { long total; long awarded_bonus; };
  union { long bonus; long bonus_difference; };
  long score;
  unsigned short values[30][8];
  // Keep the existing cmrp chunk stride and its following score fields.
  unsigned short medal_counts[k_campaign_metagame_medal_count];
  bool medal_counts_initialized;
  signed char weapon_spree_category;
  long kill_spree_count;
  long weapon_spree_count;
  unsigned short weapon_kill_counts[k_damage_reporting_type_count];
  unsigned char completion_flags;
  long magnum_headshot_count;
  long last_death_tick;
  long boarding_target;
  // ODST's betrayals by victim (its player record's bytes at +0x18, [category][kind]), which the report's betrayal
  // pages show. The casualty maps name categories 3 and 12..17; ODST's own table has 30 rows, this one 18 to fit.
  unsigned char casualties[18][8];
  unsigned char reserved_bucket_storage[
      0x380 - sizeof(values) - sizeof(medal_counts) - sizeof(medal_counts_initialized) - sizeof(weapon_spree_category)
      - sizeof(kill_spree_count) - sizeof(weapon_spree_count) - sizeof(weapon_kill_counts) - sizeof(completion_flags)
      - sizeof(magnum_headshot_count) - sizeof(last_death_tick) - sizeof(boarding_target) - sizeof(casualties)
      - sizeof(long)];
  long score_balance; // ODST owner balance at +0x14, stored in the PC checkpoint's reserved space.
  union { long extra[8]; c_static_array<long, 8> style_kills; };
  long ai_kills;
  long timer0;
  long points;
  long timer1;
  long last_delta;
  long timer2;
  unsigned short sums[8];
  long total_kills;
  long extra_total;
  unsigned char valid;
  unsigned char : 8;
  unsigned char : 8;
  unsigned char : 8;
  long scaled;
};

#pragma pack(pop)

// The first eight bytes are copied from the object's metagame tag definition.
struct s_campaign_metagame_damage_definition
{
  unsigned char flags;
  signed char category;
  signed char kind;
  char reserved3;
  short score;
  short reserved6;
};


struct s_campaing_metagame_damage_event {
  union {
    s_campaign_metagame_damage_definition definition;
    struct {
      unsigned char flags; signed char category; signed char kind; char reserved3;
      short score; short reserved6;
    };
  };
  long time;
  long player_index;
  signed char style;
  unsigned char special_medals;
  bool emp_medal;
};

struct s_campaing_metagame_globals
{
    // Boarding awards follow the displaced unit after it leaves the seat.
    struct s_boarded_unit
    {
        long object_index;
        long end_tick;
        long medal;
    } boarded_units[8];
    unsigned char reserved_boarding[0x68 - sizeof(boarded_units)];
    s_campaing_metagame_player players[4];
    c_static_array<s_campaing_metagame_damage_event, 256> events;
    long event_count;
    long flags;
    float time_multiplier;
    float final_score;
};

struct s_campaign_metagame_report
{
    long campaign_id;
    long map_id;
    short difficulty;
    short insertion_point;
    bool firefight;
    unsigned long primary_skulls;
    unsigned long secondary_skulls;
    long elapsed_ticks;
    long player_count;
    long waves_started;
    long rounds_started;
    long sets_started;
    float player_scale;
    float skull_scale;
    float time_multiplier;
    float final_score;
    s_campaing_metagame_player players[4];
};

typedef char campaign_metagame_damage_definition_size[(sizeof(s_campaign_metagame_damage_definition) == 8) ? 1 : -1];
typedef char campaign_metagame_damage_event_size[(sizeof(s_campaing_metagame_damage_event) == 0x14) ? 1 : -1];
typedef char campaign_metagame_event_emp_medal_offset[(offsetof(s_campaing_metagame_damage_event, emp_medal) == 0x12) ? 1 : -1];
typedef char campaign_metagame_player_score_offset[(offsetof(s_campaing_metagame_player, score) == 0x14) ? 1 : -1];
typedef char campaign_metagame_player_buckets_offset[(offsetof(s_campaing_metagame_player, values) == 0x18) ? 1 : -1];
typedef char campaign_metagame_player_timer_offset[(offsetof(s_campaing_metagame_player, timer2) == 0x3cc) ? 1 : -1];
typedef char campaign_metagame_player_scaled_offset[(offsetof(s_campaing_metagame_player, scaled) == 0x3ec) ? 1 : -1];
typedef char campaign_metagame_player_size[(sizeof(s_campaing_metagame_player) == 0x3f0) ? 1 : -1];
typedef char campaign_metagame_events_offset[(offsetof(s_campaing_metagame_globals, events) == 0x1028) ? 1 : -1];
typedef char campaign_metagame_flags_offset[(offsetof(s_campaing_metagame_globals, flags) == 0x242c) ? 1 : -1];
typedef char campaign_metagame_globals_size[(sizeof(s_campaing_metagame_globals) == 0x2438) ? 1 : -1];

extern "C" __declspec(thread) s_campaing_metagame_globals *g_campaing_metagame_globals;

#endif
