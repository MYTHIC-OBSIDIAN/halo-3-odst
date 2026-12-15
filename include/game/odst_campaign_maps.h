#ifndef GAME_ODST_CAMPAIGN_MAPS_H
#define GAME_ODST_CAMPAIGN_MAPS_H

// Halo 3: ODST's first campaign map, which the loader prefetches from the main menu and which the campaign setup
// defaults to (Halo 3's was levels\solo\005_intro, map id 0xbbd).
//   loading_get_campaign_map (ODST 0x82094488): li r11,1; li r10,0x1004 as the default campaign / map id.
//   loading_get_next_scenario_path (ODST 0x823745e0): 'levels\atlas\c100\c100' (0x82048f60), cmpwi map,0x1004.
#define k_campaign_intro_scenario_path "levels\\atlas\\c100\\c100"
enum
{
    k_campaign_intro_campaign_id = 1,
    k_campaign_intro_map_id = 0x1004,
};

// PC: Digsite, the restored pre-release missions (the Switch Lobby's DIGSITE): an add-on campaign of its own
// (<data>/dlc/Digsite: digsite.campaign, a .mapinfo, its pictures and its .map per mission). Its missions are not
// ODST's campaign: they leave the profiles' campaign progress, achievements and saved game alone, a won mission returns
// to the lobby (Rooftops' and Underground's ends go back to Mombasa Streets, Mombasa Streets' beacons to them: the
// maps' game progression, main_game.cpp), and its lobby lists every one of them unlocked.
enum
{
    k_digsite_campaign_id = 100,
    k_digsite_first_map_id = 19000, // Mombasa Streets (h100), Rooftops (sc110), Underground (sc100): 19000..19002
};

#endif // GAME_ODST_CAMPAIGN_MAPS_H
