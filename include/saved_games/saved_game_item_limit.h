#ifndef SAVED_GAMES_SAVED_GAME_ITEM_LIMIT_H
#define SAVED_GAMES_SAVED_GAME_ITEM_LIMIT_H

// How many content items a profile's catalogue holds (its saved games, then the downloadable content), and so how many
// maps, game types and films the lists show. The console's 151; the port's many more (Import 360 Content
// can bring in a console's whole collection), its arrays sized to match: the catalogue's (content_catalogue.cpp,
// content_catalogue_tasks.cpp, c_controller.cpp) and the map, game type and film lists' (gui_selected_items_*).
#if !defined(_XBOX) || defined(__clang__)
#define k_saved_game_item_maximum 2048
// The catalogue's items kept for the downloadable content's packages after the saved games (content_catalogue_tasks.cpp)
#define k_content_catalogue_marketplace_reserve 16
#else
#define k_saved_game_item_maximum 151
#endif

#endif // SAVED_GAMES_SAVED_GAME_ITEM_LIMIT_H
