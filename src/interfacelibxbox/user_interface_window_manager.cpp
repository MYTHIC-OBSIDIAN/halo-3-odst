// interfacelibxbox/user_interface_window_manager.obj: from the records 0x8b958 0x8c860 0x8c9a8 0x8ca78 0x8cce8 0x8d8e8 0x8dbd0 0xa0198 0x18e918 0x18ec50 0x1913a0 0x2119c0 0x46f610 0x47a4e8 0x47ec30 0x47f008 0x47f168 0x47f500 0x47f640 0x47f6d8 0x47fb10 0x4818d0 0x481e40 0x482078 0x4820f8 0x482250 0x482418 0x482480 0x4825a8 0x482628 0x482698 0x4827b8 0x4829c0 0x482a40 0x499c08 0x4ae088 0x70a550 0x70cc60
// @address 0x73a248 ?render_globals@c_rasterizer@@2Us_rasterizer_render_globals@@A
// @address 0x11401e8 g_controller_globals
// @address 0xf283c8 g_network_session_interface_local_users
// @address 0x1143b50 g_gui_error_manager
// @address 0x7c341c g_lobby_location_manager
#define XVIDEO_MODE XDK_VIDEO_MODE
#include "interface/user_interface_pda.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmap_group_definitions.h"
#include "input/input.h"
#include "input/input_abstraction.h"
#include "input/input_abstraction_types.h"
#include "input/input_abstraction_keyboard.h"
#include "input/input_xenon.h"
#include "interface/model_widget_definition.h"
#include "math/function_definitions.h"
#include "math/matrix_math_functions.h"
#include "math/real_math_functions.h"
#include "render/render.h"
#include "render/render_camera_types.h"
#include "render/render_cameras.h"
#include "rasterizer/rasterizer_viewport_state.h"
#include <float.h>
#include <math.h>
#include "cutscene/cinematics.h"
#include "objects/objects.h"
#include "objects/object_datum.h"
#include "scenario/scenario_object_names.h"
#include "scenario/scenario_cutscene_flag.h"
#include "game/game_time_access.h"
#include "game/game_time.h"
#include "game/game_time_inline.h"
#include "text/rasterizer_draw_string_types.h"
#include "text/font_id_types.h"
#include "cseries/cseries_unicode.h"
#include "interface/user_interface_objectives.h"
#include "text/unicode.h"
#include "game/odst_tls_globals.h"
#include "game/game_globals_storage.h"
#include "game/game_progression.h"
#include "game/player_mapping_globals.h"
#include "game/player_mapping_types.h"
#include "game/players.h"
#include "game/player_data.h"
#include "game/player_types.h"
#include "interface/c_gui_list_widget.h"
#include "scenario/scenario.h"
#include "scenario/scenario_tag.h"
#include "scenario/scenario_structure_bsp_reference.h"
#include "structures/structure_design_types.h"
#include "interface/user_interface_shared_globals.h"
#include "sound/game_sound.h"
#include "sound/sound_cache_file_definitions.h"
#include "sound/sound_data.h"
#include "sound/sound_datum.h"
#include "sound/sound_manager.h"
#include "sound/sound_manager_runtime_types.h"
#include "interface/gui_screens/start_menu/panes/settings_appearance_emblem/start_menu_settings_appearance_emblem.h"
#include "interface/gui_screens/start_menu/panes/settings_appearance_colors/start_menu_settings_appearance_colors.h"
#include "interface/gui_screens/start_menu/gui_start_menu_hq_transfers_item_selected.h"
#include <xtl.h>
#include "cseries/language.h"
#undef XVIDEO_MODE
#include "math/real_math.h"
#include "interface/c_player_marketplace.h"
#include "interface/window_manager_dependencies.h"
#include "tag_files/string_ids.h"
#include "interface/gui_screens/start_menu/start_menu_string_ids.h"
#include "interface/gui_player_select_screen_widget.h"
#include "interface/gui_screens/game_details/gui_game_details_string_ids.h"
#include "networking/logic/network_search_types.h"
#include "interface/gui_location_manager.h"
#include "networking/session/network_session_interface_user_externs.h"
#include "interface/gui_custom_bitmap_storage_item.h"
#include "interface/gui_screen_construction.h"
#include "main/loading.h"
// @flags /TP /O2 /Oc
#include "text/font_cache_lock.h"
#include "text/font_cache_types.h"
#include "interface/gui_widget_hierarchy.h"
#include "interface/user_interface_squad_session.h"
#include "interface/gui_custom_bitmap_storage.h"
#include "interface/user_interface_utilities.h"
#include "cseries/async.h"
#include "rasterizer/rasterizer_dx9_dynamic_geometry.h"
#include "interface/gui_network_session_advertisement_types.h"
#include "memory/tls_globals.h"
#include "scenario/scenario.h"
#include "math/real_math_types.h"
#include "interface/controller_types.h"
#include "interface/c_deletable.h"
#include <string.h>
#include <stddef.h>
#include "memory/basic_buffer.h"
#include "memory/static_arrays.h"
#include "multithreading/synchronized_value.h"
#include "memory/data_types.h"
#include "tag_files/tag_types.h"
#include "shell/shell.h"
#include "game/game_globals_storage.h"
#include "multithreading/synchronization.h"
#include "cseries/crt_xdk.h"
#include "multithreading/synchronization_types.h"
#include "game/game.h"
#include "game/player_in_game_iterator.h"
#include "interface/gui_screens/scoreboard/gui_screen_scoreboard.h"
#include "interface/user_interface.h"
#include "interface/user_interface_controller_globals.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_session.h"
#include "networking/logic/network_session_interface.h"
#include "simulation/simulation.h"
#include "interface/c_player_profile_storage.h"
#if !defined(_XBOX) || defined(__clang__)
#include "interface/interface_constants.h"
#include "interface/interface_constants_inline.h"
#endif
#include "interface/user_interface_messages.h"
#include "interface/user_interface_networking.h"
#include "rasterizer/rasterizer_main.h"
#include "rasterizer/rasterizer.h"
#include "sound/sound_classes.h"
#include "text/font_cache.h"
#include "interface/user_interface_window_manager.h"
#if defined(HALO3_64BIT)
#include "bitmaps/bitmap_hardware_resource.h"
#include "tag_files/tag_resource_cache_controller_demand_collector.h"
#include "tag_files/tag_resource_types.h"
#endif
#include "interface/gui_screens/campaign/gui_screen_campaign_options.h"
#include "interface/gui_screens/campaign/gui_screen_download_widget.h"
#include "interface/gui_screens/director/gui_screen_observer_camera_list.h"
#include "interface/gui_screens/game_details/gui_game_details.h"
#include "interface/gui_screens/start_menu/panes/settings_camera/start_menu_settings_camera.h"
#include "interface/gui_screens/start_menu/panes/settings_display/start_menu_settings_display.h"
#include "interface/gui_screens/gui_screen_in_progress.h"
#include "interface/gui_screens/start_menu/panes/hq_screenshots/gui_start_menu_hq_screenshots_submenu.h"
#include "interface/gui_screens/start_menu/panes/settings_appearance_model/start_menu_settings_appearance_model.h"
#include "interface/gui_screens/pregame_lobby/gui_screen_pregame_lobby_theater.h"
#include "interface/gui_screens/director/gui_screen_take_screenshot.h"
#include "interface/window_manager_network_api.h"
#include "networking/online/online_friend_xenon.h"
#include "memory/data.h"
#include "bink/bink_playback.h"
#include "game/players.h"
#include "saved_games/content_catalogue.h"
#include "interface/user_interface_error_manager.h"
#include "interface/gui_screens/alert/gui_screen_alert.h"
#include "interface/gui_screens/saved_film/gui_screen_saved_film_control_pad.h"
#include "sound/game_sound_definitions.h"
#include "rasterizer/rasterizer_video_mode_types.h"
#include "interface/user_interface_sound_effect_types.h"
#include "interface/user_interface_sound.h"
#include "interface/gui_data.h"
#include "interface/gui_screens/pregame_lobby/gui_screen_pregame_selection.h"
#include "interface/game_tag_parser.h"
#include "interface/c_controller.h"
#include "game/game_time_types.h"
#include "interface/gui_widget.h"
#include "interface/window_manager_screen_header_types.h"
#include "text/font_cache_globals_types.h"
#include "interface/ui_allocation_marker_types.h"
#include "cache/cache_files.h"
#include "interface/c_gui_widget.h"
#include "main/game_preferences.h"
#include "interface/user_interface_allocation.h"
#include "interface/c_player_profile.h"
#include "multithreading/thread_tls.h"
static const float k_window_manager_depth_epsilon = 0.0001f;
// @address 0x4825a8 ?get_screen_below@c_window_manager@@QAAPAVc_gui_screen_widget@@W4e_window_index@@PAV2@@Z
// @address 0x47fb10 ?allocate_named_screen@c_window_manager@@AAAPAVc_gui_screen_widget@@J@Z
#include <ppcintrinsics.h>

#include "interface/gui_widget_types.h"
#include "interface/c_gui_bitmap_widget.h"
#include "interface/gui_model_widget_types.h"
#include "interface/user_interface_text_render.h"


struct s_event_record;
#include "interface/c_window_manager.h"




template<typename t_type> class c_robust_pointer;
#include "interface/gui_render_data_size_types.h"
#pragma pack(push, 4)
#include "interface/c_gui_screen_widget.h"

#pragma pack(pop)
#include "interface/gui_screens/boot_betrayer/gui_screen_boot_betrayer.h"

#include "text/font_cache_thread_state_types.h"

#include "interface/user_interface_dialog_globals.h"

#include "interface/gui_screens/dialog/gui_screen_dialog.h"
#include "interface/gui_screens/start_menu/panes/game_editor/start_menu_game_editor.h"

#include <new>

static __forceinline void window_manager_critical_section_enter(long index);
static __forceinline void window_manager_critical_section_leave(long index);
template<typename t_type> static __forceinline void store_ordered(t_type *destination, t_type value);


// @address 0x8973c0 g_loading_cache_controller_storage

#include "saved_games/content_catalogue_types.h"
#include "interface/user_interface_controller.h"

#include "rasterizer/rasterizer_render_globals_types.h"


#include <stdlib.h>



#include "sound/sound_classes_types.h"
#include "sound/sound_class_definitions.h"
#include "sound/sound_globals_reference_types.h"
#include "game/game_globals.h"
#include "bink/bink_playback_types.h"




#include "interface/gui_pregame_setup_manager_types.h"
#include "interface/gui_pregame_setup_manager.h"

#include "interface/c_gui_text_widget.h"

// the window manager's render pass for one window: snapshot each screen's assembled render list under the
// font cache lock, then draw the entries that fall between the projection planes
struct s_window_manager_render_snapshot
{
    __declspec(align(4)) unsigned char render_data_buffer[k_render_data_size_large];
    long buffer_size;
    s_window_manager_render_list_entry render_list[384];
    long current_count;
};
class window_manager_render_font_cache_lock
{
public:
    __forceinline window_manager_render_font_cache_lock()
    {
        m_state.active = 0;
        if (g_font_cache_globals == 0) {
            window_manager_critical_section_enter(37);
            m_state.active = 1;
            g_font_cache_globals = &g_internal_font_cache_globals;
        }
    }
    __forceinline ~window_manager_render_font_cache_lock() { font_cache_unlock(&m_state); }
private:
    s_font_cache_thread_state m_state;
};

template<typename t_type> struct s_ordered
{
    __forceinline s_ordered(t_type initial_value) { t_type *pointer = &value; *pointer = initial_value; }
    t_type value;
};

#include "interface/virtual_keyboard_task.h"

class __declspec(novtable) wm_string_verify_task : public c_string_verify_task
{
public:
    __forceinline wm_string_verify_task(const char *file, long line) : c_string_verify_task(file, line) {}
private:
#if !defined(_WIN64) && !defined(__LP64__)
    char m_data[0x848 - sizeof(c_string_verify_task)];
#endif
};

#include "networking/logic/storage/network_http_buffer_downloader.h"

#include "networking/logic/storage/dynamic_matchmaking_hopper_statistics_types.h"
#include "networking/logic/storage/network_http_blf_simple_downloader.h"
#include "interface/gui_screens/pregame_lobby/gui_screen_postgame_lobby.h"


// screens with out-of-line constructors
#include "interface/gui_screens/start_menu/gui_screen_start_menu.h"
typedef char window_manager_game_editor_size[(sizeof(void *) != 4 || ((sizeof(c_start_menu_game_editor) == 0x1e0d8))) ? 1 : -1];
#include "interface/gui_screens/start_menu/panes/hq_service_record_file_share/gui_start_menu_hq_service_record_file_share.h"
typedef char window_manager_dialog_screen_size[(sizeof(void *) != 4 || ((sizeof(c_gui_dialog_screen_widget) == 6848))) ? 1 : -1];

#include "interface/gui_screens/game_options/gui_screen_game_options.h"

// the start menu panes
#include "interface/gui_screens/start_menu/start_menu_pane_screen_widget.h"

#include "interface/gui_screens/start_menu/panes/game_campaign/start_menu_game_campaign.h"
#include "interface/gui_screens/start_menu/panes/game_multiplayer/start_menu_game_multiplayer.h"
#include "interface/gui_screens/start_menu/panes/settings/start_menu_settings.h"
#include "interface/gui_screens/start_menu/panes/game_saved_film/start_menu_game_saved_film.h"
#include "interface/gui_screens/start_menu/panes/settings_controls/start_menu_settings_controls.h"
#if !defined(_XBOX) || defined(__clang__)
#include "port_start_menu_settings.h"
c_gui_screen_widget *port_allocate_settings_pane(long name);
#endif
#include "interface/gui_screens/start_menu/panes/settings_controls_button/start_menu_settings_controls_button.h"
#include "interface/gui_screens/start_menu/panes/settings_controls_thumbstick/start_menu_settings_controls_thumbstick.h"
#include "interface/gui_screens/start_menu/gui_start_menu_hq_transfers.h"

#include "interface/gui_screens/start_menu/panes/hq_service_record/gui_start_menu_hq_service_record.h"

#include "interface/gui_screens/start_menu/panes/settings_appearance/start_menu_settings_appearance.h"

// other screens
#include "interface/gui_screens/screen_error_dialog_ok.h"

#include "interface/gui_screens/main_menu/gui_screen_main_menu.h"

#include "interface/gui_screens/start_menu/panes/hq_service_record_file_share/gui_start_menu_hq_service_record_file_share_choose_category.h"
#include "interface/gui_screens/start_menu/panes/hq_service_record_file_share/gui_start_menu_hq_service_record_file_share_choose_item.h"
#include "interface/gui_screens/start_menu/panes/hq_service_record_file_share/gui_start_menu_hq_service_record_file_share_item_selected.h"

#include "interface/gui_screens/campaign/gui_screen_campaign_options.h"

#include "interface/gui_screens/campaign/gui_screen_campaign_select_difficulty.h"

#include "interface/gui_screens/campaign/gui_screen_campaign_select_level.h"

#include "interface/gui_screens/pregame_lobby/gui_screen_pregame_lobby_campaign.h"

#include "interface/gui_screens/pregame_lobby/gui_screen_pregame_lobby_matchmaking.h"

#include "interface/gui_screens/pregame_lobby/gui_screen_pregame_lobby_multiplayer.h"

#include "interface/gui_screens/pregame_lobby/gui_screen_pregame_lobby_mapeditor.h"

#include "interface/gui_screens/pregame_lobby/gui_screen_pregame_switch_lobby.h"
#include "interface/gui_screens/pregame_lobby/advanced_screen/gui_screen_matchmaking_advanced_options.h"
#include "interface/gui_screens/game_browser/gui_game_browser.h"

#include "interface/gui_screens/gui_screen_maximum_party_size.h"

#include "interface/gui_screens/alpha/gui_screen_alpha_legal.h"

#include "interface/gui_screens/alpha/gui_screen_alpha_motd.h"

#include "interface/gui_screens/carnage_report/gui_screen_carnage_report.h"

#include "interface/gui_screens/scoreboard/gui_screen_scoreboard_types.h"

#include "interface/gui_screens/matchmaking/gui_screen_matchmaking_searching.h"

#include "interface/gui_screens/matchmaking/gui_screen_matchmaking_match_found.h"

#include "interface/gui_screens/sandbox_menu/gui_screen_sandbox_menu.h"

#include "interface/gui_screens/sandbox_editor/gui_screen_object_properties_menu.h"

#include "interface/gui_screens/terminals/gui_screen_terminals.h"

#include "interface/event_manager_types.h"
#include "interface/user_interface_clock.h"


#include "interface/c_gui_screen_codeless_widget.h"

#include "networking/session/network_session_parameters.h"
#include "networking/logic/network_life_cycle_session_helpers.h"
// user_interface_free: critical section 19 around memory_pool_block_free
#include "memory/memory_pool_types.h"
#include "interface/user_interface_memory_globals.h"
class window_manager_ui_memory_lock
{
public:
    __forceinline window_manager_ui_memory_lock() { window_manager_critical_section_enter(19); }
    __forceinline ~window_manager_ui_memory_lock() { window_manager_critical_section_leave(19); }
};

namespace {
static __forceinline long screenCount(const c_window_manager *stacks, e_window_index window_index)
{
    return stacks->m_screen_count[window_index];
}
static __forceinline bool window_manager_screen_has_parent(c_gui_screen_widget *screen)
{
    c_gui_widget *widget = screen;
    return widget->get_parent_screen() != 0 && widget->get_parent_screen() != screen;
}
static __forceinline bool window_manager_screen_is_busy(c_gui_screen_widget *screen)
{
    c_gui_screen_in_progress *state = static_cast<c_gui_screen_in_progress *>(screen);
    bool result;
    if (screen->running_in_codeless_mode())
        result = true;
    else if (state->m_show_progress)
        result = true;
    else
        result = window_manager_screen_has_parent(screen);
    return result;
}
}
static __forceinline bool window_game_in_progress()
{
    game_globals_storage *globals = tls_game_globals();
    bool result = false;
    if (globals && globals->game_in_progress && !globals->initializing && globals->map_active)
        result = true;
    return result;
}
static __forceinline bool window_game_is_ui_shell()
{
    return tls_game_globals()->options.game_mode == 3;
}

#if defined(HALO3_64BIT)
static void window_manager_demand_widget_bitmaps(c_gui_widget &widget, c_tag_resource_demand_collector &collector)
{
    if (!widget.get_visible())
        return;

    if (widget.get_type() == _gui_bitmap_widget) {
        const auto &bitmap = static_cast<const c_gui_bitmap_widget &>(widget);
        const long tag_index = bitmap.m_override_bitmap_index != -1 ?
            bitmap.m_override_bitmap_index : bitmap.m_definition.bitmap_definition_index;
        const auto *group = tag_index != -1 ? static_cast<const bitmap_group *>(tag_get('bitm', tag_index)) : nullptr;
        if (group && (group->flags & 0x0040) && group->hardware_textures.address) {
            const auto *textures = (const s_bitmap_hardware_resource *)group->hardware_textures.address;
            for (long i = 0; i < group->hardware_textures.count; ++i) {
                const s_tag_resource resource = { textures[i].handle };
                collector.demand_required_resource(&resource);
                collector.demand_resource(&resource);
            }
        }
    }

    for (c_gui_widget *child = widget.get_children(); child; child = child->get_next())
        window_manager_demand_widget_bitmaps(*child, collector);
}

void window_manager_demand_streamed_bitmaps(c_tag_resource_demand_collector &collector)
{
    c_font_cache_scope_lock font_lock;
    for (long i = 0; i < k_number_of_windows; ++i) {
        const auto window = (e_window_index)i;
        for (long j = 0; j < screenCount(&g_window_manager, window); ++j)
            window_manager_demand_widget_bitmaps(*g_window_manager.m_screens[i][j], collector);
    }
}
#endif

// @address 0x8c860 ?get_responding_screen@c_window_manager@@QAAPAVc_gui_screen_widget@@W4e_controller_index@@PAW4e_window_index@@@Z
c_gui_screen_widget *c_window_manager::get_responding_screen(e_controller_index controller_index, e_window_index *window_index)
{
    c_gui_screen_widget *screen = 0;
    if (window_index)
        *window_index = _console_window;
    if (window_game_in_progress() && window_game_is_ui_shell()) {
        screen = get_responding_screen_in_window(controller_index, _console_window);
    } else {
        screen = get_responding_screen_in_window(k_any_controller, _console_window);
        if (!screen) {
            if (controller_index == 255) {
                for (long window = 0; window < 4; ++window) {
                    screen = get_responding_screen_in_window(controller_index, (e_window_index)window);
                    if (screen) {
                        if (window_index)
                            *window_index = (e_window_index)window;
                        break;
                    }
                }
            } else {
                e_window_index window = (e_window_index)player_get_user_from_controller(controller_index);
                screen = get_responding_screen_in_window(controller_index, window);
                if (window_index)
                    *window_index = window;
            }
        } else {
            if (!screen->controller_can_drive(controller_index))
                screen = 0;
        }
    }
    return screen;
}

// @address 0x8c9a8 ?get_responding_screen_in_window@c_window_manager@@QAAPAVc_gui_screen_widget@@W4e_controller_index@@W4e_window_index@@@Z
c_gui_screen_widget *c_window_manager::get_responding_screen_in_window(e_controller_index controller_index, e_window_index window_index)
{
    c_window_manager *screen_stacks = this;
    c_gui_screen_widget *result = 0;
    for (long screen_index = screenCount(screen_stacks, window_index) - 1; screen_index >= 0; --screen_index) {
        if (screen_stacks->m_screens[window_index][screen_index]->get_responds_to_controller_events() &&
            !screen_stacks->m_screens[window_index][screen_index]->transitioning_out()) {
            if (screen_stacks->m_screens[window_index][screen_index]->controller_can_drive(controller_index)) {
                result = screen_stacks->m_screens[window_index][screen_index];
                break;
            } else {
                break;
            }
        }
    }
    return result;
}

// @address 0x8d8e8 window_manager_get_alert_screen
extern "C" c_gui_screen_widget *window_manager_get_alert_screen(e_window_index window_index)
{
    c_gui_screen_widget *result = 0;
    c_window_manager *window_manager = &g_window_manager;
    c_gui_screen_widget *screen = window_manager->get_topmost_screen(window_index);
    while (screen != 0) {
        long name = screen->m_name;
        bool alert_screen = name == _string_id_gui_alert_nonblocking || name == _string_id_gui_alert_toast ||
            name == _string_id_gui_alert_ingame_full || name == _string_id_gui_alert_ingame_split;
        if (alert_screen) {
            result = screen;
            break;
        }
        screen = window_manager->get_screen_below(window_index, screen);
    }
    return result;
}

// @address 0x8dbd0 ?get_screen_by_name@c_window_manager@@QAAPAVc_gui_screen_widget@@W4e_window_index@@J@Z
c_gui_screen_widget *c_window_manager::get_screen_by_name(e_window_index window_index, long name)
{
    c_window_manager *screen_stacks = this;
    c_gui_screen_widget *result = 0;
    long screen_count = screen_stacks->m_screen_count[window_index].value;
    __lwsync();
    for (long screen_index = screen_count - 1; screen_index >= 0; screen_index--) {
        if (screen_stacks->m_screens[window_index][screen_index]->m_name == name) {
            result = screen_stacks->m_screens[window_index][screen_index];
            break;
        }
    }
    return result;
}

typedef char window_manager_bitmap_item_offset[(sizeof(void *) != 4 || ((offsetof(gui_custom_bitmap_storage_slot, item) == 12))) ? 1 : -1];
typedef char window_manager_bitmap_initialized_offset[(sizeof(void *) != 4 || ((offsetof(c_gui_custom_bitmap_storage_item, m_initialized) == 60))) ? 1 : -1];

// @address 0x18e918 window_manager_dispose_unused_bitmaps
extern "C" void window_manager_dispose_unused_bitmaps(s_data_array **bitmap_data)
{
    bool needs_rescan = true;
    while (needs_rescan) {
        c_data_iterator<gui_custom_bitmap_storage_slot> iterator;
        internal_critical_section_enter(20);
        s_data_array *data = *bitmap_data;
        iterator.begin(data);
        needs_rescan = false;
        while (iterator.next()) {
            gui_custom_bitmap_storage_slot *slot = iterator.get_datum();
            if (slot->reference_count == 0 && slot->state != 1) {
                c_gui_custom_bitmap_storage_item *item = &slot->item;
                gui_custom_bitmap_storage_release_texture(item);
                internal_critical_section_enter(20);
                if (item->m_requested_size != 0) {
                    user_interface_free((const void *)item->m_requested_size);
                    item->m_requested_size = 0;
                }
                item->m_initialized = false;
                window_manager_critical_section_leave(20);
                datum_delete(*bitmap_data, iterator.get_index());
                needs_rescan = true;
                break;
            }
        }
        window_manager_critical_section_leave(20);
    }
}

// @address 0x18ec50 ?is_screen_queued_to_be_loaded@c_window_manager@@SA_NJW4e_window_index@@@Z
bool c_window_manager::is_screen_queued_to_be_loaded(long screen_name, e_window_index window_index)
{
    bool result = false;
    if (!user_interface_message_queue_is_empty())
    {
        const c_message *message = 0;
        bool has_message = false;
        do
        {
            has_message = user_interface_messaging_get_next_message(-1, k_any_controller, window_index, &message);
            if (has_message)
            {
                if (message->get_type() == _ui_load_screen && message->get_screen_name() == screen_name)
                {
                    result = true;
                    break;
                }
            }
        } while (has_message);
    }
    return result;
}

// The bodies of internal_critical_section_enter and internal_critical_section_leave.
static __forceinline void window_manager_critical_section_enter(long index)
{
    long volatile *owner_thread;
    RtlEnterCriticalSection(&g_synch_globals.critical_sections[index].critical_section);
    owner_thread = &g_synch_globals.critical_sections[index].locking_thread.value;
    _InterlockedExchange(owner_thread, get_current_thread_index());
    _InterlockedIncrement(owner_thread + 1);
}

static __forceinline void window_manager_critical_section_leave(long index)
{
    if (index != -1) {
        _InterlockedDecrement(&g_synch_globals.critical_sections[index].lock_count.value);
        RtlLeaveCriticalSection(&g_synch_globals.critical_sections[index].critical_section);
    }
}

static __forceinline e_controller_index window_manager_controller_next_switch(e_controller_index index)
{
    e_controller_index next;
    switch (index + 1) {
    case 0: next = _controller0; break;
    case 1: next = _controller1; break;
    case 2: next = _controller2; break;
    case 3: next = _controller3; break;
    default: next = _controller_index_none; break;
    }
    return next;
}

static __forceinline e_controller_index window_manager_controller_next(e_controller_index index)
{
    e_controller_index next = _controller_index_none;
    if ((unsigned int)index <= 2)
        next = (e_controller_index)(index + 1);
    return next;
}

// @address 0x1913a0 window_manager_render_fade_overlay
extern "C" void window_manager_render_fade_overlay(c_window_manager *window_manager)
{
    float fade = window_manager->m_fade;
    if (fade > 0.0f) {
        if (fade >= 1.0f)
            fade = 1.0f;
        int alpha = (int)(fade * 255.0f);
        int color = alpha << 24;
        short width;
        short height;
        if (rasterizer_main_get_video_mode()->fIsWideScreen != 0) {
            width = (short)c_rasterizer::render_globals.width;
            height = (short)c_rasterizer::render_globals.height;
        } else {
            width = 640;
            height = 480;
        }
        point2d points[4];
        points[0].x = 0;
        points[0].y = 0;
        points[1].x = width;
        points[1].y = 0;
        points[2].x = width;
        points[2].y = height;
        points[3].x = 0;
        points[3].y = height;
        rasterizer_quad_screenspace(points, color, 0, 0, 0);
    }
}

// @address 0x2119c0 window_manager_is_profile_screen_present
extern "C" unsigned char window_manager_is_profile_screen_present(void)
{
    c_gui_screen_widget *rank_dialog = g_window_manager.get_screen_by_name(_console_window, _string_id_spartan_rank_dialog);
    c_gui_screen_widget *milestone_dialog = g_window_manager.get_screen_by_name(_console_window, _string_id_spartan_milestone_dialog);
    int result;
    if ((rank_dialog == 0 || rank_dialog->transitioning_out()) && (milestone_dialog == 0 || milestone_dialog->transitioning_out()) &&
        c_window_manager::is_screen_queued_to_be_loaded(_string_id_spartan_rank_dialog, _console_window) == 0 &&
        c_window_manager::is_screen_queued_to_be_loaded(_string_id_spartan_milestone_dialog, _console_window) == 0)
        result = 0;
    else
        result = 1;
    return result;
}

// @address 0x46f610 ?user_interface_controller_initialize@@YAXXZ
void user_interface_controller_initialize()
{
#if defined(_XBOX) && !defined(__clang__)
    // match: 0x46f610: use r28 for the cache stores and controller stores at r28+0x110 and r28+0x1c4
    loading_map_path_cache &cache = g_loading_cache_controller_storage.cache;
    s_user_interface_controller_globals *controller_globals = &g_loading_cache_controller_storage.controllers;
#else
    loading_map_path_cache &cache = g_loading_map_path_cache;
    s_user_interface_controller_globals *controller_globals = &g_user_interface_controller_globals;
#endif
    memset(controller_globals, 0, sizeof(*controller_globals));
    for (e_controller_index controller_index = _controller0; controller_index != _controller_index_none;
         controller_index = window_manager_controller_next_switch(controller_index))
        user_interface_controller_reset(controller_index);
    controller_globals->inhibited = false;
    window_manager_critical_section_enter(21);
    for (e_controller_index catalogue_index = _controller0; catalogue_index != _controller_index_none;
         catalogue_index = window_manager_controller_next(catalogue_index)) {
        content_catalogue_reset_controller_state(&content_catalogues().catalogues[catalogue_index], catalogue_index);
        content_catalogues().storage_devices[catalogue_index].set_controller_index(catalogue_index);
    }
    content_catalogues().initialized = true;
    window_manager_critical_section_leave(21);
    for (e_controller_index controller_index = _controller0; controller_index != _controller_index_none;
         controller_index = window_manager_controller_next(controller_index)) {
        c_controller_interface *controller = &g_controller_globals.controllers[controller_index];
        long index = (long)(controller - g_controller_globals.controllers);
        s_player_marketplace_user *user = &g_player_marketplace_users[index];
        controller->m_user = user;
        g_controller_globals.controllers[controller_index].player_profile.controller_index = controller_index;
        user->controller_index = index;
        g_controller_globals.controller_windows[controller_index] = 4;
    }
    g_controller_globals.controller_event_pending = true;
    xenon_player_profile_storage_initialize();
    cache.campaign = -1;
    cache.map = -1;
    memset(cache.path, 0, sizeof(cache.path));
}

// @address 0x47f008 window_manager_play_input_sound
extern "C" void window_manager_play_input_sound(int override_index, int input_type, unsigned int input_component)
{
    switch (input_type) {
    case _event_type_tab_up:
    case _event_type_tab_down:
    case _event_type_alt_stick_up:
    case _event_type_alt_stick_down:
    case _event_type_alt_tab_up:
    case _event_type_alt_tab_down:
        user_interface_play_sound(_ui_sound_vertical_navigation, override_index);
        return;
    case _event_type_tab_left:
    case _event_type_tab_right:
    case _event_type_alt_stick_left:
    case _event_type_alt_stick_right:
    case _event_type_alt_tab_left:
    case _event_type_alt_tab_right:
        user_interface_play_sound(_ui_sound_horizontal_navigation, override_index);
        return;
    case _event_type_button_press:
        switch (input_component) {
        case 0:
            user_interface_play_sound(_ui_sound_a_button, override_index);
            return;
        case _controller_component_button_b:
            user_interface_play_sound(_ui_sound_b_button, override_index);
            return;
        case _controller_component_dpad_up:
        case _controller_component_dpad_down:
            user_interface_play_sound(_ui_sound_vertical_navigation, override_index);
            return;
        case _controller_component_dpad_left:
        case _controller_component_dpad_right:
            user_interface_play_sound(_ui_sound_horizontal_navigation, override_index);
            return;
        case _controller_component_button_start:
            user_interface_play_sound(_ui_sound_start_button, override_index);
            return;
        case _controller_component_button_back:
            user_interface_play_sound(_ui_sound_back_button, override_index);
            return;
        case _controller_component_button_x:
            user_interface_play_sound(_ui_sound_x_button, override_index);
            return;
        case _controller_component_button_y:
            user_interface_play_sound(_ui_sound_y_button, override_index);
            return;
        case 5:
            user_interface_play_sound(_ui_sound_left_bumper, override_index);
            return;
        case 4:
            user_interface_play_sound(_ui_sound_right_bumper, override_index);
            return;
        case 6:
            user_interface_play_sound(_ui_sound_left_trigger, override_index);
            return;
        case 7:
            user_interface_play_sound(_ui_sound_right_trigger, override_index);
            return;
        default:
            return;
        }
    default:
        return;
    }
}


static __forceinline int window_manager_read_count(volatile long *count)
{
    int result = *count;
    __lwsync();
    return result;
}
// @address 0x47f500 window_manager_is_controller_ui_active
extern "C" bool window_manager_is_controller_ui_active(c_window_manager *window_manager, e_controller_index controller_index)
{
    bool found = false;
    c_controller_interface *controller = &g_controller_globals.controllers[controller_index];
    bool eligible = controller->is_signed_in_to_machine() || (_rotl(controller->flags, 30) & 1) != 0;
    if (eligible && controller->user_index != -1) {
        long window_index = 0;
        do {
            if (window_index >= k_number_of_windows)
                break;
            for (long screen_index = 0;
                 !found && screen_index < window_manager_read_count(&window_manager->m_screen_count[window_index].value);
                 ++screen_index) {
                c_gui_screen_widget *screen = window_manager->m_screens[window_index][screen_index];
                if (screen && screen->controller_can_drive(controller_index)) {
                    long name = screen->m_name;
                    if (name != _string_id_observer_camera_list_screen && name != _string_id_observer_camera_list_splitscreen &&
                        name != _player_select_string_scoreboard && name != _string_id_scoreboard_half)
                        found = true;
                }
            }
            ++window_index;
        } while (!found);
    }
    return found;
}

static __forceinline bool window_manager_bink_playback_active()
{
    return bink_globals.active && bink_globals.enabled;
}
static const float k_window_manager_sound_class_fade_time = 0.0f;
// @address 0x8cce8 window_manager_update_sound_fade
extern "C" void window_manager_update_sound_fade(c_window_manager *state, unsigned long time)
{
    float gain = 0.0f;
    if (time)
    {
        float duration = state->m_fade_in ? 1900.0f : -2000.0f;
        float delta = (float)(time - state->m_last_update_time) / duration;
        state->m_fade = PIN(state->m_fade + delta, 0.0f, 1.0f);
    }
    if (state->m_fade_in && user_interface_squad_exists() && !state->m_fade_held && !user_interface_squad_in_or_after_countdown())
        state->m_fade_in = false;
    bool muted = window_manager_bink_playback_active() && window_game_is_ui_shell();
    if (!muted)
        gain = 1.0f - state->m_fade;
    for (short class_index = 0; class_index < k_sound_class_count; ++class_index)
    {
        if (sound_class_is_valid(class_index))
        {
            sound_globals_reference *sound_globals = global_game_globals->sound_globals.count() != 0
                ? global_game_globals->sound_globals.begin()
                : 0;
            sound_classes *definition = TAG_GET('sncl', sound_classes, sound_globals->sound_classes.index);
            if (!(definition->classes[class_index].flags & 1))
                sound_class_set_gain_by_index(class_index, real_gain_to_decibels(gain), k_window_manager_sound_class_fade_time, 3);
        }
    }
}

// @address 0x47f640 ?locate_screen_definition_tag_by_name@c_window_manager@@SAJJ@Z
long c_window_manager::locate_screen_definition_tag_by_name(long identifier)
{
    long result = -1;
    const s_user_interface_tag_globals *definition = user_interface_tag_globals_try_and_get();
    if (definition) {
        for (long i = 0; i < definition->screen_widgets.count(); i++) {
            const s_tag_reference *reference = &definition->screen_widgets[i];
            if (reference->index != -1 &&
                TAG_GET('scn3', const s_core_widget_definition, reference->index)->name == identifier)
            {
                result = reference->index;
                break;
            }
        }
#if defined(HALO3_64BIT)
        if (result == -1) {
            long fallback = -1;
            if (identifier == _string_id_pregame_lobby_matchmaking ||
                identifier == _string_id_matchmaking_searching ||
                identifier == _string_id_matchmaking_match_found)
            {
                fallback = pregame_lobby_odst_string_id(_pregame_lobby_survival_odst_string_pregame_lobby_survival);
            }
            else if (identifier == 0x100c1) // pregame_advanced_options_matchmaking
            {
                fallback = _pregame_lobby_string_pregame_switch_lobby;
            }
            if (fallback != -1 && fallback != identifier)
                result = locate_screen_definition_tag_by_name(fallback);
        }
#endif
    }
    return result;
}

// @address 0x47a4e8 window_manager_add_widgets_to_render_list_recursive
extern "C" void window_manager_add_widgets_to_render_list_recursive(void)
{
    long name = -1;
    long description = -1;
    if (g_user_interface_networking_globals.join_in_progress) {
        name = _string_id_joining_title;
        description = _string_id_joining_message;
    } else if (g_user_interface_networking_globals.start_pending) {
        name = _string_id_preparing_title;
        description = _string_id_preparing_message;
    } else if (async_test_content_catalogue_busy()) {
        name = _string_id_verifying_session_strings_title;
        description = _string_id_verifying_session_strings_message;
    }
    if (name != -1) {
        if (!g_window_manager.get_screen_by_name(_console_window, _string_id_in_progress)) {
            if (name == _string_id_joining_title && g_user_interface_networking_globals.last_join_error != -1) {
                g_gui_error_manager.clear_error(g_user_interface_networking_globals.last_join_error, k_any_controller, 0);
                g_user_interface_networking_globals.last_join_error = -1;
            }
            void *storage = user_interface_malloc_tracked(sizeof(c_load_in_progress_screen_message), 0, 0);
            c_load_in_progress_screen_message *message = storage
                ? new (storage) c_load_in_progress_screen_message(k_any_controller, _console_window, name, description)
                : 0;
            if (message)
                user_interface_messaging_post(message);
        }
    } else {
        c_gui_screen_widget *screen = g_window_manager.get_screen_by_name(_console_window, _string_id_in_progress);
        if (screen && !window_manager_screen_is_busy(screen))
            g_window_manager.dispose_screen(screen);
    }
}

// @address 0x482078 ?get_screen_by_screen_index@c_window_manager@@QAAPAVc_gui_screen_widget@@J@Z
c_gui_screen_widget *c_window_manager::get_screen_by_screen_index(long screen_index)
{
    c_gui_screen_widget *result = 0;
    c_font_cache_scope_lock font_lock;
    c_window_manager *screen_stacks = this;
    if (screen_stacks->m_active_screens) {
        s_screen_handle *screen_handle = static_cast<s_screen_handle *>(datum_try_and_get(screen_stacks->m_active_screens, screen_index));
        if (screen_handle)
            result = screen_handle->screen;
    }
    return result;
}

// @address 0x4820f8 window_manager_close_screen_animated
extern "C" void window_manager_close_screen_animated(c_window_manager *window_manager, c_gui_screen_widget *screen, int animation_mode)
{
    if (!screen->transitioning_out()) {
        if (animation_mode != 0) {
            int bit;
            bit = -1;
            switch (animation_mode) {
            case 0: bit = -1; break;
            case 1: bit = 6; break;
            case 2: bit = 8; break;
            case 4: bit = 13; break;
            case 3: bit = 12; break;
            case 5: bit = 33; break;
            case 6: bit = 35; break;
            }
            screen->start_animation_at_time((e_animation_state)bit, -1, true);
        } else {
            window_manager->dispose_screen(screen);
        }
    }
}

static long pda_panel_of_screen(const c_gui_screen_widget *screen);

struct s_pda_window_state
{
    long player_index = -1;
    long panel = 0;
    long back_pressed_at = -1;
    bool active = false;
};

static s_pda_window_state g_pda_windows[4];

static void pda_stop_arg_sound_for_window(e_window_index window, bool allow_autoplay = false);

static void pda_clear_active_window(e_window_index window)
{
    s_pda_window_state &state = g_pda_windows[window];
    state.active = false;
    state.back_pressed_at = -1;
    if (s_pda_player_state *player = pda_get_player(state.player_index))
        player->active = false;
    pda_stop_arg_sound_for_window(window, true);
}

// @address 0x482250 ?dispose_screen@c_window_manager@@QAAXPAVc_gui_screen_widget@@@Z
void c_window_manager::dispose_screen(c_gui_screen_widget *screen)
{
    bool screen_found = false;
    c_font_cache_scope_lock font_lock;
    c_window_manager *screen_stacks = this;
    if (!screen_stacks->m_active_screens)
        return;
    long screen_index = screen->get_screen_index();
    s_screen_handle *screen_handle = static_cast<s_screen_handle *>(datum_try_and_get(screen_stacks->m_active_screens, screen_index));
    if (screen_handle) {
        screen_handle->screen = 0;
        datum_delete(screen_stacks->m_active_screens, screen_index);
    }
    for (long window_index = k_number_of_windows - 1; window_index >= 0 && !screen_found; --window_index) {
        for (long screen_position = 0; screen_position < screenCount(screen_stacks, (e_window_index)window_index); ++screen_position) {
            if (screen_stacks->m_screens[window_index][screen_position] == screen) {
                for (long position = screen_position; position < screenCount(screen_stacks, (e_window_index)window_index) - 1; ++position)
                    screen_stacks->m_screens[window_index][position] = screen_stacks->m_screens[window_index][position + 1];
                __lwsync();
                _InterlockedExchangeAdd(&screen_stacks->m_screen_count[window_index].value, -1);
                const auto window = (e_window_index)window_index;
                if (user_interface_pda_is_active(window) && pda_panel_of_screen(screen) == g_pda_windows[window].panel &&
                    !get_screen_by_name(window, screen->m_name) && !is_screen_queued_to_be_loaded(screen->m_name, window))
                    pda_clear_active_window(window);
                screen_found = true;
                break;
            }
        }
    }
    if (screen->get_parent() != 0)
        gui_widget_remove_child(screen->get_parent(), screen);
    screen->dispose_child_screens();
    screen->dispose();
    screen->~c_gui_screen_widget();
    user_interface_free(screen);
}

// @address 0x482418 ?reset_screens@c_window_manager@@QAAXXZ
void c_window_manager::reset_screens()
{
    for (long i = 0; i < NUMBEROF(g_pda_windows); ++i) {
        if (g_pda_windows[i].active)
            pda_clear_active_window((e_window_index)i);
        g_pda_windows[i] = {};
    }
    c_window_manager *screen_stacks = this;
    for (long window_index = 0; window_index < k_number_of_windows; window_index++) {
        while (screenCount(screen_stacks, (e_window_index)window_index) > 0)
            dispose_screen(screen_stacks->m_screens[window_index][0]);
    }
}

// @address 0x482480 ?close_all_screens@c_window_manager@@QAAXPBQAVc_gui_screen_widget@@J@Z
void c_window_manager::close_all_screens(c_gui_screen_widget *const *excluded_screens, long excluded_screen_count)
{
    for (long window_index = 0; window_index < k_number_of_windows; ++window_index) {
        for (c_gui_screen_widget *screen = get_topmost_screen((e_window_index)window_index);
             screen != 0; screen = get_screen_below((e_window_index)window_index, screen)) {
            bool excluded = false;
            for (long i = 0; i < excluded_screen_count; ++i)
                excluded = excluded || screen == excluded_screens[i];
            if (!excluded && !screen->transitioning_out())
                screen->transition_out_with_transition_type(0, _screen_transition_normal);
        }
    }
}

c_gui_screen_widget *c_window_manager::get_screen_below(e_window_index window_index, c_gui_screen_widget *screen)
{
    c_window_manager *screen_stacks = this;
    c_gui_screen_widget *result = 0;
    c_gui_screen_widget *previous_screen = 0;
    long screen_index = 0;
    long screen_count = screen_stacks->m_screen_count[window_index].value;
    __lwsync();
    if (screen_count > 0) {
        do {
            c_gui_screen_widget *current_screen = screen_stacks->m_screens[window_index][screen_index];
            if (current_screen == screen) {
                result = previous_screen;
                break;
            }
            previous_screen = current_screen;
            screen_index++;
            screen_count = screen_stacks->m_screen_count[window_index].value;
            __lwsync();
        } while (screen_index < screen_count);
    }
    return result;
}

// @address 0x482628 ?get_screen_above@c_window_manager@@QAAPAVc_gui_screen_widget@@W4e_window_index@@PAV2@@Z
c_gui_screen_widget *c_window_manager::get_screen_above(e_window_index window_index, c_gui_screen_widget *screen)
{
    c_window_manager *screen_stacks = this;
    c_gui_screen_widget *result = 0;
    c_gui_screen_widget *previous_screen = 0;
    long screen_count = screen_stacks->m_screen_count[window_index].value;
    __lwsync();
    for (long screen_index = screen_count - 1; screen_index >= 0; screen_index--) {
        c_gui_screen_widget *current_screen = screen_stacks->m_screens[window_index][screen_index];
        if (current_screen == screen) {
            result = previous_screen;
            break;
        }
        previous_screen = current_screen;
    }
    return result;
}
__forceinline bool c_gui_pregame_setup_manager::handle_dialog_result(const c_dialog_result_message *dialog_result_message)
    {
        if (dialog_result_message->get_dialog_result() == 0) {
            user_interface_networking_set_session_advertisement(m_advertisement_mode);
            if (m_advertisement_mode == _network_advertise_xbox_live_open ||
                m_advertisement_mode == _network_advertise_xbox_live_friends_only ||
                m_advertisement_mode == _network_advertise_xbox_live_invite_only) {
                global_preferences_set_xbox_live_private_privacy_setting(m_advertisement_mode);
            }
            if (dialog_result_message->get_dispose_on_success_screen_index() != -1) {
                c_gui_screen_widget *screen = g_window_manager.get_screen_by_screen_index(dialog_result_message->get_dispose_on_success_screen_index());
                if (screen)
                    screen->transition_out_with_transition_type(0, _screen_transition_normal);
            }
        }
        return true;
    }

static __forceinline bool window_manager_storage_device_selection_handle_dialog_result(const c_dialog_result_message *dialog_result_message)
{
    bool handled = false;
    if (dialog_result_message->get_screen_name() == _string_id_controller_no_storage_device_chosen) {
        if (dialog_result_message->get_dialog_result() == 0)
            content_catalogue_display_device_selection_guide_interface(dialog_result_message->get_controller());
        handled = true;
    }
    return handled;
}

// @address 0x482698 ?window_manager_handle_dialog_result_message@@YA_NPBVc_dialog_result_message@@@Z
bool window_manager_handle_dialog_result_message(const c_dialog_result_message *dialog_result_message)
{
    bool handled = false;
    switch (dialog_result_message->get_screen_name()) {
    case _string_id_networking:
        handled = user_interface_networking_dialogs_handle_results(dialog_result_message);
        break;
    case _string_id_pregame_setup_manager:
        handled = g_pregame_setup_manager.handle_dialog_result(dialog_result_message);
        break;
    case _string_id_joining_message:
        handled = user_interface_networking_handle_join_dialog_result(dialog_result_message);
        break;
    case _string_id_controller_no_storage_device_chosen:
        handled = window_manager_storage_device_selection_handle_dialog_result(dialog_result_message);
        break;
    }
    return handled;
}
static __forceinline short window_manager_get_render_depth_bias(c_gui_widget *widget)
{
    return (short)widget->get_core_definition()->font;
}
// @address 0x4827b8 window_manager_assemble_widget_render_data
extern "C" void window_manager_assemble_widget_render_data(const rectangle2d *viewport_bounds, c_gui_widget *widget,
    s_window_manager_screen_render_data *render_data, long controller_index)
{
    for (c_gui_widget *child = widget->get_children(); child; child = child->get_next()) {
        if (child->get_type() != _gui_screen_widget && child->should_render(0))
            window_manager_assemble_widget_render_data(viewport_bounds, child, render_data, controller_index);
    }
    bool visible;
    if (widget->should_render(&visible) && visible) {
        if (render_data->current_count < NUMBEROF(render_data->render_list)) {
            long render_data_size = 0;
            switch (widget->get_type()) {
            case _gui_text_widget:
                switch (static_cast<c_gui_text_widget *>(widget)->get_text_buffer_size()) {
                case NUMBEROF(static_cast<s_gui_text_widget_extra_large_render_data *>(0)->text):
                    render_data_size = sizeof(s_gui_text_widget_extra_large_render_data);
                    break;
                case NUMBEROF(static_cast<s_gui_text_widget_large_render_data *>(0)->text):
                    render_data_size = sizeof(s_gui_text_widget_large_render_data);
                    break;
                case NUMBEROF(static_cast<s_gui_text_widget_small_render_data *>(0)->text):
                    render_data_size = sizeof(s_gui_text_widget_small_render_data);
                    break;
                }
                break;
            case _gui_bitmap_widget: render_data_size = sizeof(s_gui_bitmap_widget_render_data); break;
            case _gui_model_widget: render_data_size = sizeof(s_gui_model_widget_render_data); break;
            default: render_data_size = sizeof(s_gui_widget_render_data); break;
            }
            if (render_data->current_buffer_offset + render_data_size < render_data->buffer_size) {
                c_basic_buffer<void> buffer(render_data->render_data_buffer, render_data->buffer_size);
                s_gui_widget_render_data *render_data_assemble =
                    buffer.get_as_type_from_offset<s_gui_widget_render_data>(render_data->current_buffer_offset);
                widget->assemble_render_data(render_data_assemble, viewport_bounds, (e_controller_index)controller_index, true, true, true);
                render_data->render_list[render_data->current_count].type = widget->get_type();
                render_data->render_list[render_data->current_count].render_data_offset = render_data->current_buffer_offset;
                render_data->render_list[render_data->current_count].rendered_depth = widget->get_animated_state()->position.z;
                render_data->render_list[render_data->current_count].render_depth_bias = window_manager_get_render_depth_bias(widget);
                render_data->current_buffer_offset += render_data_size;
                render_data->current_count++;
            }
        }
    }
}

static void window_manager_fit_scorecard_rectangle(real_rectangle2d &bounds, float scale, float x, float y)
{
    bounds.x0 = bounds.x0 * scale + x;
    bounds.x1 = bounds.x1 * scale + x;
    bounds.y0 = bounds.y0 * scale + y;
    bounds.y1 = bounds.y1 * scale + y;
}

static void window_manager_assemble_firefight_scorecard(const rectangle2d &viewport, c_gui_screen_widget *screen,
    s_window_manager_screen_render_data *render_data, e_controller_index controller)
{
    const long full_width = c_rasterizer::render_globals.width;
    const long full_height = c_rasterizer::render_globals.height;
    const long width = viewport.x1 - viewport.x0;
    const long height = viewport.y1 - viewport.y0;
    if (full_width <= 0 || full_height <= 0 || width <= 0 || height <= 0)
        return;

    // Assemble the authored full-size screen before fitting it to this player's viewport.
    rectangle2d full_bounds = {};
    full_bounds.x1 = (short)full_width;
    full_bounds.y1 = (short)full_height;
    window_manager_assemble_widget_render_data(&full_bounds, screen, render_data, controller);

    const float scale = MIN((float)width / full_width, (float)height / full_height);
    const float x = (width - full_width * scale) * 0.5f;
    const float y = (height - full_height * scale) * 0.5f;
    c_basic_buffer<void> buffer(render_data->render_data_buffer, render_data->buffer_size);
    for (long entry_index = 0; entry_index < render_data->current_count; ++entry_index) {
        const s_window_manager_render_list_entry &entry = render_data->render_list[entry_index];
        s_gui_widget_render_data *widget =
            buffer.get_as_type_from_offset<s_gui_widget_render_data>(entry.render_data_offset);
        for (real_point2d &corner : widget->corners) {
            corner.x = corner.x * scale + x;
            corner.y = corner.y * scale + y;
        }
        if (entry.type == _gui_text_widget) {
            auto *text = static_cast<s_user_interface_text_render_data *>(widget);
            window_manager_fit_scorecard_rectangle(text->bounds, scale, x, y);
            window_manager_fit_scorecard_rectangle(text->clip_bounds, scale, x, y);
            text->rotation_origin.x *= scale;
            text->rotation_origin.y *= scale;
            text->scale *= scale;
        }
    }
}

static __forceinline bool window_manager_bink_blocks_rendering()
{
    return bink_globals.active && (bink_globals.control_flags & 8) != 0;
}
static __forceinline s_window_manager_screen_render_data *window_manager_screen_get_render_state(c_gui_screen_widget *screen)
{
    return screen->m_render_data.valid() ? &screen->m_render_data : 0;
}
static void odst_render_campaign_window(c_window_manager *, e_window_index, const rectangle2d &);

// @address 0x47f168 window_manager_render_window
extern "C" void window_manager_render_window(
    c_window_manager *window_manager, e_window_index window_index, long user_index, const rectangle2d *window_bounds, bool is_screenshot)
{
    if (window_manager_bink_blocks_rendering())
        return;
    c_window_manager *stacks = window_manager;
    long screen_indices[10];
    long screen_count = 0;
    {
        s_font_cache_thread_state font_lock;
        font_cache_lock(&font_lock);
        window_manager_dispose_unused_bitmaps(&g_gui_custom_bitmap_storage_data.data);
        memcpy(&stacks->m_window_bounds[window_index], window_bounds, sizeof(rectangle2d));
        for (long screen_position = 0; screen_position < screenCount(stacks, window_index); screen_position++) {
            c_gui_screen_widget *screen = stacks->m_screens[window_index][screen_position];
            if (screen)
                screen_indices[screen_count++] = screen->get_screen_index();
        }
        font_cache_unlock(&font_lock);
    }
    s_window_manager_render_snapshot snapshot;
    for (long screen_index = 0; screen_index < screen_count; screen_index++) {
        snapshot.current_count = 0;
        {
            window_manager_render_font_cache_lock font_lock;
            s_screen_handle *screen_handle = static_cast<s_screen_handle *>(
                inl_datum_try_and_get(stacks->m_active_screens, screen_indices[screen_index]));
            if (screen_handle && screen_handle->screen) {
                screen_handle->screen->update_render();
                s_window_manager_screen_render_data *render_state = window_manager_screen_get_render_state(screen_handle->screen);
                if (render_state && memcmp(&render_state->render_bounds, window_bounds, sizeof(rectangle2d)) == 0) {
                    memcpy(snapshot.render_data_buffer, render_state->render_data_buffer, render_state->current_buffer_offset);
                    snapshot.buffer_size = render_state->current_buffer_offset;
                    memcpy(snapshot.render_list, render_state->render_list, sizeof(snapshot.render_list));
                    snapshot.current_count = render_state->current_count;
                }
            }
        }
        long render_count = snapshot.current_count;
        if (render_count > 0) {
            c_basic_buffer<const void> buffer(snapshot.render_data_buffer, snapshot.buffer_size);
            long entry_count = render_count & 0x1ff;
            float near_plane;
            float camera_distance;
            float far_plane;
            user_interface_get_projection_plane_distances(&near_plane, &camera_distance, &far_plane);
            near_plane -= camera_distance;
            far_plane -= camera_distance;
            for (long entry_index = 0; entry_index < entry_count; entry_index++) {
                s_window_manager_render_list_entry *entry = &snapshot.render_list[entry_index];
                if (!(near_plane > entry->rendered_depth) && !(entry->rendered_depth > far_plane)) {
                    const s_gui_widget_render_data *render_data =
                        buffer.get_as_type_from_offset<const s_gui_widget_render_data>(entry->render_data_offset);
                    if (render_data)
                        gui_widget_render_data(user_index, render_data, window_bounds, is_screenshot);
                }
            }
        }
    }
    if ((unsigned long)window_index < 4)
        odst_render_campaign_window(stacks, window_index, *window_bounds);
    if (window_index == 4)
        window_manager_render_fade_overlay(window_manager);
}

// @address 0x482a40 ?get_render_data_size@c_gui_screen_widget@@MAA?AW4e_render_data_size@@XZ
e_render_data_size c_gui_screen_widget::get_render_data_size()
{
    return _render_data_size_normal;
}

// @address 0x4818d0 ?named_screen_defined_in_code@c_window_manager@@CA_NJ@Z
bool c_window_manager::named_screen_defined_in_code(long name)
{
    bool result = false;
    if (name == _string_id_error_ok ||
        name == _main_menu_string_main_menu ||
        name == _start_menu_string_start_menu ||
        name == _start_menu_string_start_menu_game_campaign ||
        name == _start_menu_string_start_menu_game_multiplayer ||
        name == _start_menu_string_start_menu_game_editor ||
        name == _start_menu_string_start_menu_game_cooperative ||
        name == _start_menu_string_start_menu_game_saved_film ||
        name == _start_menu_string_start_menu_service_record ||
        name == _start_menu_string_start_menu_file_share ||
        name == _start_menu_string_start_menu_bungie_file_share ||
        name == _string_id_start_menu_hq_service_record_file_share_choose_category ||
        name == _string_id_start_menu_hq_service_record_file_share_choose_item ||
        name == _string_id_start_menu_hq_service_record_file_share_item_selected ||
        name == _start_menu_string_start_menu_hq_screenshots ||
        name == _string_id_start_menu_hq_screenshots_item_options ||
        name == _start_menu_string_start_menu_hq_transfers ||
        name == _string_id_start_menu_hq_transfers_item_selected ||
        name == _start_menu_string_start_menu_hq ||
        name == _start_menu_string_start_menu_settings_controls ||
        name == _start_menu_string_start_menu_settings_controls_button ||
        name == _start_menu_string_start_menu_settings_controls_thumbstick ||
        name == _start_menu_string_start_menu_settings_appearance ||
        name == _start_menu_string_start_menu_settings_appearance_model ||
        name == _start_menu_string_start_menu_settings_appearance_emblem ||
        name == _start_menu_string_start_menu_settings_appearance_colors ||
        name == _start_menu_string_start_menu_settings_voice ||
        name == _start_menu_string_start_menu_settings_camera ||
        name == _start_menu_string_start_menu_settings_display ||
        name == _start_menu_string_start_menu_settings_film_autosave ||
        name == _string_id_screenshots_viewer ||
        name == _string_id_screenshots_file_share_previewer ||
        name == _string_id_gui_alert_nonblocking ||
        name == _string_id_gui_alert_toast ||
        name == _string_id_gui_alert_ingame_full ||
        name == _string_id_gui_alert_ingame_split ||
        name == _string_id_gui_dialog_two_items ||
        name == _string_id_gui_dialog_four_items ||
        name == _string_id_in_progress ||
        name == _string_id_in_progress_mini ||
        name == _string_id_in_progress_mini_me ||
        name == _string_id_spartan_milestone_dialog ||
        name == _string_id_spartan_rank_dialog ||
        name == _player_select_string_campaign_settings ||
        name == _string_id_campaign_select_difficulty ||
        name == _string_id_campaign_select_level ||
        name == _string_id_pregame_lobby_campaign ||
        name == _string_id_pregame_lobby_matchmaking ||
        name == _string_id_pregame_lobby_multiplayer ||
        name == _string_id_pregame_lobby_mapeditor ||
        name == _string_id_pregame_lobby_theater ||
        name == _string_id_pregame_switch_lobby ||
        name == _string_id_pregame_selection ||
        name == pregame_lobby_odst_string_id(_pregame_lobby_odst_string_pregame_players_selection) ||
        name == _string_id_pregame_advanced_options_matchmaking ||
        name == _string_id_postgame_lobby ||
        name == _player_select_string_player_select ||
        name == _string_id_game_browser ||
        name == _string_id_boot_betrayer ||
        name == _string_id_boot_betrayer_splitscreen ||
        name == _string_id_maximum_party_size ||
        name == _string_id_game_details ||
        name == _string_id_game_options ||
        name == _main_menu_string_alpha_legal ||
        name == _string_id_alpha_motd ||
        name == _start_menu_string_alpha_locked_down ||
        name == _string_id_forge_legal ||
        name == _string_id_carnage_report ||
        name == _player_select_string_carnage_report_player_details ||
        name == _player_select_string_scoreboard ||
        name == _string_id_scoreboard_half ||
        name == _game_details_string_scoreboard_player_select ||
        name == _string_id_scoreboard_player_select_splitscreen ||
        name == _string_id_matchmaking_searching ||
        name == _string_id_matchmaking_match_found ||
        name == _string_id_sandbox_budget_screen ||
        name == _string_id_sandbox_budget_screen_splitscreen ||
        name == _string_id_sandbox_objects_menu ||
        name == _string_id_sandbox_objects_menu_splitscreen ||
        name == _string_id_sandbox_object_properties_panel ||
        name == _string_id_sandbox_object_properties_panel_splitscreen ||
        name == _string_id_observer_camera_list_screen ||
        name == _string_id_observer_camera_list_splitscreen ||
        name == _string_id_saved_film_control_pad ||
        name == _string_id_saved_film_take_screenshot ||
        name == _string_id_saved_film_snippet ||
        name == _string_id_terminal_screen)
        result = true;
    // ODST lobby and picker screens (allocate_named_screen 0x8251ecb4..0x8251edd4)
    if (name == pregame_lobby_odst_string_id(0x10688) || // campaign_save_in_progress
        name == pregame_lobby_odst_string_id(0x100a6) || // main_menu_select_difficulty
        name == pregame_lobby_odst_string_id(0x100c4) || // carnage_report_loading
        name == pregame_lobby_odst_string_id(0x100c8) || // campaign_carnage_report
        name == pregame_lobby_odst_string_id(0x100c9) || // survival_carnage_report
        name == pregame_lobby_odst_string_id(_pregame_lobby_campaign_odst_string_campaign_select_scoring) ||
        name == pregame_lobby_odst_string_id(0x100ac) || // survival_select_scoring
        name == pregame_lobby_odst_string_id(_pregame_lobby_survival_odst_string_pregame_lobby_survival) ||
        name == pregame_lobby_odst_string_id(_pregame_lobby_survival_odst_string_survival_select_level) ||
        name == pregame_lobby_odst_string_id(_pregame_lobby_survival_odst_string_survival_select_difficulty) ||
        name == pregame_lobby_odst_string_id(_pregame_lobby_campaign_odst_string_campaign_select_skulls) ||
        name == pregame_lobby_odst_string_id(_pregame_lobby_survival_odst_string_survival_select_skulls))
        result = true;
#if !defined(_XBOX) || defined(__clang__)
    // PC: ODST's Vidmaster pop-up (motd_popup's screen, "message"), filled by its class (gui_screen_alpha_motd.cpp)
    if (name != 0 && name == gui_screen_vidmaster_popup_name())
        result = true;
#endif
    return result;
}

// @address 0x481e40 ?insert_screen_after_named_screen@c_window_manager@@AAAXW4e_window_index@@PAVc_gui_screen_widget@@J@Z
void c_window_manager::insert_screen_after_named_screen(e_window_index window_index, c_gui_screen_widget *screen, long name)
{
    c_window_manager *screen_stacks = &g_window_manager;
    bool inserted = false;
    if (name == _string_id_bottom_most) {
        for (long screen_index = screenCount(screen_stacks, window_index); screen_index > 0; screen_index--)
            screen_stacks->m_screens[window_index][screen_index] = screen_stacks->m_screens[window_index][screen_index - 1];
        screen_stacks->m_screens[window_index][0] = screen;
        __lwsync();
        _InterlockedExchangeAdd(&screen_stacks->m_screen_count[window_index].value, 1);
        inserted = true;
    } else if (name != _string_id_top_most) {
        for (long screen_index = 0; screen_index < screenCount(screen_stacks, window_index); screen_index++) {
            c_gui_screen_widget *current_screen = screen_stacks->m_screens[window_index][screen_index];
            if (current_screen->m_name == name && !current_screen->transitioning_out()) {
                for (long shift_index = screenCount(screen_stacks, window_index); shift_index > screen_index + 1; shift_index--)
                    screen_stacks->m_screens[window_index][shift_index] = screen_stacks->m_screens[window_index][shift_index - 1];
                screen_stacks->m_screens[window_index][screen_index + 1] = screen;
                __lwsync();
                _InterlockedExchangeAdd(&screen_stacks->m_screen_count[window_index].value, 1);
                inserted = true;
                break;
            }
        }
    }
    if (!inserted) {
        screen_stacks->m_screens[window_index][screenCount(screen_stacks, window_index)] = screen;
        __lwsync();
        _InterlockedExchangeAdd(&screen_stacks->m_screen_count[window_index].value, 1);
    }
}

// @address 0x518f0 k_file_share_keyboard_task_name
// @address 0x51ce8 k_gui_start_menu_hq_screenshots_submenu_source_file

// @address 0x1ff8 ??_7c_gui_game_details@@6B@
// @address 0x499c08 ??_Gc_gui_game_details@@UAAPAXI@Z
// @address 0x42d298 ?can_receive_focus@c_gui_widget@@UAA_NXZ
// @address 0x42d298 ?handle_widget_back_out@c_gui_widget@@UAA_NXZ
// @address 0x42d298 ?handle_widget_selected@c_gui_widget@@UAA_NXZ
// @address 0x42d298 ?can_receive_focus@c_gui_screen_widget@@UBA_NXZ
// @address 0x5bec98 ?submenu_invoked@c_gui_screen_widget@@UAAXPAVc_gui_list_widget@@@Z
// @address 0x50b20 ??_7c_error_dialog_ok_screen_widget@@6B@
// @address 0x4a8838 ??_Ec_error_dialog_ok_screen_widget@@UAAPAXI@Z
// @address 0x42d380 ?handle_focused_widget_selected@c_error_dialog_ok_screen_widget@@UAA_NPBVc_controller_input_message@@PAVc_gui_widget@@@Z
// @address 0x50be8 ??_7c_main_menu_screen_widget@@6B@
// @address 0x4a8838 ??_Ec_main_menu_screen_widget@@UAAPAXI@Z
// @address 0x42d298 ?get_gui_location@c_main_menu_screen_widget@@UBA?AW4e_gui_location@@XZ
// @address 0x50d38 ??_7c_start_menu_game_campaign@@6B@
// @address 0x4a8838 ??_Ec_start_menu_game_campaign@@UAAPAXI@Z
// @address 0x50e48 ??_7c_start_menu_game_multiplayer@@6B@
// @address 0x4a8838 ??_Ec_start_menu_game_multiplayer@@UAAPAXI@Z
// @address 0x510c0 ??_7c_start_menu_game_saved_film@@6B@
// @address 0x4a8838 ??_Ec_start_menu_game_saved_film@@UAAPAXI@Z
// @address 0x511d8 ??_7c_gui_start_menu_hq_service_record@@6B@
// @address 0x4ae088 ??_Gc_gui_start_menu_hq_service_record@@UAAPAXI@Z
// @address 0x51308 ??_7c_gui_start_menu_hq_service_record_pane@@6B@
// @address 0x4a8838 ??_Ec_gui_start_menu_hq_service_record_pane@@UAAPAXI@Z
// @address 0x4a8838 ??_Gc_gui_start_menu_hq_service_record_pane@@UAAPAXI@Z
// @address 0x51668 ??_7c_gui_start_menu_hq_service_record_file_share_choose_category@@6B@
// @address 0x4b2ba8 ?initialize@c_gui_start_menu_hq_service_record_file_share_choose_category@@UAAXXZ
// @address 0x517b8 ??_7c_gui_start_menu_hq_service_record_file_share_choose_item@@6B@
// @address 0x4b2af8 ??_Ec_gui_start_menu_hq_service_record_file_share_choose_item@@UAAPAXI@Z
// @address 0x51988 ??_7c_gui_start_menu_hq_service_record_file_share_item_selected@@6B@
// @address 0x4b42b0 ??_Ec_gui_start_menu_hq_service_record_file_share_item_selected@@UAAPAXI@Z
// @address 0x51b98 ??_7s_gui_start_menu_settings_screenshots@@6B@
// @address 0x4a8838 ??_Es_gui_start_menu_settings_screenshots@@UAAPAXI@Z
// @address 0x4a8838 ??_Gs_gui_start_menu_settings_screenshots@@UAAPAXI@Z
// @address 0x42d298 ?controller_event_should_go_to_parent@s_gui_start_menu_settings_screenshots@@MAA_NPBVc_controller_input_message@@@Z
// @address 0x51d50 ??_7c_gui_start_menu_hq_screenshots_submenu@@6B@
// @address 0x4a8838 ??_Ec_gui_start_menu_hq_screenshots_submenu@@UAAPAXI@Z
// @address 0x4a8838 ??_Gc_gui_start_menu_hq_screenshots_submenu@@UAAPAXI@Z
// @address 0x51e18 ??_7c_gui_start_menu_hq_transfers@@6B@
// @address 0x4a8838 ??_Ec_gui_start_menu_hq_transfers@@UAAPAXI@Z
// @address 0x42d298 ?controller_event_should_go_to_parent@c_gui_start_menu_hq_transfers@@MAA_NPBVc_controller_input_message@@@Z
// @address 0x51f58 ??_7c_gui_start_menu_hq_transfers_item_selected@@6B@
// @address 0x4a8838 ??_Ec_gui_start_menu_hq_transfers_item_selected@@UAAPAXI@Z
// @address 0x4c0e90 ?get_render_data_size@c_gui_start_menu_hq_transfers_item_selected@@MAA?AW4e_render_data_size@@XZ
// @address 0x52090 ??_7c_start_menu_settings@@6B@
// @address 0x4a8838 ??_Ec_start_menu_settings@@UAAPAXI@Z
// @address 0x42d380 ?controller_event_should_go_to_parent@c_start_menu_settings@@MAA_NPBVc_controller_input_message@@@Z
// @address 0x521d0 ??_7c_start_menu_settings_controls@@6B@
// @address 0x4a8838 ??_Ec_start_menu_settings_controls@@UAAPAXI@Z
// @address 0x52310 ??_7c_start_menu_settings_controls_button@@6B@
// @address 0x4a8838 ??_Ec_start_menu_settings_controls_button@@UAAPAXI@Z
// @address 0x42d298 ?controller_event_should_go_to_parent@c_start_menu_settings_controls_button@@MAA_NPBVc_controller_input_message@@@Z
// @address 0x523e0 ??_7c_start_menu_settings_controls_thumbstick@@6B@
// @address 0x4a8838 ??_Ec_start_menu_settings_controls_thumbstick@@UAAPAXI@Z
// @address 0x42d298 ?controller_event_should_go_to_parent@c_start_menu_settings_controls_thumbstick@@MAA_NPBVc_controller_input_message@@@Z
// @address 0x42d298 ?controller_event_should_go_to_parent@c_start_menu_settings_appearance@@MAA_NPBVc_controller_input_message@@@Z
// @address 0x52540 ??_7c_start_menu_settings_appearance@@6B@
// @address 0x4a8838 ??_Ec_start_menu_settings_appearance@@UAAPAXI@Z
// @address 0x4a8838 ??_Gc_start_menu_settings_appearance@@UAAPAXI@Z
// @address 0x52680 ??_7c_start_menu_settings_appearance_model@@6B@
// @address 0x4a8838 ??_Ec_start_menu_settings_appearance_model@@UAAPAXI@Z
// @address 0x4a8838 ??_Gc_start_menu_settings_appearance_model@@UAAPAXI@Z
// @address 0x42d298 ?controller_event_should_go_to_parent@c_start_menu_settings_appearance_model@@MAA_NPBVc_controller_input_message@@@Z
// @address 0x52830 ??_7c_start_menu_settings_appearance_emblem@@6B@
// @address 0x4a8838 ??_Ec_start_menu_settings_appearance_emblem@@UAAPAXI@Z
// @address 0x529b0 ??_7c_start_menu_settings_appearance_colors@@6B@
// @address 0x4a8838 ??_Ec_start_menu_settings_appearance_colors@@UAAPAXI@Z
// @address 0x52b40 ??_7c_start_menu_settings_voice@@6B@
// @address 0x4a8838 ??_Ec_start_menu_settings_voice@@UAAPAXI@Z
// @address 0x4a8838 ??_Gc_start_menu_settings_voice@@UAAPAXI@Z
// @address 0x42d298 ?controller_event_should_go_to_parent@c_start_menu_settings_voice@@MAA_NPBVc_controller_input_message@@@Z
// @address 0x52cb8 ??_7c_start_menu_settings_camera@@6B@
// @address 0x4a8838 ??_Ec_start_menu_settings_camera@@UAAPAXI@Z
// @address 0x4a8838 ??_Gc_start_menu_settings_camera@@UAAPAXI@Z
// @address 0x42d298 ?controller_event_should_go_to_parent@c_start_menu_settings_camera@@MAA_NPBVc_controller_input_message@@@Z
// @address 0x52e38 ??_7c_start_menu_settings_display@@6B@
// @address 0x4a8838 ??_Ec_start_menu_settings_display@@UAAPAXI@Z
// @address 0x4a8838 ??_Gc_start_menu_settings_display@@UAAPAXI@Z
// @address 0x42d298 ?controller_event_should_go_to_parent@c_start_menu_settings_display@@MAA_NPBVc_controller_input_message@@@Z
// @address 0x52fc0 ??_7c_start_menu_settings_film_autosave@@6B@
// @address 0x4a8838 ??_Ec_start_menu_settings_film_autosave@@UAAPAXI@Z
// @address 0x4a8838 ??_Gc_start_menu_settings_film_autosave@@UAAPAXI@Z
// @address 0x42d298 ?controller_event_should_go_to_parent@c_start_menu_settings_film_autosave@@MAA_NPBVc_controller_input_message@@@Z
// @address 0x53130 ??_7c_gui_screen_campaign_options@@6B@
// @address 0x4a8838 ??_Ec_gui_screen_campaign_options@@UAAPAXI@Z
// @address 0x4a8838 ??_Gc_gui_screen_campaign_options@@UAAPAXI@Z
// @address 0x53200 ??_7c_gui_screen_download_widget@@6B@
// @address 0x4c0310 ??_Ec_gui_screen_download_widget@@UAAPAXI@Z
// @address 0x4c0310 ??_Gc_gui_screen_download_widget@@UAAPAXI@Z
// @address 0x532d0 ??_7c_gui_alert_screen_widget@@6B@
// @address 0x4a8838 ??_Ec_gui_alert_screen_widget@@UAAPAXI@Z
// @address 0x4c0f98 ?post_initialize@c_gui_alert_screen_widget@@UAAXXZ
// @address 0x534d0 ??_7c_gui_screen_in_progress@@6B@
// @address 0x4a8838 ??_Ec_gui_screen_in_progress@@UAAPAXI@Z
// @address 0x53598 ??_7c_gui_screen_spartan_milestone_dialog@@6B@
// @address 0x4a8838 ??_Ec_gui_screen_spartan_milestone_dialog@@UAAPAXI@Z
// @address 0x4a8838 ??_Gc_gui_screen_spartan_milestone_dialog@@UAAPAXI@Z
// @address 0x53660 ??_7c_gui_screen_spartan_rank_dialog@@6B@
// @address 0x4a8838 ??_Ec_gui_screen_spartan_rank_dialog@@UAAPAXI@Z
// @address 0x4a8838 ??_Gc_gui_screen_spartan_rank_dialog@@UAAPAXI@Z
// @address 0x53728 ??_7c_gui_screen_campaign_settings@@6B@
// @address 0x4a8838 ??_Ec_gui_screen_campaign_settings@@UAAPAXI@Z
// @address 0x4a8838 ??_Gc_gui_screen_campaign_settings@@UAAPAXI@Z
// @address 0x538d0 ??_7c_gui_screen_campaign_select_difficulty@@6B@
// @address 0x53998 ??_7c_gui_screen_campaign_select_level@@6B@
// @address 0x53b68 ??_7c_gui_screen_pregame_lobby_campaign@@6B@
// @address 0x4a8838 ??_Ec_gui_screen_pregame_lobby_campaign@@UAAPAXI@Z
// @address 0x53d30 ??_7c_gui_screen_pregame_lobby_matchmaking@@6B@
// @address 0x4c5708 ??_Gc_gui_screen_pregame_lobby_matchmaking@@UAAPAXI@Z
// @address 0x4c5708 ??_Ec_gui_screen_pregame_lobby_matchmaking@@UAAPAXI@Z
// @address 0x53e80 ??_7c_gui_screen_pregame_lobby_multiplayer@@6B@
// @address 0x4a8838 ??_Ec_gui_screen_pregame_lobby_multiplayer@@UAAPAXI@Z
// @address 0x3fc598 ?get_gui_game_mode@c_gui_screen_pregame_lobby_multiplayer@@UAAJXZ
// @address 0x53f98 ??_7c_gui_screen_pregame_lobby_mapeditor@@6B@
// @address 0x4a8838 ??_Ec_gui_screen_pregame_lobby_mapeditor@@UAAPAXI@Z
// @address 0x45fc28 ?get_gui_game_mode@c_gui_screen_pregame_lobby_mapeditor@@UAAJXZ
// @address 0x54138 ??_7c_gui_screen_pregame_lobby_theater@@6B@
// @address 0x4a8838 ??_Ec_gui_screen_pregame_lobby_theater@@UAAPAXI@Z
// @address 0x4a8838 ??_Gc_gui_screen_pregame_lobby_theater@@UAAPAXI@Z
// @address 0x42d298 ?team_switching_allowed@c_gui_screen_pregame_lobby_theater@@MAA_NXZ
// @address 0x42d298 ?advanced_options_enabled@c_gui_screen_pregame_lobby_theater@@UAA_NXZ
// @address 0x3fc550 ?get_gui_game_mode@c_gui_screen_pregame_lobby_theater@@UAAJXZ
// @address 0x54228 ??_7c_gui_screen_pregame_switch_lobby@@6B@
// @address 0x544e0 ??_7c_gui_screen_matchmaking_advanced_options@@6B@
// @address 0x4cad10 ??_Ec_gui_screen_matchmaking_advanced_options@@UAAPAXI@Z
// @address 0x545e8 ??_7c_gui_screen_postgame_lobby@@6B@
// @address 0x4cb920 ??_Ec_gui_screen_postgame_lobby@@UAAPAXI@Z
// @address 0x54b08 ??_7c_gui_game_browser@@6B@
// @address 0x4a8838 ??_Ec_gui_game_browser@@UAAPAXI@Z
// @address 0x4a8838 ??_Gc_gui_game_browser@@UAAPAXI@Z
// @address 0x54c58 ??_7c_gui_screen_maximum_party_size@@6B@
// @address 0x54f60 ??_7c_gui_screen_alpha_legal@@6B@
// @address 0x4a8838 ??_Ec_gui_screen_alpha_legal@@UAAPAXI@Z
// @address 0x55028 ??_7c_gui_screen_alpha_motd@@6B@
// @address 0x4a8838 ??_Ec_gui_screen_alpha_motd@@UAAPAXI@Z
// @address 0x550f0 ??_7c_gui_screen_alpha_locked_down@@6B@
// @address 0x4a8838 ??_Ec_gui_screen_alpha_locked_down@@UAAPAXI@Z
// @address 0x551b8 ??_7c_gui_screen_alpha_motd_editor@@6B@
// @address 0x4a8838 ??_Ec_gui_screen_alpha_motd_editor@@UAAPAXI@Z
// @address 0x5bec98 ?post_initialize@c_gui_screen_alpha_motd_editor@@UAAXXZ
// @address 0x554c0 ??_7c_gui_screen_carnage_report@@6B@
// @address 0x4a8838 ??_Ec_gui_screen_carnage_report@@UAAPAXI@Z
// @address 0x4ebb8 ??_7c_gui_screen_scoreboard@@6B@
// @address 0x4a8838 ??_Ec_gui_screen_scoreboard@@UAAPAXI@Z
// @address 0x499198 ?get_render_data_size@c_gui_screen_scoreboard@@MAA?AW4e_render_data_size@@XZ
// @address 0x55730 ??_7c_gui_screen_matchmaking_searching@@6B@
// @address 0x4d9e70 ??_Ec_gui_screen_matchmaking_searching@@UAAPAXI@Z
// @address 0x3fc598 ?get_gui_location@c_gui_screen_matchmaking_searching@@UBA?AW4e_gui_location@@XZ
// @address 0x45fc28 ?get_gui_location@c_gui_screen_matchmaking_match_found@@UBA?AW4e_gui_location@@XZ
// @address 0x55988 ??_7c_gui_screen_matchmaking_match_found@@6B@
// @address 0x4a8838 ??_Ec_gui_screen_matchmaking_match_found@@UAAPAXI@Z
// @address 0x4a8838 ??_Gc_gui_screen_matchmaking_match_found@@UAAPAXI@Z
// @address 0x50818 ??_7c_sandbox_budget_summary_screen_widget@@6B@
// @address 0x508e0 ??_7c_sandbox_object_menu_screen_widget@@6B@
// @address 0x4a8838 ??_Ec_sandbox_object_menu_screen_widget@@UAAPAXI@Z
// @address 0x55a50 ??_7c_sandbox_object_properties_screen_widget@@6B@
// @address 0x4e800 ??_7c_observer_camera_list_screen@@6B@
// @address 0x4a8838 ??_Ec_observer_camera_list_screen@@UAAPAXI@Z
// @address 0x4a8838 ??_Gc_observer_camera_list_screen@@UAAPAXI@Z
// @address 0x55bf8 ??_7c_saved_film_control_pad@@6B@
// @address 0x4a8838 ??_Ec_saved_film_control_pad@@UAAPAXI@Z
// @address 0x55d28 ??_7c_gui_screen_take_screenshot@@6B@
// @address 0x4a8838 ??_Ec_gui_screen_take_screenshot@@UAAPAXI@Z
// @address 0x4a8838 ??_Gc_gui_screen_take_screenshot@@UAAPAXI@Z
// @address 0x55df0 ??_7c_gui_screen_saved_film_snippet@@6B@
// @address 0x4a8838 ??_Ec_gui_screen_saved_film_snippet@@UAAPAXI@Z
// @address 0x4a8838 ??_Gc_gui_screen_saved_film_snippet@@UAAPAXI@Z
// @address 0x4e3b8 ??_7c_gui_screen_terminal@@6B@
// @address 0x4a8838 ??_Ec_gui_screen_terminal@@UAAPAXI@Z

template<typename t_type> static __forceinline void store_ordered(t_type *destination, t_type value)
{
    t_type *pointer = destination;
    *pointer = value;
}

#define UI_MALLOC_NEW new(0, 0, _ui_allocation_marker_dummy)
#define WM_ALLOCATE(type) ((type *)operator new(sizeof(type), 0, 0, _ui_allocation_marker_dummy))
typedef char window_manager_game_options_size[(sizeof(void *) != 4 || ((sizeof(c_gui_screen_game_options) == 0x11568))) ? 1 : -1];

__forceinline c_start_menu_settings_appearance::c_start_menu_settings_appearance(long name) :
    c_start_menu_pane_screen_widget(name)
{
    m_automatic_button_key = NONE;
    m_translation = 0.0f;
    m_rotation = 0.0f;
    m_virtual_keyboard_task = c_virtual_keyboard_task::get_instance(
        "..\\interface\\gui_screens\\start_menu\\panes\\"
        "settings_appearance\\start_menu_settings_appearance.cpp",
        29, _controller_index_none, 0, 0, 0, 256, 0);
}

__forceinline c_gui_screen_matchmaking_match_found::c_gui_screen_matchmaking_match_found(long name) :
    c_gui_screen_widget(name), previous_countdown(0), countdown_started(false), previous_veto_count(0)
{
}

__forceinline c_start_menu_settings_appearance_colors::c_start_menu_settings_appearance_colors(long name) :
    c_start_menu_pane_screen_widget(name)
{
    m_translation = 0.0f;
    m_rotation = 0.0f;
    m_automatic_button_key = NONE;
}

__forceinline c_main_menu_screen_widget::c_main_menu_screen_widget(long name) :
    c_gui_screen_widget(name), mode(0), pad1a8c(false), active(false), m_catalogues_busy(false), m_1ab0(0)
{
}

__forceinline c_gui_screen_carnage_report::c_gui_screen_carnage_report(long name) :
    c_gui_screen_widget(name), current_value_name(0), player_index(NONE)
{
    if (tls_game_globals()->options.game_mode == 1 ||
        name == pregame_lobby_odst_string_id(0x100c8) || name == pregame_lobby_odst_string_id(0x100c9))
        report_type = 2;
    else if (user_interface_networking_get_final_game_results())
        report_type = 1;
    else
        report_type = 0;
}

c_gui_screen_widget *c_window_manager::allocate_named_screen(long screen_name)
{
    c_gui_screen_widget *screen = 0;
    if (c_window_manager::locate_screen_definition_tag_by_name(screen_name) != NONE)
    {
        if (screen_name == _string_id_error_ok)
            screen = UI_MALLOC_NEW c_error_dialog_ok_screen_widget(screen_name);
        else if (screen_name == _main_menu_string_main_menu)
            screen = UI_MALLOC_NEW c_main_menu_screen_widget(screen_name);
        else if (screen_name == _start_menu_string_start_menu)
            screen = UI_MALLOC_NEW c_start_menu_screen_widget(screen_name);
        else if (screen_name == _start_menu_string_start_menu_game_campaign)
            screen = UI_MALLOC_NEW c_start_menu_game_campaign(screen_name);
        else if (screen_name == _start_menu_string_start_menu_game_multiplayer)
            screen = UI_MALLOC_NEW c_start_menu_game_multiplayer(screen_name);
        else if (screen_name == _start_menu_string_start_menu_game_editor)
            screen = UI_MALLOC_NEW c_start_menu_game_editor(screen_name);
        else if (screen_name == _start_menu_string_start_menu_game_cooperative)
            screen = UI_MALLOC_NEW c_start_menu_game_saved_film(screen_name);
        else if (screen_name == _start_menu_string_start_menu_game_saved_film)
            screen = UI_MALLOC_NEW c_gui_start_menu_hq_service_record(screen_name);
        else if (screen_name == _start_menu_string_start_menu_service_record)
            screen = UI_MALLOC_NEW c_gui_start_menu_hq_service_record_pane(screen_name);
        else if (screen_name == _start_menu_string_start_menu_file_share)
            screen = UI_MALLOC_NEW c_gui_start_menu_hq_service_record_file_share(screen_name);
        else if (screen_name == _start_menu_string_start_menu_bungie_file_share)
            screen = UI_MALLOC_NEW c_gui_start_menu_hq_service_record_file_share(screen_name);
        else if (screen_name == _string_id_start_menu_hq_service_record_file_share_choose_category)
            screen = UI_MALLOC_NEW c_gui_start_menu_hq_service_record_file_share_choose_category(screen_name);
        else if (screen_name == _string_id_start_menu_hq_service_record_file_share_choose_item)
            screen = UI_MALLOC_NEW c_gui_start_menu_hq_service_record_file_share_choose_item(screen_name);
        else if (screen_name == _string_id_start_menu_hq_service_record_file_share_item_selected)
            screen = UI_MALLOC_NEW c_gui_start_menu_hq_service_record_file_share_item_selected(screen_name);
        else if (screen_name == _start_menu_string_start_menu_hq_screenshots)
            screen = UI_MALLOC_NEW s_gui_start_menu_settings_screenshots(screen_name);
        else if (screen_name == _string_id_start_menu_hq_screenshots_item_options)
            screen = UI_MALLOC_NEW c_gui_start_menu_hq_screenshots_submenu(screen_name);
        else if (screen_name == _start_menu_string_start_menu_hq_transfers)
            screen = UI_MALLOC_NEW c_gui_start_menu_hq_transfers(screen_name);
        else if (screen_name == _string_id_start_menu_hq_transfers_item_selected)
            screen = UI_MALLOC_NEW c_gui_start_menu_hq_transfers_item_selected(screen_name);
        else if (screen_name == _start_menu_string_start_menu_hq)
            screen = UI_MALLOC_NEW c_start_menu_settings(screen_name);
        else if (screen_name == _start_menu_string_start_menu_settings_controls)
            screen = UI_MALLOC_NEW c_start_menu_settings_controls(screen_name);
        else if (screen_name == _start_menu_string_start_menu_settings_controls_button)
            screen = UI_MALLOC_NEW c_start_menu_settings_controls_button(screen_name);
        else if (screen_name == _start_menu_string_start_menu_settings_controls_thumbstick)
            screen = UI_MALLOC_NEW c_start_menu_settings_controls_thumbstick(screen_name);
        else if (screen_name == _start_menu_string_start_menu_settings_appearance)
            screen = UI_MALLOC_NEW c_start_menu_settings_appearance(screen_name);
        else if (screen_name == _start_menu_string_start_menu_settings_appearance_model)
            screen = UI_MALLOC_NEW c_start_menu_settings_appearance_model(screen_name);
        else if (screen_name == _start_menu_string_start_menu_settings_appearance_emblem)
            screen = UI_MALLOC_NEW c_start_menu_settings_appearance_emblem(screen_name);
        else if (screen_name == _start_menu_string_start_menu_settings_appearance_colors)
            screen = UI_MALLOC_NEW c_start_menu_settings_appearance_colors(screen_name);
        else if (screen_name == _start_menu_string_start_menu_settings_voice)
            screen = UI_MALLOC_NEW c_start_menu_settings_voice(screen_name);
        else if (screen_name == _start_menu_string_start_menu_settings_camera)
            screen = UI_MALLOC_NEW c_start_menu_settings_camera(screen_name);
        else if (screen_name == _start_menu_string_start_menu_settings_display)
            screen = UI_MALLOC_NEW c_start_menu_settings_display(screen_name);
        else if (screen_name == _start_menu_string_start_menu_settings_film_autosave)
            screen = UI_MALLOC_NEW c_start_menu_settings_film_autosave(screen_name);
        else if (screen_name == _string_id_screenshots_viewer)
            screen = UI_MALLOC_NEW c_gui_screen_campaign_options(screen_name);
        else if (screen_name == _string_id_screenshots_file_share_previewer)
            screen = UI_MALLOC_NEW c_gui_screen_download_widget(screen_name);
        else if (screen_name == _string_id_gui_alert_nonblocking)
            screen = UI_MALLOC_NEW c_gui_alert_screen_widget(screen_name);
        else if (screen_name == _string_id_gui_alert_toast)
            screen = UI_MALLOC_NEW c_gui_alert_screen_widget(screen_name);
        else if (screen_name == _string_id_gui_alert_ingame_full)
            screen = UI_MALLOC_NEW c_gui_alert_screen_widget(screen_name);
        else if (screen_name == _string_id_gui_alert_ingame_split)
            screen = UI_MALLOC_NEW c_gui_alert_screen_widget(screen_name);
        else if (screen_name == _string_id_gui_dialog_two_items)
            screen = UI_MALLOC_NEW c_gui_dialog_screen_widget(screen_name);
        else if (screen_name == _string_id_gui_dialog_four_items)
            screen = UI_MALLOC_NEW c_gui_dialog_screen_widget(screen_name);
        else if (screen_name == pregame_lobby_odst_string_id(0x100c4))
            {
                auto *loading = UI_MALLOC_NEW c_gui_screen_in_progress(screen_name);
                if (loading)
                {
                    loading->setup(pregame_lobby_odst_string_id(0x100c5), pregame_lobby_odst_string_id(0x100c6));
                }
                screen = loading;
            }
        else if (screen_name == _string_id_in_progress || screen_name == pregame_lobby_odst_string_id(0x10688))
            screen = UI_MALLOC_NEW c_gui_screen_in_progress(screen_name);
        else if (screen_name == _string_id_in_progress_mini)
            screen = UI_MALLOC_NEW c_gui_screen_in_progress(screen_name);
        else if (screen_name == _string_id_in_progress_mini_me)
            screen = UI_MALLOC_NEW c_gui_screen_in_progress(screen_name);
        else if (screen_name == _string_id_spartan_milestone_dialog)
            screen = UI_MALLOC_NEW c_gui_screen_spartan_milestone_dialog(screen_name);
        else if (screen_name == _string_id_spartan_rank_dialog)
            screen = UI_MALLOC_NEW c_gui_screen_spartan_rank_dialog(screen_name);
#if defined(HALO3_64BIT)
        else if (screen_name == pregame_lobby_odst_string_id(_pregame_lobby_campaign_odst_string_campaign_select_scoring) ||
            screen_name == pregame_lobby_odst_string_id(0x100ac))
            screen = UI_MALLOC_NEW c_gui_screen_select_scoring(screen_name);
#endif
        else if (screen_name == _player_select_string_campaign_settings ||
            screen_name == pregame_lobby_odst_string_id(_pregame_lobby_campaign_odst_string_campaign_select_skulls) ||
            screen_name == pregame_lobby_odst_string_id(_pregame_lobby_survival_odst_string_survival_select_skulls))
            screen = UI_MALLOC_NEW c_gui_screen_campaign_settings(screen_name);
        else if (screen_name == _string_id_campaign_select_difficulty ||
            screen_name == pregame_lobby_odst_string_id(0x100a6))
            screen = UI_MALLOC_NEW c_gui_screen_campaign_select_difficulty(screen_name);
        else if (screen_name == _string_id_campaign_select_level)
            screen = UI_MALLOC_NEW c_gui_screen_campaign_select_level(screen_name);
        else if (screen_name == _string_id_pregame_lobby_campaign)
            screen = UI_MALLOC_NEW c_gui_screen_pregame_lobby_campaign(screen_name);
        else if (screen_name == _string_id_pregame_lobby_matchmaking)
            screen = UI_MALLOC_NEW c_gui_screen_pregame_lobby_matchmaking(screen_name);
        else if (screen_name == _string_id_pregame_lobby_multiplayer)
            screen = UI_MALLOC_NEW c_gui_screen_pregame_lobby_multiplayer(screen_name);
        else if (screen_name == _string_id_pregame_lobby_mapeditor)
            screen = UI_MALLOC_NEW c_gui_screen_pregame_lobby_mapeditor(screen_name);
        else if (screen_name == _string_id_pregame_lobby_theater)
            screen = UI_MALLOC_NEW c_gui_screen_pregame_lobby_theater(screen_name);
        // ODST 0x8251edd4 / 0x8251ed18 / 0x8251ed5c: the Firefight lobby, and its difficulty and arena pickers, which
        // reuse the campaign pickers' classes
        else if (screen_name == pregame_lobby_odst_string_id(_pregame_lobby_survival_odst_string_pregame_lobby_survival))
            screen = UI_MALLOC_NEW c_gui_screen_pregame_lobby_survival(screen_name);
        else if (screen_name == pregame_lobby_odst_string_id(_pregame_lobby_survival_odst_string_survival_select_difficulty))
            screen = UI_MALLOC_NEW c_gui_screen_campaign_select_difficulty(screen_name);
        else if (screen_name == pregame_lobby_odst_string_id(_pregame_lobby_survival_odst_string_survival_select_level))
            screen = UI_MALLOC_NEW c_gui_screen_campaign_select_level(screen_name);
        else if (screen_name == _string_id_pregame_switch_lobby)
            screen = UI_MALLOC_NEW c_gui_screen_pregame_switch_lobby(screen_name);
        else if (screen_name == _string_id_pregame_selection ||
            screen_name == pregame_lobby_odst_string_id(_pregame_lobby_odst_string_pregame_players_selection))
            {
                c_gui_screen_pregame_selection *object = WM_ALLOCATE(c_gui_screen_pregame_selection);
                screen = object ? new (object) c_gui_screen_pregame_selection(screen_name) : 0;
            }
        else if (screen_name == _string_id_pregame_advanced_options_matchmaking)
            screen = UI_MALLOC_NEW c_gui_screen_matchmaking_advanced_options(screen_name);
        else if (screen_name == _string_id_postgame_lobby)
            screen = UI_MALLOC_NEW c_gui_screen_postgame_lobby(screen_name);
        else if (screen_name == _player_select_string_player_select)
            {
                c_gui_player_select_screen_widget *object = WM_ALLOCATE(c_gui_player_select_screen_widget);
                screen = object ? new (object) c_gui_player_select_screen_widget(screen_name) : 0;
            }
        else if (screen_name == _string_id_game_browser)
            screen = UI_MALLOC_NEW c_gui_game_browser(screen_name);
        else if (screen_name == _string_id_boot_betrayer)
            {
                c_gui_screen_boot_betrayer *object = WM_ALLOCATE(c_gui_screen_boot_betrayer);
                screen = object ? gui_screen_boot_betrayer_construct(object, screen_name) : 0;
            }
        else if (screen_name == _string_id_boot_betrayer_splitscreen)
            {
                c_gui_screen_boot_betrayer *object = WM_ALLOCATE(c_gui_screen_boot_betrayer);
                screen = object ? gui_screen_boot_betrayer_construct(object, screen_name) : 0;
            }
        else if (screen_name == _string_id_maximum_party_size)
            screen = UI_MALLOC_NEW c_gui_screen_maximum_party_size(screen_name);
        else if (screen_name == _string_id_game_details)
            screen = UI_MALLOC_NEW c_gui_game_details(screen_name);
        else if (screen_name == _string_id_game_options)
            screen = UI_MALLOC_NEW c_gui_screen_game_options(screen_name);
        else if (screen_name == _main_menu_string_alpha_legal)
            screen = UI_MALLOC_NEW c_gui_screen_alpha_legal(screen_name);
        else if (screen_name == _string_id_alpha_motd)
            screen = UI_MALLOC_NEW c_gui_screen_alpha_motd(screen_name);
#if !defined(_XBOX) || defined(__clang__)
        else if (screen_name != 0 && screen_name == gui_screen_vidmaster_popup_name())
            screen = UI_MALLOC_NEW c_gui_screen_vidmaster_popup(screen_name); // ODST's Vidmaster pop-up (main.cpp)
#endif
        else if (screen_name == _start_menu_string_alpha_locked_down)
            screen = UI_MALLOC_NEW c_gui_screen_alpha_locked_down(screen_name);
        else if (screen_name == _string_id_forge_legal)
            screen = UI_MALLOC_NEW c_gui_screen_alpha_motd_editor(screen_name);
        else if (screen_name == _string_id_carnage_report ||
            screen_name == pregame_lobby_odst_string_id(0x100c8) ||
            screen_name == pregame_lobby_odst_string_id(0x100c9))
            screen = UI_MALLOC_NEW c_gui_screen_carnage_report(screen_name);
        else if (screen_name == _player_select_string_carnage_report_player_details)
            {
                c_gui_player_select_screen_widget *object = WM_ALLOCATE(c_gui_player_select_screen_widget);
                screen = object ? new (object) c_gui_player_select_screen_widget(screen_name) : 0;
            }
        else if (screen_name == _player_select_string_scoreboard)
            screen = UI_MALLOC_NEW c_gui_screen_scoreboard(screen_name);
        else if (screen_name == _string_id_scoreboard_half)
            screen = UI_MALLOC_NEW c_gui_screen_scoreboard(screen_name);
        else if (screen_name == _game_details_string_scoreboard_player_select)
            {
                c_gui_player_select_screen_widget *object = WM_ALLOCATE(c_gui_player_select_screen_widget);
                screen = object ? new (object) c_gui_player_select_screen_widget(screen_name) : 0;
            }
        else if (screen_name == _string_id_scoreboard_player_select_splitscreen)
            {
                c_gui_player_select_screen_widget *object = WM_ALLOCATE(c_gui_player_select_screen_widget);
                screen = object ? new (object) c_gui_player_select_screen_widget(screen_name) : 0;
            }
        else if (screen_name == _string_id_matchmaking_searching)
            screen = UI_MALLOC_NEW c_gui_screen_matchmaking_searching(screen_name);
        else if (screen_name == _string_id_matchmaking_match_found)
            screen = UI_MALLOC_NEW c_gui_screen_matchmaking_match_found(screen_name);
        else if (screen_name == _string_id_sandbox_budget_screen)
            screen = UI_MALLOC_NEW c_sandbox_budget_summary_screen_widget(screen_name);
        else if (screen_name == _string_id_sandbox_budget_screen_splitscreen)
            screen = UI_MALLOC_NEW c_sandbox_budget_summary_screen_widget(screen_name);
        else if (screen_name == _string_id_sandbox_objects_menu)
            screen = UI_MALLOC_NEW c_sandbox_object_menu_screen_widget(screen_name);
        else if (screen_name == _string_id_sandbox_objects_menu_splitscreen)
            screen = UI_MALLOC_NEW c_sandbox_object_menu_screen_widget(screen_name);
        else if (screen_name == _string_id_sandbox_object_properties_panel)
            screen = UI_MALLOC_NEW c_sandbox_object_properties_screen_widget(screen_name);
        else if (screen_name == _string_id_sandbox_object_properties_panel_splitscreen)
            screen = UI_MALLOC_NEW c_sandbox_object_properties_screen_widget(screen_name);
        else if (screen_name == _string_id_observer_camera_list_screen)
            screen = UI_MALLOC_NEW c_observer_camera_list_screen(screen_name);
        else if (screen_name == _string_id_observer_camera_list_splitscreen)
            screen = UI_MALLOC_NEW c_observer_camera_list_screen(screen_name);
        else if (screen_name == _string_id_saved_film_control_pad)
            screen = UI_MALLOC_NEW c_saved_film_control_pad(screen_name);
        else if (screen_name == _string_id_saved_film_take_screenshot)
            screen = UI_MALLOC_NEW c_gui_screen_take_screenshot(screen_name);
        else if (screen_name == _string_id_saved_film_snippet)
            screen = UI_MALLOC_NEW c_gui_screen_saved_film_snippet(screen_name);
        else if (screen_name == _string_id_terminal_screen)
            screen = UI_MALLOC_NEW c_gui_screen_terminal(screen_name);
    }
    return screen;
}

static __forceinline float user_interface_window_manager_absolute(const float &value)
{
    if (value < 0.0f)
        return -value;
    return value;
}

// @address 0x4829c0 ?gui_widget_depth_sort_proc@@YAHPBX0@Z
int gui_widget_depth_sort_proc(const void *first_entry, const void *second_entry)
{
    const s_window_manager_render_list_entry *first = static_cast<const s_window_manager_render_list_entry *>(first_entry);
    const s_window_manager_render_list_entry *second = static_cast<const s_window_manager_render_list_entry *>(second_entry);
    float epsilon = k_window_manager_depth_epsilon;
    float first_depth = first->rendered_depth;
    float second_depth = second->rendered_depth;
    float depth_difference = user_interface_window_manager_absolute(first_depth - second_depth);
    if (depth_difference <= epsilon) {
        if (first->render_depth_bias <= second->render_depth_bias) {
            if (first->render_depth_bias < second->render_depth_bias)
                return -1;
            if (first->type >= second->type)
                return first->type > second->type ? -1 : 0;
        }
        return 1;
    }
    return first_depth < second_depth ? 1 : (first_depth > second_depth ? -1 : 0);
}
// @address 0xa0198 window_manager_is_controller_input_suppressed
extern "C" bool window_manager_is_controller_input_suppressed(c_window_manager *window_manager, e_controller_index controller_index)
{
    c_gui_screen_widget *responding_screen = window_manager->get_responding_screen(controller_index, 0);
    c_gui_screen_widget *start_menu = window_manager->get_screen_by_name(_console_window, _start_menu_string_start_menu);
    c_window_manager *screen_stacks = window_manager;
    bool result = true; result = result && screen_stacks->m_fade_held != 0;
    if (responding_screen &&
        (responding_screen->m_name == _player_select_string_scoreboard ||
         responding_screen->m_name == _string_id_scoreboard_half))
    {
        result = result || start_menu != 0;
    }
    else
    {
        result = result || responding_screen != 0;
        result = result || start_menu != 0;
        result = result || screen_stacks->m_controller_screen_counts[controller_index] <= 1;
    }
    return result;
}

static __forceinline void window_manager_update_last_input_time()
{
    long milliseconds = g_user_interface_globals.milliseconds.peek();
    __lwsync();
    _InterlockedExchange(&g_user_interface_globals.last_input.value, milliseconds);
}
static __forceinline void window_manager_accept_sign_in_dialog(e_controller_index controller)
{
    g_user_interface_networking_globals.start_pending = false;
    g_user_interface_networking_globals.start_state = 0;
    g_user_interface_networking_globals.start_controller = controller;
}
static __forceinline bool window_manager_player_slot_in_state(short user_index, long state)
{
    bool result = false;
    if (user_index >= 0 && user_index < 4)
        result = g_network_session_interface_local_users[user_index].state == state;
    return result;
}
static __forceinline bool window_manager_screen_accepts_any_controller(long screen_name)
{
    bool result;
    if (screen_name == _string_id_error_ok || (screen_name > _start_menu_string_start_menu_settings_display && screen_name <= _string_id_gui_dialog_four_items))
        result = true;
    else
        result = false;
    return result;
}

#if defined(HALO3_64BIT)
extern "C" unsigned int port_string_id_translate(unsigned int);
extern "C" unsigned int port_string_id_from_name(const char *);
extern "C" int port_input_last_source_is_kbm(void);
#endif
static long pda_string_id(unsigned long name)
{
#if defined(HALO3_64BIT)
    return port_string_id_translate(name);
#else
    return name;
#endif
}

static long pda_string_id_from_name(const char *name, unsigned long fallback_h100_id)
{
#if defined(HALO3_64BIT)
    const unsigned int resolved = port_string_id_from_name(name);
    return resolved ? (long)resolved : (long)port_string_id_translate(fallback_h100_id);
#else
    (void)name;
    return fallback_h100_id;
#endif
}

static long pda_numbered_widget_id(const char *prefix, bool two_digits, long index, unsigned long fallback_first_id)
{
    char name[48];
    long len = 0;
    while (prefix[len] && len < 40) {
        name[len] = prefix[len];
        ++len;
    }
    const long number = index + 1;
    if (two_digits || number >= 10)
        name[len++] = (char)('0' + (number / 10));
    name[len++] = (char)('0' + (number % 10));
    name[len] = '\0';
    return pda_string_id_from_name(name, fallback_first_id + (unsigned long)index);
}

static long pda_screen_name(long panel, bool half)
{
    // Retail scn3 names in h100: map, fourth-wall recordings, objectives.
    static const unsigned long names[] = { 0x10532, 0x10559, 0x10564 };
    return pda_string_id(names[panel] + half);
}

static long pda_panel_of_name(long name)
{
    for (long i = 0; i < 3; ++i)
        if (name == pda_screen_name(i, false) || name == pda_screen_name(i, true))
            return i;
    return NONE;
}

static long pda_panel_of_screen(const c_gui_screen_widget *screen)
{
    return screen ? pda_panel_of_name(screen->m_name) : NONE;
}

static void pda_initialize_panel(c_gui_screen_widget *screen)
{
    const long panel = pda_panel_of_screen(screen);
    if (!game_globals || !global_scenario || (panel != 0 && panel != 2))
        return;

    // NAV 0x825475a0 and INTEL 0x8255fc50 select the groups from the gpdt map type.
    const bool survival = game_globals->options.survival_mode_enabled;
    bool flashback = false;
    for (long i = 0; const s_game_progression_map *map = game_progression_get_map(i); ++i) {
        if (map->campaign_id == global_scenario->campaign_id && map->map_id == global_scenario->map_id) {
            flashback = map->type == _game_progression_map_returns_to_hub;
            if (panel == 2)
                gui_screen_widget_set_display_group(screen, c_gui_screen_widget::_display_group_type_group, map->name);
            break;
        }
    }
    screen->set_child_visible(_gui_group_widget, pda_string_id(0x1054e), survival);
    screen->set_child_visible(_gui_group_widget, pda_string_id(0x1054d), !survival);
    screen->set_child_visible(_gui_group_widget, pda_string_id(0x1054c), !survival && flashback);
    screen->set_child_visible(_gui_group_widget, pda_string_id(0x1054b), !survival && !flashback);
}

static const s_pda_marker_group *pda_beacon_group()
{
    const long name = pda_string_id(0x1053a);
    for (const s_pda_marker_group &group : g_odst_map_state->groups)
        if (group.name == name)
            return &group;
    return NULL;
}

static long pda_beacon_under_cursor(c_gui_screen_widget &screen, const s_pda_player_state &player);

// Retail filters the authored datasource by the value of its name column. This also
// compacts the visible rows and keeps the list's scroll indicators in sync.
static void pda_filter_rows(c_gui_list_widget &list, unsigned long visible)
{
    c_gui_data *data = list.get_data();
    if (!data)
        return;
    data->clear_disabled_elements();
    const long count = data->get_current_item_count();
    for (long i = 0; i < count; ++i) {
        long name;
        if ((i >= 32 || !(visible & (1UL << i))) && data->get_string_id_value(i, _string_id_name, &name))
            data->set_disabled_element(_string_id_name, name);
    }
    const long last = MAX(0L, data->get_current_item_count() - list.get_item_count(true));
    list.m_scroll_position = MIN(list.m_scroll_position, last);
}

static void pda_update_nav_lists(c_gui_screen_widget &screen, const s_pda_player_state &player, unsigned long milliseconds)
{
    // 0x825489ac: the right list has a player and an optional placed waypoint per participant.
    if (c_gui_list_widget *list = screen.get_child_list_widget(pda_string_id(0x10127))) {
        const wchar_t *names[8] = {};
        unsigned long visible = 0;
        long index = player.player_index;
        for (long slot = 0, other = NONE; slot < 4 && index != NONE; ++slot) {
            const player_datum *participant = (const player_datum *)datum_try_and_get(player_data, index);
            if (participant && participant->unit_index != NONE) {
                names[2 * slot] = participant->configuration.host.name;
                visible |= 1UL << (2 * slot);
            }
            const s_pda_player_state *state = pda_get_player(index);
            if (state && state->waypoint_set)
                visible |= 2UL << (2 * slot);
            do { other = data_next_index(player_data, other); } while (other == player.player_index);
            index = other;
        }
        pda_filter_rows(*list, visible);
        for (c_gui_widget *row = list->get_children(); row; row = row->get_next()) {
            if (row->get_type() != _gui_list_item_widget)
                continue;
            const long handle = row->get_element_handle();
            if ((unsigned long)handle < NUMBEROF(names)) {
                if (c_gui_text_widget *label = row->get_child_text_widget(0)) {
                    if (names[handle] && names[handle][0])
                        label->set_text(names[handle]);
                    else
                        label->set_text_from_string_id(&screen, pda_string_id(handle & 1 ? 0x10536 + handle / 2 : 0x10546));
                }
            }
        }
    }
    const s_pda_marker_group *group = pda_beacon_group();
    unsigned long visible = 0;
    long selected_beacon_handle = NONE;
    if (group) {
        for (long i = 0; i < group->count; ++i) {
            const s_pda_marker &marker = group->markers[i];
            if (!marker.type && (unsigned short)marker.index < global_scenario->cutscene_flags.count()) {
                visible |= 1UL << i;
                if (marker.index == player.selected_beacon && selected_beacon_handle == NONE)
                    selected_beacon_handle = i;
            }
        }
    }
    // 0x82549060: beacon labels come from the active marker's scenario cutscene flag.
    if (c_gui_list_widget *list = screen.get_child_list_widget(pda_string_id(0x1054f))) {
        pda_filter_rows(*list, visible);
        if (selected_beacon_handle != NONE)
            list->set_focused_element_handle(selected_beacon_handle, true);
        for (c_gui_widget *row = list->get_children(); row; row = row->get_next()) {
            if (row->get_type() != _gui_list_item_widget)
                continue;
            const long handle = row->get_element_handle();
            if (group && (unsigned long)handle < (unsigned long)group->count && (visible & (1UL << handle)))
                if (c_gui_text_widget *label = row->get_child_text_widget(0))
                    label->set_text_from_string_id(&screen, global_scenario->cutscene_flags[group->markers[handle].index].name);
        }
    }
    if (c_gui_list_widget *buttons = screen.get_child_list_widget(pda_string_id(0x10551))) {
        const bool select = visible && pda_beacon_under_cursor(screen, player) != NONE;
        pda_filter_rows(*buttons, (select ? 2UL : 1UL) | (player.waypoint_set ? 4UL : 0UL));
        // Buttons have just changed element handles. Refresh their datasource-bound children.
        buttons->update(milliseconds);
    }
}

static void pda_next_beacon(s_pda_player_state &player, bool backwards)
{
    long first = NONE, previous = NONE;
    bool after = false;
    if (const s_pda_marker_group *group = pda_beacon_group()) {
        for (long j = 0; j < group->count; ++j) {
            const s_pda_marker &marker = group->markers[j];
            if (marker.type != 0 || (unsigned short)marker.index >= global_scenario->cutscene_flags.count())
                continue;
            if (first == NONE)
                first = marker.index;
            if ((after && !backwards) || (backwards && marker.index == player.selected_beacon && previous != NONE)) {
                player.selected_beacon = backwards ? previous : marker.index;
                return;
            }
            after = marker.index == player.selected_beacon;
            previous = marker.index;
        }
    }
    player.selected_beacon = backwards ? previous : first;
}

static const s_pda_definition *pda_get_map(long index)
{
    if (!global_scenario)
        return NULL;
    const s_tag_block *definitions = &global_scenario->pda_definitions;
    if (global_scenario->scenario_pda.index != NONE)
        definitions = TAG_TRY_AND_GET('spda', s_tag_block, global_scenario->scenario_pda.index);
    if (!definitions || !definitions->address || index < 0 || index >= definitions->count)
        return NULL;
    return &((const s_pda_definition *)definitions->address)[index];
}

static long pda_map_index()
{
    return g_odst_map_state->definition == NONE ? 0 : g_odst_map_state->definition;
}

static const object_datum *pda_get_unit(long user)
{
    return (const object_datum *)object_try_and_get_and_verify_type(player_mapping_globals->unit_indices[user], _object_mask_unit);
}

// An object's place in the world: object_datum::position is its parent's frame for an object riding in or on another
// (a player in a vehicle or on a turret), so the map had shown where they got in until they got out again
struct s_pda_world_pose
{
    real_point3d origin;
    real_vector3d forward;
};

static bool pda_object_world_pose(long object_index, s_pda_world_pose &pose)
{
    if (object_index == NONE || !object_try_and_get_and_verify_type(object_index, ~0u))
        return false;
    object_get_origin(object_index, &pose.origin);
    object_get_orientation(object_index, &pose.forward, nullptr);
    return true;
}

static bool pda_unit_world_pose(long user, s_pda_world_pose &pose)
{
    return pda_get_unit(user) && pda_object_world_pose(player_mapping_globals->unit_indices[user], pose);
}

static bool pda_focus_camera_on(s_pda_player_state &player, const real_point3d &target)
{
    const long map_index = pda_map_index();
    const s_pda_definition *map = pda_get_map(map_index);
    if (!map || !player.camera.initialized || player.camera.definition != map_index)
        return false;
    real_point3d next = player.camera.center;
    next.x = PIN(target.x, map->minimum.x, map->maximum.x);
    next.y = PIN(target.y, map->minimum.y, map->maximum.y);
    const float dx = next.x - player.camera.center.x;
    const float dy = next.y - player.camera.center.y;
    player.camera.center = next;
    player.camera.pan_velocity = {};
    player.camera.moved = true;
    return dx * dx + dy * dy > 0.25f;
}

static bool pda_focus_selected_beacon(s_pda_player_state &player)
{
    if (!global_scenario || (unsigned long)player.selected_beacon >= (unsigned long)global_scenario->cutscene_flags.count())
        return false;
    return pda_focus_camera_on(player, global_scenario->cutscene_flags[player.selected_beacon].position);
}

// ODST Y-button focus cycle on NAV: Player -> Custom Waypoint (if set) -> Active Beacons (if any).
static bool pda_cycle_camera_focus(s_pda_player_state &player, long user)
{
    real_point3d targets[10];
    long target_beacons[10];
    long count = 0;
    s_pda_world_pose pose;
    if (pda_unit_world_pose(user, pose)) {
        targets[count] = pose.origin;
        target_beacons[count++] = NONE;
    }
    if (player.waypoint_set) {
        targets[count] = player.waypoint;
        target_beacons[count++] = NONE;
    }
    if (const s_pda_marker_group *group = pda_beacon_group()) {
        for (long i = 0; i < group->count && count < NUMBEROF(targets); ++i) {
            const s_pda_marker &marker = group->markers[i];
            if (marker.type != 0 || (unsigned short)marker.index >= global_scenario->cutscene_flags.count())
                continue;
            targets[count] = global_scenario->cutscene_flags[marker.index].position;
            target_beacons[count++] = marker.index;
        }
    } else if (global_scenario && (unsigned long)player.selected_beacon < (unsigned long)global_scenario->cutscene_flags.count()) {
        targets[count] = global_scenario->cutscene_flags[player.selected_beacon].position;
        target_beacons[count++] = player.selected_beacon;
    }
    if (count == 0)
        return false;
    // Find whichever target is closest to the current camera center; if already near it, advance to the next target.
    long closest = 0;
    float best_d2 = FLT_MAX;
    for (long i = 0; i < count; ++i) {
        const float dx = targets[i].x - player.camera.center.x;
        const float dy = targets[i].y - player.camera.center.y;
        const float d2 = dx * dx + dy * dy;
        if (d2 < best_d2) {
            best_d2 = d2;
            closest = i;
        }
    }
    const long pick = (best_d2 <= 4.0f && count > 1) ? (closest + 1) % count : closest;
    if (target_beacons[pick] != NONE)
        player.selected_beacon = target_beacons[pick];
    return pda_focus_camera_on(player, targets[pick]);
}

static const float k_pda_minimum_near_clip = 0.0078125f; // ODST 0x827bc730

static float pda_near_plane(const object_datum *unit, float eye_height)
{
    const object_datum *object = unit;
    while (object && object->parent_object_index != NONE)
        object = (const object_datum *)object_try_and_get_and_verify_type(object->parent_object_index, ~0u);
    if (!object)
        return k_pda_minimum_near_clip;
    const long bsp = object->location.cluster_reference.bsp_index;
    const s_tag_block &bsps = global_scenario->structure_bsps;
    if (bsp < 0 || bsp >= bsps.count || !bsps.address)
        return k_pda_minimum_near_clip;
    const scenario_structure_bsp_reference &reference = ((const scenario_structure_bsp_reference *)bsps.address)[bsp];
    if (reference.structure_design.index == NONE)
        return k_pda_minimum_near_clip;
    const s_structure_design *design = TAG_TRY_AND_GET('sddt', s_structure_design, reference.structure_design.index);
    // ODST 0x82545074 converts the design's PDA plane from meters, then 0x825a1fb8 derives the near distance.
    if (design && fabsf(design->pda_z_plane_minimum) < FLT_MAX)
        return MAX(eye_height - design->pda_z_plane_minimum * 0.328084f, k_pda_minimum_near_clip);
    return k_pda_minimum_near_clip;
}

static bool pda_sample_map(const s_pda_definition &map, long bitmap_index, const real_point3d &position, float &value)
{
    const float width = map.maximum.x - map.minimum.x;
    const float height = map.maximum.y - map.minimum.y;
    if (bitmap_index == NONE || width <= 0.0001f || height <= 0.0001f)
        return false;
    const bitmap_group *bitmap = TAG_TRY_AND_GET('bitm', bitmap_group, bitmap_index);
    if (!bitmap || bitmap->bitmaps.count == 0)
        return false;
    // ODST 0x825a22b8 samples world-bounds UVs with Y inverted and clamp=true; callers
    // (0x825a1764, 0x825a2538, 0x825a2c5c, 0x825a347c) read offset +0 (color.alpha) from A8 maps.
    const real_point2d uv = { (position.x - map.minimum.x) / width, 1.0f - (position.y - map.minimum.y) / height };
    real_argb_color color;
    bitmap_group_2d_get_real_pixel(&color, bitmap_index, 0, &uv, 0, 0, true);
    value = color.alpha;
    return true;
}

static float pda_evaluate_curve(const s_tag_block &curve, float zoom, float fallback)
{
    if (curve.count > 0 && curve.address)
        return ((const c_function_definition *)curve.address)->evaluate_scalar(zoom, 0.0f);
    return fallback;
}

static void pda_camera_pose(const s_pda_definition &map, const s_pda_camera_state &state, float zoom,
    real_point3d &eye, real_vector3d &forward, real_vector3d &up)
{
    real_vector3d eye_offset, focal_offset;
    for (long axis = 0; axis < 3; ++axis) {
        eye_offset.n[axis] = map.minimum_camera_offset.n[axis] +
            zoom * (map.maximum_camera_offset.n[axis] - map.minimum_camera_offset.n[axis]);
        focal_offset.n[axis] = map.minimum_focal_offset.n[axis] +
            zoom * (map.maximum_focal_offset.n[axis] - map.minimum_focal_offset.n[axis]);
    }
    // ODST 0x825a28e8 inverse-rotates both interpolated offsets, then translates by the cursor and terrain height.
    real_matrix3x3 rotation;
    const float yaw = PIN(state.rotation.yaw, map.minimum_rotation.yaw, map.maximum_rotation.yaw);
    const float pitch = PIN(state.rotation.pitch, map.minimum_rotation.pitch, map.maximum_rotation.pitch);
    matrix3x3_rotation_from_angles(&rotation, yaw, pitch, 0.0f);
    matrix3x3_inverse_transform_vector(&rotation, &eye_offset, &eye_offset);
    matrix3x3_inverse_transform_vector(&rotation, &focal_offset, &focal_offset);
    float height = 0.0f;
    if (pda_sample_map(map, map.height_map.index, state.center, height))
        height = map.min_height + height * (map.max_height - map.min_height);

    eye = { state.center.x + eye_offset.i, state.center.y + eye_offset.j, state.center.z + eye_offset.k + height };
    forward = { focal_offset.i - eye_offset.i, focal_offset.j - eye_offset.j, focal_offset.k - eye_offset.k };
    if (normalize3d(&forward) <= 0.0001f)
        forward = { -1.0f, 0.0f, 0.0f };
    up = { 0.0f, 0.0f, 1.0f };
    if (forward.i == 0.0f && forward.j == 0.0f) {
        const real_vector3d north = { 0.0f, 1.0f, 0.0f };
        matrix3x3_inverse_transform_vector(&rotation, &north, &up);
    } else {
        generate_up_vector3d(&forward, &up);
    }
}

static bool pda_is_map_widget(c_gui_model_widget &widget)
{
    const long name = widget.get_name();
    return name != 0 &&
        (name == pda_string_id_from_name("chief", 0x5f8c) || name == pda_string_id_from_name("pda_model", 0x607a)) &&
        pda_panel_of_screen(widget.get_parent_screen()) == 0;
}

static c_gui_model_widget *pda_get_map_widget(c_gui_screen_widget &screen)
{
    c_gui_model_widget *widget = screen.get_child_model_widget(pda_string_id_from_name("chief", 0x5f8c));
    return widget ? widget : screen.get_child_model_widget(pda_string_id_from_name("pda_model", 0x607a));
}

static long pda_beacon_under_cursor(c_gui_screen_widget &screen, const s_pda_player_state &player)
{
    const s_pda_marker_group *group = pda_beacon_group();
    const s_pda_definition *map = pda_get_map(pda_map_index());
    if (!group || !group->count || !map || !player.camera.initialized || player.camera.definition != pda_map_index())
        return NONE;
    c_gui_model_widget *widget = pda_get_map_widget(screen);
    if (!widget || !widget->m_definition.globals)
        return NONE;
    const s_model_widget_globals &settings = widget->m_definition.globals->globals;
    const float zoom = pda_evaluate_curve(settings.zoom_function, player.camera.zoom, player.camera.zoom);
    real_point3d eye;
    real_vector3d forward, up;
    pda_camera_pose(*map, player.camera, zoom, eye, forward, up);
    real_rectangle2d bounds;
    widget->get_authored_bounds(&bounds);
    const float height = bounds.y1 - bounds.y0;
    if (height <= 0.0f)
        return NONE;
    const s_user_interface_shared_globals *ui = user_interface_shared_tag_globals_try_and_get();
    float scale = tanf(settings.field_of_view * 0.008726646f) / height;
    if (ui && ui->pda_waypoint_scale_function.size)
        scale *= ((const c_function_definition *)&ui->pda_waypoint_scale_function)->evaluate_scalar(zoom, 0.0f);
    // 0x82545190..0x82545288 compares projected distance against half the scaled marker height.
    c_gui_widget *beacon_group = screen.get_child_widget(_gui_group_widget, pda_string_id(0x1053a));
    long hit = NONE;
    for (long i = 0; i < group->count && i < 8; ++i) {
        const s_pda_marker &marker = group->markers[i];
        if (marker.type || (unsigned short)marker.index >= global_scenario->cutscene_flags.count())
            continue;
        const long icon_name = pda_numbered_widget_id("beacon_waypoint", false, i, 0x5fb1);
        c_gui_bitmap_widget *icon = beacon_group ? beacon_group->get_child_bitmap_widget(icon_name) : nullptr;
        if (!icon)
            icon = screen.get_child_bitmap_widget(icon_name);
        if (!icon)
            continue;
        const real_point3d &flag = global_scenario->cutscene_flags[marker.index].position;
        real_vector3d delta = { flag.x - eye.x, flag.y - eye.y, flag.z - eye.z };
        const float depth = dot_product3d(&delta, &forward);
        if (depth <= 0.0f)
            continue;
        for (long axis = 0; axis < 3; ++axis)
            delta.n[axis] -= depth * forward.n[axis];
        icon->get_authored_bounds(&bounds);
        const float radius = depth * scale * (bounds.y1 - bounds.y0) * 0.5f;
        if (dot_product3d(&delta, &delta) <= radius * radius)
            hit = marker.index;
    }
    return hit;
}

static void pda_update_camera(c_window_manager &manager, e_window_index window, unsigned long milliseconds)
{
    if (!g_odst_map_state || !g_pda_player_globals || !player_mapping_globals)
        return;
    c_gui_screen_widget *screen = manager.get_topmost_screen(window);
    if (!screen || screen->transitioning_out() || pda_panel_of_screen(screen) != 0)
        return;
    c_gui_model_widget *widget = pda_get_map_widget(*screen);
    if (!widget || !widget->m_definition.globals)
        return;
    const long player_index = player_mapping_globals->player_indices[window];
    s_pda_player_state *player = pda_get_player(player_index);
    const long map_index = pda_map_index();
    const s_pda_definition *map = pda_get_map(map_index);
    if (!player || !map)
        return;
    s_pda_camera_state &camera = player->camera;
    if (!camera.initialized || camera.definition != map_index) {
        camera = {};
        camera.initialized = true;
        camera.definition = map_index;
        camera.last_update = milliseconds;
        camera.zoom = PIN(map->initial_zoom, 0.0f, 1.0f);
        camera.rotation = map->initial_rotation;
        camera.center.xy = map->initial_position;
        // ODST 0x82544be0 centers the map on the player when the screen opens.
        s_pda_world_pose pose;
        if (map->movement_speed > 0.0f && pda_unit_world_pose(window, pose))
            camera.center.xy = pose.origin.xy;
        for (long axis = 0; axis < 3; ++axis)
            camera.center.n[axis] = PIN(camera.center.n[axis], map->minimum.n[axis], map->maximum.n[axis]);
        return;
    }
    const float elapsed = MIN(milliseconds - camera.last_update, 50u) * 0.001f;
    camera.last_update = milliseconds;
    if (elapsed <= 0.0f)
        return;
    const e_controller_index controller = screen->get_driving_controller();
    if ((unsigned long)controller >= 4 || manager.get_responding_screen(controller, NULL) != screen ||
        !(g_pda_player_globals->users[(unsigned short)player_index].input_mask & 32)) {
        camera.pan_velocity = {};
        camera.zoom_velocity = 0.0f;
        return;
    }
    const gamepad_state *input = input_get_gamepad_state((short)controller);
    const gamepad_state centered = {};
    const point2d *sticks = input ? input->sticks : centered.sticks;
    constexpr float stick_scale = 1.0f / 32767.0f;
    float pan_x = sticks[0].x * stick_scale;
    float pan_y = sticks[0].y * stick_scale;
    float zoom_axis = -sticks[1].y * stick_scale;
#if defined(HALO3_64BIT)
    // The PC UI layout supplies WASD/arrows as D-pad and Page Up/Down as triggers.
    if (controller == _controller0 && port_input_last_source_is_kbm()) {
        const auto &buttons = input_abstraction_globals.input_states[controller].buttons;
        pan_x = PIN(pan_x + (buttons[5].get_down_frames() != 0) - (buttons[4].get_down_frames() != 0), -1.0f, 1.0f);
        pan_y = PIN(pan_y + (buttons[2].get_down_frames() != 0) - (buttons[3].get_down_frames() != 0), -1.0f, 1.0f);
        zoom_axis = PIN(zoom_axis + (buttons[0].get_down_frames() != 0) - (buttons[1].get_down_frames() != 0), -1.0f, 1.0f);
    }
#endif

    const s_model_widget_globals &settings = widget->m_definition.globals->globals;
    const float zoom = pda_evaluate_curve(settings.zoom_function, camera.zoom, camera.zoom);
    real_point3d eye;
    real_vector3d forward, up, left;
    pda_camera_pose(*map, camera, zoom, eye, forward, up);
    real_vector3d_build_axes_from_vectors(&forward, &up, &forward, &left, &up);

    // 0x825a1308 and 0x825a1918 use signed stick input, the camera axes and authored speeds.
    // Integrate the original per-frame rates on the host's UI clock and ease raw stick velocity.
    const float step = elapsed * 60.0f;
    const float response = 1.0f - expf(-elapsed / 0.08f);
    float movement = map->movement_speed;
    if (const s_model_widget_camera *widget_camera = widget->get_current_model_element())
        movement *= pda_evaluate_curve(widget_camera->movement_scale, camera.zoom, 1.0f);
    float movement_sample;
    if (pda_sample_map(*map, map->movement_map.index, camera.center, movement_sample))
        movement *= movement_sample;
    for (long axis = 0; axis < 2; ++axis) {
        const float target = (up.n[axis] * pan_y - left.n[axis] * pan_x) * movement;
        camera.pan_velocity.n[axis] += (target - camera.pan_velocity.n[axis]) * response;
    }
    real_point3d candidate = camera.center;
    for (long axis = 0; axis < 2; ++axis)
        candidate.n[axis] = PIN(candidate.n[axis] + camera.pan_velocity.n[axis] * step, map->minimum.n[axis], map->maximum.n[axis]);
    float allowed;
    if (!pda_sample_map(*map, map->movement_map.index, candidate, allowed) || allowed > 0.0f) {
        camera.moved |= candidate.x != camera.center.x || candidate.y != camera.center.y;
        camera.center = candidate;
    }

    // The PDA input path (0x825a135c) supplies pan and zoom, leaving both orbit inputs zero.
    const float zoom_input = zoom_axis * map->zoom_speed;
    camera.zoom_velocity += (zoom_input - camera.zoom_velocity) * response;
    camera.zoom = PIN(camera.zoom + camera.zoom_velocity * step, 0.0f, 1.0f);

}

bool pda_assemble_map(c_gui_model_widget &widget, s_gui_model_widget_render_data &model)
{
    if (!g_odst_map_state || !player_mapping_globals || !pda_is_map_widget(widget))
        return false;
    const long controller = model.local_controller_index;
    if ((unsigned long)controller >= 4 || !widget.m_definition.globals)
        return false;
    const long user = player_get_user_from_controller((e_controller_index)controller);
    if ((unsigned long)user >= 4)
        return false;
    const long player_index = player_mapping_globals->player_indices[user];
    if ((unsigned short)player_index >= 4)
        return false;
    const s_pda_player_state &player = g_odst_map_state->players[(unsigned short)player_index];
    const long map_index = pda_map_index();
    const s_pda_definition *map = pda_get_map(map_index);
    const s_pda_camera_state &camera = player.camera;
    if (!map || player.player_index != player_index || !camera.initialized || camera.definition != map_index)
        return false;
    const s_model_widget_globals &settings = widget.m_definition.globals->globals;
    const float zoom = pda_evaluate_curve(settings.zoom_function, camera.zoom, camera.zoom);
    pda_camera_pose(*map, camera, zoom, model.camera_position, model.camera_forward, model.camera_up);
    model.field_of_view = settings.field_of_view * 0.017453292f;
    model.pda_definition_index = map_index;
    model.pda_alpha = widget.get_animated_state()->color.alpha;
    model.render_pda_map = true;
    return true;
}

struct s_pda_projection
{
    rectangle2d bounds;
    rectangle2d viewport;
    float matrix[4][4];

    bool contains(const real_point3d &point) const
    {
        return point.x >= bounds.x0 && point.x < bounds.x1 && point.y >= bounds.y0 && point.y < bounds.y1;
    }

    bool project(const real_point3d &position, real_point3d &out, bool clip_to_window = true) const
    {
        float clip[4];
        for (long i = 0; i < 4; ++i)
            clip[i] = matrix[i][0] * position.x + matrix[i][1] * position.y + matrix[i][2] * position.z + matrix[i][3];
        if (clip[3] <= 0.0f || clip[2] < 0.0f || clip[2] > clip[3])
            return false;
        out.x = viewport.x0 + (viewport.x1 - viewport.x0) * (0.5f + 0.5f * clip[0] / clip[3]);
        out.y = viewport.y0 + (viewport.y1 - viewport.y0) * (0.5f - 0.5f * clip[1] / clip[3]);
        out.z = 0.0f;
        return !clip_to_window || contains(out);
    }

    void dot(const real_point3d &where, short size, unsigned long color) const
    {
        real_point3d screen;
        if (project(where, screen)) {
            rectangle2d rect = {
                MAX(bounds.y0, (short)(screen.y - size)), MAX(bounds.x0, (short)(screen.x - size)),
                MIN(bounds.y1, (short)(screen.y + size)), MIN(bounds.x1, (short)(screen.x + size))
            };
            draw_quad(&rect, color);
        }
    }

};

static bool pda_build_map_view(const s_gui_model_widget_render_data &model, const rectangle2d &window,
    const object_datum *unit, s_pda_projection &view, render_camera &camera, render_projection &projection)
{
    view.viewport = { 0, 0, (short)c_rasterizer::render_globals.height, (short)c_rasterizer::render_globals.width };
    view.bounds = {
        MAX(window.y0, view.viewport.y0), MAX(window.x0, view.viewport.x0),
        MIN(window.y1, view.viewport.y1), MIN(window.x1, view.viewport.x1)
    };
    const float width = view.viewport.x1 - view.viewport.x0, height = view.viewport.y1 - view.viewport.y0;
    const float window_width = view.bounds.x1 - view.bounds.x0, window_height = view.bounds.y1 - view.bounds.y0;
    if (window_width <= 0.0f || window_height <= 0.0f || width <= 0.0f || height <= 0.0f)
        return false;

    // The authored pda_model widget covers the player's full viewport. Map its clip coordinates
    // into the full depth/stencil texture so the HUD-camera shader samples the right split-screen region.
    camera = {};
    camera.position = model.camera_position;
    camera.forward = model.camera_forward;
    camera.up = model.camera_up;
    camera.vertical_field_of_view = model.field_of_view;
    camera.field_of_view_scale = 1.0f;
    camera.window_pixel_bounds = view.bounds;
    camera.window_title_safe_pixel_bounds = view.bounds;
    camera.fullscreen_pixel_bounds = camera.display_pixel_bounds = view.viewport;
    camera.near_clip = pda_near_plane(unit, camera.position.z);
    camera.far_clip = 10240.0f; // ODST 0x8215271c loads 0x827bc730/34.
    real_rectangle2d frustum;
    render_camera_build_viewport_frustum_bounds(&camera, &frustum);
    render_camera_build_projection(&camera, &frustum, &projection, 0.0f);
    const float scale_x = window_width / width, scale_y = window_height / height;
    const float bias_x = (2.0f * (view.bounds.x0 - view.viewport.x0) + window_width) / width - 1.0f;
    const float bias_y = 1.0f - (2.0f * (view.bounds.y0 - view.viewport.y0) + window_height) / height;
    for (long row = 0; row < 4; ++row) {
        float *p = projection.projection_matrix[row];
        p[0] = p[0] * scale_x + p[3] * bias_x;
        p[1] = p[1] * scale_y + p[3] * bias_y;
    }
    combine_projection_and_view_matrix(&projection.world_to_view, projection.projection_matrix, &view.matrix[0][0]);
    return true;
}

static const real_point3d *pda_marker_position(const s_pda_marker &marker)
{
    if (marker.type == 0) {
        if ((unsigned short)marker.index < global_scenario->cutscene_flags.count())
            return &global_scenario->cutscene_flags[marker.index].position;
    } else if (g_object_name_list && (unsigned short)marker.index < 2048 &&
        (unsigned short)marker.index < global_scenario->object_names.count) {
        const long index = scenario_object_name_get_object_index(marker.index);
        static s_pda_world_pose pose; // (the menus are drawn on one thread)
        if (pda_object_world_pose(index, pose))
            return &pose.origin;
    }
    return nullptr;
}

static void pda_update_marker_animation(c_gui_bitmap_widget *icon, e_animation_state state)
{
    if (!icon)
        return;
    const unsigned __int64 states = (1ui64 << _animation_state_custom0) | (1ui64 << _animation_state_custom1);
    if (state != k_number_of_animation_states && icon->is_animation_active(state))
        return;
    icon->get_animated_state()->animation_state_flags &= ~states;
    if (state != k_number_of_animation_states && icon->get_widget_animation_definition(state))
        icon->start_animation_at_time(state, 0xffffffffu, true);
}

static void pda_place_nav_icon(c_gui_bitmap_widget *icon, const s_pda_projection &view, const rectangle2d &window,
    const real_point3d *position, const real_vector3d *heading, float scale, float offscreen_tolerance = -1.0f)
{
    if (!icon)
        return;
    real_point3d target;
    const bool projected = position && view.project(*position, target, false);
    const bool offscreen = projected && !view.contains(target);
    const bool edge_icon = offscreen_tolerance >= 0.0f;
    const bool visible = projected && offscreen == edge_icon;
    icon->set_visible(visible);
    if (!visible)
        return;

    s_animation_transform *transform = icon->get_animated_state();
    transform->scale.i *= scale;
    transform->scale.j *= scale;
    float angle = 0.0f;
    if (edge_icon) {
        const float half_width = (view.bounds.x1 - view.bounds.x0) * 0.5f;
        const float half_height = (view.bounds.y1 - view.bounds.y0) * 0.5f;
        const float center_x = view.bounds.x0 + half_width;
        const float center_y = view.bounds.y0 + half_height;
        const float x = target.x - center_x;
        const float y = target.y - center_y;
        real_rectangle2d bounds;
        icon->get_current_bounds(&bounds);
        const float inset_x = MIN(half_width * 0.5f, (bounds.x1 - bounds.x0) * 0.5f);
        const float inset_y = MIN(half_height * 0.5f, (bounds.y1 - bounds.y0) * 0.5f);
        const float extent = MAX(fabsf(x) / (half_width - inset_x), fabsf(y) / (half_height - inset_y));
        target.x = center_x + x / extent;
        target.y = center_y + y / extent;
        const float delta_x = target.x - center_x - x;
        const float delta_y = target.y - center_y - y;
        if (delta_x * delta_x + delta_y * delta_y <= offscreen_tolerance * offscreen_tolerance) {
            icon->set_visible(false);
            return;
        }
        angle = atan2f(x, -y);
    } else if (heading) {
        const real_point3d ahead = { position->x + heading->i, position->y + heading->j, position->z };
        real_point3d tip;
        if (view.project(ahead, tip, false))
            angle = atan2f(tip.x - target.x, target.y - tip.y);
    }
    if (edge_icon || heading) {
        transform->rotation_angle = angle;
        transform->rotation_sine = sinf(angle);
        transform->rotation_cosine = cosf(angle);
    }

    gui_real_rectangle2d quad;
    icon->get_unprojected_bounds(&quad, true, true, true);
    real_point3d center = { (quad.points[0].x + quad.points[3].x) * 0.5f,
        (quad.points[0].y + quad.points[3].y) * 0.5f, transform->position.z };
    real_point3d basis = { center.x + 1.0f, center.y, center.z };
    gui_real_rectangle2d::transform_real_point3d(&center, &window);
    gui_real_rectangle2d::transform_real_point3d(&basis, &window);
    const float pixels_per_unit = basis.x - center.x;
    if (fabsf(pixels_per_unit) > 0.0001f) {
        transform->position.x += (target.x - window.x0 - center.x) / pixels_per_unit;
        transform->position.y += (target.y - window.y0 - center.y) / pixels_per_unit;
    }
}

static void pda_update_nav_markers(c_gui_screen_widget &screen, e_window_index window_index, const rectangle2d &window)
{
    c_gui_model_widget *widget = pda_get_map_widget(screen);
    s_gui_model_widget_render_data model = {};
    if (!widget || !pda_assemble_map(*widget, model) || !global_scenario)
        return;
    const object_datum *unit = pda_get_unit(window_index);
    s_pda_projection view;
    render_camera camera;
    render_projection projection;
    if (!pda_build_map_view(model, window, unit, view, camera, projection))
        return;

    const long player_index = player_mapping_globals->player_indices[window_index];
    const s_pda_player_state &player = g_odst_map_state->players[(unsigned short)player_index];
    const auto *ui = user_interface_shared_tag_globals_try_and_get();
    float scale = 1.0f;
    if (ui && ui->pda_waypoint_scale_function.size) {
        const auto &settings = widget->m_definition.globals->globals;
        const float zoom = pda_evaluate_curve(settings.zoom_function, player.camera.zoom, player.camera.zoom);
        scale = ((const c_function_definition *)&ui->pda_waypoint_scale_function)->evaluate_scalar(zoom, 0.0f);
    }
    const float offscreen_tolerance = ui ? MAX(ui->player_offscreen_marker_tolerance, 0.0f) *
        interface_get_authoring_to_target_dimensions_scaling().i : 0.0f;
    s_pda_world_pose pose;
    const bool posed = pda_unit_world_pose(window_index, pose);
    const real_point3d *position = posed ? &pose.origin : nullptr;
    pda_place_nav_icon(screen.get_child_bitmap_widget(pda_string_id(0x10535)), view, window,
        position, posed ? &pose.forward : nullptr, scale);
    pda_place_nav_icon(screen.get_child_bitmap_widget(pda_string_id(0x10542)), view, window,
        position, nullptr, 1.0f, offscreen_tolerance);
    pda_place_nav_icon(screen.get_child_bitmap_widget(pda_string_id(0x10543)), view, window,
        player.waypoint_set ? &player.waypoint : nullptr, nullptr, 1.0f, offscreen_tolerance);

    long participants[4] = { player_index, NONE, NONE, NONE };
    long participant_count = 1;
    c_player_in_game_iterator iterator;
    iterator.begin();
    while (participant_count < NUMBEROF(participants) && iterator.next()) {
        if (iterator.get_index() != player_index)
            participants[participant_count++] = iterator.get_index();
    }

    for (long slot = 0; slot < NUMBEROF(participants); ++slot) {
        const long participant = participants[slot];
        const s_pda_player_state *state = pda_get_player(participant);
        auto *waypoint = screen.get_child_bitmap_widget(pda_string_id(0x10536 + slot));
        pda_update_marker_animation(waypoint,
            state && state->waypoint_set ? _animation_state_custom0 : k_number_of_animation_states);
        pda_place_nav_icon(waypoint, view, window, state && state->waypoint_set ? &state->waypoint : nullptr,
            nullptr, scale);
        if (slot > 0) {
            const auto *datum = participant == -1 ? nullptr : static_cast<const player_datum *>(datum_try_and_get(player_data, participant));
            s_pda_world_pose avatar;
            const bool avatar_posed = datum && pda_object_world_pose(datum->unit_index, avatar);
            pda_place_nav_icon(screen.get_child_bitmap_widget(pda_string_id(0x1053a + slot)), view, window,
                avatar_posed ? &avatar.origin : nullptr, avatar_posed ? &avatar.forward : nullptr, scale);
        }
    }

    static const struct {
        unsigned long group;
        const char *group_name;
        const char *icon_prefix;
        bool two_digits;
        unsigned long first_icon;
        long count;
    } marker_widgets[] = {
        { 0x1053a, nullptr, "beacon_waypoint", false, 0x5fb1, 8 }, // Beacons.
        { 0x1053f, nullptr, "enemy_ai_waypoint", false, 0x5fb9, 8 }, // Enemy AI.
        { 0x1053e, nullptr, "friendly_ai_waypoint", false, 0x5fc1, 8 }, // Friendly AI.
        { 0x5fc9, "arg_waypoints", "arg_waypoint", true, 0x5fca, 31 }, // ARG.
        { 0x10540, nullptr, "arg_waypoint", true, 0x5fca, 31 }, // Campaign markers use the same icon names in their own group.
    };
    for (const auto &widgets : marker_widgets) {
        const long name = widgets.group_name ? pda_string_id_from_name(widgets.group_name, widgets.group)
                                             : pda_string_id(widgets.group);
        c_gui_widget *group = screen.get_child_widget(_gui_group_widget, name);
        if (!group)
            continue;
        const s_pda_marker_group *markers = nullptr;
        if (player.nav_enabled)
            for (const s_pda_marker_group &candidate : g_odst_map_state->groups)
                if (candidate.name == name)
                    markers = &candidate;
        for (long i = 0; i < widgets.count; ++i) {
            const s_pda_marker *marker = markers && i < markers->count ? &markers->markers[i] : nullptr;
            auto *icon = group->get_child_bitmap_widget(
                pda_numbered_widget_id(widgets.icon_prefix, widgets.two_digits, i, widgets.first_icon));
            if (widgets.group == 0x1053a) {
                bool targeted = false;
                if (marker && marker->type == 0)
                    for (long slot = 0; slot < participant_count; ++slot)
                        if (const auto *state = pda_get_player(participants[slot]))
                            targeted |= state->beacon_waypoint_set && state->beacon_waypoint == marker->index;
                pda_update_marker_animation(icon, !targeted ? k_number_of_animation_states :
                    icon && icon->m_unknown ? _animation_state_custom1 : _animation_state_custom0);
            }
            pda_place_nav_icon(icon, view, window, marker ? pda_marker_position(*marker) : nullptr, nullptr, scale);
        }
    }
}

void pda_draw_map(const s_gui_model_widget_render_data &model, const rectangle2d &window)
{
    if (!g_odst_map_state || !player_mapping_globals || !game_time_globals ||
        (unsigned long)model.local_controller_index >= 4)
        return;
    const long user = player_get_user_from_controller(model.local_controller_index);
    if ((unsigned long)user >= 4)
        return;
    const long player_index = player_mapping_globals->player_indices[user];
    if ((unsigned short)player_index >= 4)
        return;
    const s_pda_player_state &player = g_odst_map_state->players[(unsigned short)player_index];
    const s_pda_definition *map = pda_get_map(model.pda_definition_index);
    if (!map || player.player_index != player_index || model.pda_alpha <= 0.0f)
        return;
    s_pda_projection view;
    render_camera camera;
    render_projection projection;
    const object_datum *unit = pda_get_unit(user);
    if (!pda_build_map_view(model, window, unit, view, camera, projection))
        return;
    // ODST 0x825a2120..0x825a2190 scales the HUD-camera palette when the design moves the near plane.
    const float near_offset = camera.near_clip - k_pda_minimum_near_clip;
    const float intensity = fabsf(near_offset) < 0.0001f ? model.pda_alpha : model.pda_alpha / (near_offset * near_offset);
    render_pda_city(*map, camera, projection, view.viewport, view.bounds, intensity);

    const s_rasterizer_last_rectangles rectangles = g_rasterizer_last_rectangles;
    c_rasterizer::set_scissor_rect(&view.bounds);
    const long now = game_time_get();
    for (long i = 0; i < NUMBEROF(player.footprints); ++i)
        if (player.footprints[i].expires > now)
            view.dot(player.footprints[i].position, 1, 0xffb0d2be);
    c_rasterizer::set_scissor_rect(&rectangles.scissor);
}

struct s_arg_recording { long name; s_tag_reference sound, timing; };
static_assert(sizeof(s_arg_recording) == 0x24, "ODST 0x8255bcdc");

struct s_pda_arg_keyframe
{
    long language;
    float start_seconds;
};

struct s_pda_arg_widget_timing
{
    long name;
    c_typed_tag_block<s_pda_arg_keyframe> keyframes;
};

struct s_pda_arg_timing
{
    c_typed_tag_block<s_pda_arg_widget_timing> images;
    c_typed_tag_block<s_pda_arg_widget_timing> subtitles;
};
static_assert(sizeof(s_pda_arg_timing) == 0x18 && sizeof(s_pda_arg_widget_timing) == 0x10 &&
    sizeof(s_pda_arg_keyframe) == 8, "ODST fwtg at 0x8255ab48");

static const s_game_progression_definition *pda_progression()
{
    if (!game_globals || !global_game_globals || global_game_globals->game_progression_globals.index == -1)
        return nullptr;
    return TAG_TRY_AND_GET('gpdt', s_game_progression_definition, global_game_globals->game_progression_globals.index);
}

static long pda_recording_count()
{
    const s_user_interface_shared_globals *ui = user_interface_shared_tag_globals_try_and_get();
    const s_game_progression_definition *progression = pda_progression();
    if (!ui || !ui->arg.address || !progression || !progression->integers.address)
        return 0;
    const s_tag_block &integers = progression->integers;
    // h100 f_arg_accessed stores the unlocked prefix of the recording list in this progression integer.
    const long *names = (const long *)integers.address;
    for (long i = 0; i < integers.count && i < NUMBEROF(game_globals->campaign_progression); ++i)
        if (names[i] == pda_string_id(0x10548)) {
            return PIN((long)game_globals->campaign_progression[i], 0L, ui->arg.count);
        }
    return 0;
}

static const s_arg_recording *pda_find_recording(long name)
{
    const auto *ui = user_interface_shared_tag_globals_try_and_get();
    if (!ui || !ui->arg.address)
        return nullptr;
    const auto *records = (const s_arg_recording *)ui->arg.address;
    for (long i = 0; i < ui->arg.count; ++i)
        if (records[i].name == name)
            return &records[i];
    return nullptr;
}

static bool pda_recording_listened(long name, bool mark_listened)
{
    const s_game_progression_definition *progression = pda_progression();
    if (!progression || !progression->booleans.address)
        return false;
    const auto *names = (const long *)progression->booleans.address;
    for (long i = 0; i < progression->booleans.count; ++i) {
        if (names[i] != name)
            continue;
        const long word = progression->integers.count + (i >> 5);
        if ((unsigned long)word >= NUMBEROF(game_globals->campaign_progression))
            return false;
        const unsigned long bit = 1UL << (i & 31);
        if (mark_listened)
            game_globals->campaign_progression[word] |= bit;
        return (game_globals->campaign_progression[word] & bit) != 0;
    }
    return false;
}

static void pda_draw_text(const rectangle2d &bounds, const wchar_t *text, e_font_id font)
{
    c_rasterizer_draw_string draw;
    c_font_cache cache;
    draw.set_font(font);
    draw.set_bounds(&bounds);
    draw.c_draw_string::draw(&cache, text);
}

static void odst_render_campaign_window(c_window_manager *, e_window_index window, const rectangle2d &bounds)
{
    if (!g_odst_map_state || !global_scenario || !game_time_globals || !game_globals ||
        !game_globals->map_active || !player_mapping_globals || game_globals->options.game_mode != 1)
        return;
    long index = player_mapping_globals->player_indices[window];
    if ((unsigned short)index >= 4)
        return;
    const s_pda_player_state &player = g_odst_map_state->players[(unsigned short)index];
    if (player.player_index != index)
        return;
    if (game_globals->options.survival_mode_enabled && g_odst_map_state->bonus_timer_visible) {
        long rate = game_time_globals->ticks_per_second;
        if (!rate) return;
        long seconds = (g_odst_map_state->bonus_timer + rate - 1) / rate;
        wchar_t text[96];
        usnzprintf(text, NUMBEROF(text), L"%ld:%02ld   %ld / %ld", seconds/60, seconds%60,
            g_odst_map_state->bonus_score, g_odst_map_state->bonus_target);
        rectangle2d region = bounds;
        region.y0 += (bounds.y1-bounds.y0)/8;
        region.x0 += (bounds.x1-bounds.x0)/2;
        pda_draw_text(region, text, _hud_number_font);
    }
}

static bool pda_open_panel(long player_index, long panel)
{
    long user = player_get_first_output_user(player_index);
    if ((unsigned long)user >= 4)
        return false;
    long controller = player_mapping_globals->player_input_controller_mapping[(unsigned short)player_index];
    if ((unsigned long)controller >= 4)
        return false;
    e_window_index window = (e_window_index)user;
    long name = pda_screen_name(panel, player_mapping_globals->local_player_count > 1);
    if (c_window_manager::locate_screen_definition_tag_by_name(name) == NONE)
        return false;
    c_gui_screen_widget *existing = g_window_manager.get_screen_by_name(window, name);
    if ((!existing || existing->transitioning_out()) && !c_window_manager::is_screen_queued_to_be_loaded(name, window)) {
        c_load_screen_message *message = UI_MALLOC_NEW c_load_screen_message(name, (e_controller_index)controller,
            window, _string_id_top_most);
        if (!message)
            return false;
        user_interface_messaging_post(message);
    }
    s_pda_window_state &state = g_pda_windows[user];
    state.player_index = player_index;
    state.panel = panel;
    state.active = true;
    return true;
}

bool user_interface_pda_is_active(e_window_index window)
{
    return (unsigned long)window < NUMBEROF(g_pda_windows) && g_pda_windows[window].active;
}

bool pda_screen_is_open(long player_index)
{
    const unsigned short slot = (unsigned short)player_index;
    return g_odst_map_state && slot < NUMBEROF(g_odst_map_state->players) &&
        g_odst_map_state->players[slot].player_index == player_index && g_odst_map_state->players[slot].active;
}

void user_interface_pda_close(e_window_index window)
{
    if (!user_interface_pda_is_active(window))
        return;
    const long player_index = g_pda_windows[window].player_index;
    pda_clear_active_window(window);
    for (c_gui_screen_widget *screen = g_window_manager.get_topmost_screen(window); screen;
        screen = g_window_manager.get_screen_below(window, screen)) {
        if (pda_panel_of_screen(screen) != -1 && !screen->transitioning_out())
            screen->transition_out_with_transition_type(0, _screen_transition_normal);
    }
#if !defined(_XBOX) || defined(__clang__)
    if (player_mapping_globals && player_index != NONE) {
        const long controller = player_mapping_globals->player_input_controller_mapping[(unsigned short)player_index];
        if ((unsigned long)controller < 4)
            input_abstraction_latch_controller_buttons(controller);
    }
#endif
    user_interface_play_sound(_ui_sound_b_button, -1);
}

static bool pda_can_open(long user, const s_pda_player_state &player)
{
    if (user == -1 || !game_globals || !player.enabled || cinematic_in_progress() || game_time_is_paused())
        return false;
    const auto *datum = static_cast<const player_datum *>(datum_try_and_get(player_data, player.player_index));
    // ODST 0x82549de0 reads the script permission at player_datum +0x53c.
    // This port's pda_enable script command stores it in s_pda_player_state::enabled.
    return datum && (datum->unit_index != -1 || game_globals->initializing || game_globals->options.survival_mode_enabled);
}

static bool pda_open(long player_index, bool restore_last_tab)
{
    s_pda_player_state *player = pda_get_player(player_index);
    if (!player || !player_mapping_globals)
        return false;
    const long user = player_get_first_output_user(player_index);
    if ((unsigned long)user >= NUMBEROF(g_pda_windows) || !pda_can_open(user, *player))
        return false;
    s_pda_window_state &state = g_pda_windows[user];
    if (state.active && state.player_index == player_index)
        return true;
    if (!restore_last_tab && !player->nav_enabled && !player->audio_enabled && !player->objectives_enabled)
        player->nav_enabled = true;
    const bool available[] = { player->nav_enabled, player->audio_enabled, player->objectives_enabled };
    long panel = restore_last_tab && state.player_index == player_index ? state.panel : 0;
    if (!available[panel]) {
        for (panel = 0; panel < NUMBEROF(available) && !available[panel]; ++panel) {}
        if (panel == NUMBEROF(available))
            return false;
    }
    if (!pda_open_panel(player_index, panel))
        return false;
    player->camera.initialized = false;
    player->active = true;
    user_interface_play_sound(_ui_sound_back_button, -1);
    return true;
}

void user_interface_pda_open(e_controller_index controller, bool restore_last_tab)
{
    if ((unsigned long)controller >= k_number_of_controllers || !player_mapping_globals)
        return;
    const long user = player_get_user_from_controller(controller);
    if ((unsigned long)user < NUMBEROF(g_pda_windows))
        pda_open(player_mapping_globals->player_indices[user], restore_last_tab);
}

bool pda_set_screen(long player_index, bool open)
{
    if (open)
        return pda_open(player_index, false);
    bool closed = false;
    for (long window = 0; window < NUMBEROF(g_pda_windows); ++window) {
        if (g_pda_windows[window].player_index == player_index && g_pda_windows[window].active) {
            user_interface_pda_close((e_window_index)window);
            closed = true;
        }
    }
    return closed;
}

static void pda_update_lifecycle(e_window_index window)
{
    if (!user_interface_pda_is_active(window))
        return;
    s_pda_window_state &state = g_pda_windows[window];
    const s_pda_player_state *player = pda_get_player(state.player_index);
    if (!player || !g_pda_player_globals || !player_mapping_globals || player_get_first_output_user(state.player_index) != window ||
        !pda_can_open(window, *player)) {
        user_interface_pda_close(window);
        return;
    }
    if (state.back_pressed_at != -1) {
        const long controller = player_mapping_globals->player_input_controller_mapping[(unsigned short)state.player_index];
        constexpr long k_back_button = 7; // s_game_input_state::buttons, as in event_manager_update.
        if ((unsigned long)controller >= k_number_of_controllers ||
            !input_abstraction_globals.input_states[controller].buttons[k_back_button].get_down_frames()) {
            const auto *ui = user_interface_shared_tag_globals_try_and_get();
            const long held_ticks = game_time_get() - state.back_pressed_at;
            state.back_pressed_at = -1;
            const unsigned char mask = g_pda_player_globals->users[(unsigned short)state.player_index].input_mask;
            if ((mask & 2) && held_ticks > (ui ? (long)ui->pda_brief_open_threshold : 15))
                user_interface_pda_close(window);
        }
    }
}

struct s_pda_arg_playback
{
    long sound = -1;
    long recording = -1;
    e_window_index window = _window_none;
    long start_tick = 0;
    long pause_tick = -1;
    float duration = 0.0f;
    bool play_all = false;
};

static s_pda_arg_playback g_pda_arg;

static const sound_datum *pda_arg_sound_datum()
{
    return g_sound_data && g_pda_arg.sound != -1 ?
        static_cast<const sound_datum *>(datum_try_and_get(g_sound_data, g_pda_arg.sound)) : nullptr;
}

bool pda_arg_sound_is_playing()
{
    if (pda_arg_sound_datum())
        return true;
    g_pda_arg.sound = -1;
    return false;
}

void pda_stop_arg_sound()
{
    if (const sound_datum *sound = pda_arg_sound_datum()) {
        if (g_pda_arg.pause_tick != -1 && sound->channel_index != -1)
            channel_restore_from_pause(sound->channel_index);
        sound_stop_impulse(g_pda_arg.sound);
    }
    g_pda_arg = {};
}

static void pda_stop_arg_sound_for_window(e_window_index window, bool allow_autoplay)
{
    if (g_pda_arg.window == window && !(allow_autoplay && g_pda_arg.play_all))
        pda_stop_arg_sound();
}

static bool pda_start_arg_sound(long name, e_window_index window, bool play_all)
{
    pda_stop_arg_sound();
    const s_arg_recording *record = pda_find_recording(name);
    if (!record || record->sound.group_tag != 'snd!' || record->sound.index == -1)
        return false;
    const auto *definition =
        TAG_TRY_AND_GET('snd!', s_cache_file_sound_definition, record->sound.index);
    if (!definition)
        return false;
    const long sound = unspatialized_impulse_sound_new(record->sound.index, 1.0f);
    if (sound == -1)
        return false;
    g_pda_arg.sound = sound;
    g_pda_arg.recording = name;
    g_pda_arg.window = window;
    g_pda_arg.start_tick = game_time_get();
    g_pda_arg.duration = definition->maximum_play_time * 0.001f;
    g_pda_arg.play_all = play_all;
    pda_recording_listened(name, true);
    return true;
}

void pda_play_arg_sound(long name)
{
    pda_start_arg_sound(name, _window_none, false);
}

void channel_pause(short channel_index);

static void pda_toggle_arg_pause()
{
    const sound_datum *sound = pda_arg_sound_datum();
    if (!sound || sound->channel_index == -1)
        return;
    const short channel = sound->channel_index;
    const long tick = game_time_get();
    if (g_pda_arg.pause_tick != -1) {
        channel_restore_from_pause(channel);
        g_pda_arg.start_tick += tick - g_pda_arg.pause_tick;
        g_pda_arg.pause_tick = -1;
    } else {
        channel_pause(channel);
        if (g_sound_channels[channel].paused)
            g_pda_arg.pause_tick = tick;
    }
}

static void pda_prepare_comm(c_gui_screen_widget &screen)
{
    c_gui_list_widget *list = screen.get_child_list_widget(pda_string_id(0x10127));
    if (!list || !list->get_data())
        return;
    const long count = PIN(pda_recording_count(), 0L, 32L);
    const unsigned long unlocked = count == 32 ? 0xffffffffUL : (1UL << count) - 1;
    pda_filter_rows(*list, unlocked);
}

static long pda_get_recording_column(c_gui_list_widget &list, long handle, unsigned int column)
{
    long name;
    c_gui_data *data = list.get_data();
    return data && handle != -1 && data->get_string_id_value(handle, pda_string_id(column), &name) ? name : -1;
}

static void pda_handle_comm_play(c_gui_screen_widget &screen, e_window_index window, bool play_all)
{
    c_gui_list_widget *list = screen.get_child_list_widget(pda_string_id(0x10127));
    if (!list)
        return;
    const long name = pda_get_recording_column(*list, list->get_focused_element_handle(), 0x10549);
    if (name == -1)
        return;
    if (!play_all && g_pda_arg.window == window && pda_arg_sound_is_playing() && g_pda_arg.recording == name)
        pda_toggle_arg_pause();
    else
        pda_start_arg_sound(name, window, play_all);
}

static void pda_focus_current_recording(c_gui_list_widget &list)
{
    if (c_gui_data *data = list.get_data()) {
        for (long handle = data->get_first_element_handle(); handle != NONE; handle = data->get_next_element_handle(handle)) {
            if (pda_get_recording_column(list, handle, 0x10549) == g_pda_arg.recording) {
                list.set_focused_element_handle(handle, true);
                return;
            }
        }
    }
}

// ODST 0x8255be18 advances by game time even when the Intel page is closed.
static void pda_update_arg_playback(c_window_manager &manager)
{
    if (g_pda_arg.recording == NONE || g_pda_arg.pause_tick != NONE || !game_time_globals)
        return;
    const long elapsed = game_time_get() - g_pda_arg.start_tick;
    if (elapsed <= game_seconds_to_ticks_round(g_pda_arg.duration))
        return;

    const long recording = g_pda_arg.recording;
    const e_window_index window = g_pda_arg.window;
    const bool play_all = g_pda_arg.play_all;
    pda_stop_arg_sound();
    if (!play_all)
        return;

    const auto *ui = user_interface_shared_tag_globals_try_and_get();
    const long count = pda_recording_count();
    if (!ui || !ui->arg.address)
        return;
    const auto *records = static_cast<const s_arg_recording *>(ui->arg.address);
    for (long i = 0; i + 1 < count; ++i) {
        if (records[i].name == recording) {
            if (pda_start_arg_sound(records[i + 1].name, window, true)) {
                c_gui_screen_widget *screen = window == _window_none ? nullptr : manager.get_topmost_screen(window);
                if (pda_panel_of_screen(screen) == 1 && !screen->transitioning_out())
                    if (auto *list = screen->get_child_list_widget(pda_string_id(0x10127)))
                        pda_focus_current_recording(*list);
            }
            break;
        }
    }
}

static long pda_arg_timed_widget(const c_typed_tag_block<s_pda_arg_widget_timing> &track, float elapsed)
{
    const long language = get_current_language();
    long name = -1;
    float latest = -1.0f;
    for (long i = 0; track.begin() && i < track.count(); ++i) {
        const auto &widget = track[i];
        const s_pda_arg_keyframe *keyframe = nullptr;
        for (long j = 0; widget.keyframes.begin() && j < widget.keyframes.count(); ++j) {
            const auto &entry = widget.keyframes[j];
            if (entry.language == language || (entry.language == 0 && !keyframe))
                keyframe = &entry;
        }
        if (keyframe && keyframe->start_seconds <= elapsed && keyframe->start_seconds >= latest) {
            name = widget.name;
            latest = keyframe->start_seconds;
        }
    }
    return name;
}

static void pda_update_comm(c_gui_screen_widget &screen, e_window_index window)
{
    c_gui_list_widget *list = screen.get_child_list_widget(pda_string_id(0x10127));
    const bool playing = g_pda_arg.window == window && pda_arg_sound_is_playing();
    long group = list ? pda_get_recording_column(*list, list->get_focused_element_handle(), 0x10012) : -1;
    long subtitle = -1;
    float elapsed = 0.0f;
    if (playing) {
        const long tick = g_pda_arg.pause_tick == -1 ? game_time_get() : g_pda_arg.pause_tick;
        elapsed = (float)MAX(0L, tick - g_pda_arg.start_tick) / MAX(1, game_time_globals->ticks_per_second);
        group = g_pda_arg.recording;
        const s_arg_recording *record = pda_find_recording(group);
        if (record && record->timing.index != -1) {
            const auto *timing = TAG_TRY_AND_GET('fwtg', s_pda_arg_timing, record->timing.index);
            if (timing) {
                const long image = pda_arg_timed_widget(timing->images, elapsed);
                if (image != -1)
                    group = image;
                subtitle = pda_arg_timed_widget(timing->subtitles, elapsed);
            }
        }
    }
    if (group != -1) {
#if defined(HALO3_64BIT)
        // ODST 0x8255af30 uses custom transitions for the timed playback groups.
        if (playing)
            screen.set_display_group(c_gui_screen_widget::_display_group_type_group, group,
                _animation_state_custom_display_group_out, _animation_state_custom_display_group_in);
        else
#endif
            gui_screen_widget_set_display_group(&screen, c_gui_screen_widget::_display_group_type_group, group);
    }

    if (c_gui_text_widget *timer = screen.get_child_text_widget(pda_string_id(0x10562))) {
        timer->set_visible(playing);
        if (playing) {
            const long seconds = (long)elapsed;
            wchar_t text[24];
            usnzprintf(text, NUMBEROF(text), L"%ld:%02ld", seconds / 60, seconds % 60);
            timer->set_text(text);
        }
    }
    if (c_gui_text_widget *text = screen.get_child_text_widget(pda_string_id(0x1054a))) {
        text->set_visible(subtitle != -1);
        if (subtitle != -1)
            text->set_text_from_string_id(&screen, subtitle);
    }
    screen.set_child_visible(_gui_bitmap_widget, pda_string_id(0x10563), playing);
    screen.set_child_visible(_gui_bitmap_widget, pda_string_id(0x10561), playing);
}

static void pda_update_comm_render_state(c_gui_screen_widget &screen, e_window_index window)
{
    if (g_pda_arg.window == window && g_pda_arg.sound != -1 && g_pda_arg.duration > 0.0f) {
        if (c_gui_bitmap_widget *fill = screen.get_child_bitmap_widget(pda_string_id(0x10561))) {
            const long tick = g_pda_arg.pause_tick == -1 ? game_time_get() : g_pda_arg.pause_tick;
            const float elapsed = (float)(tick - g_pda_arg.start_tick) / MAX(1, game_time_globals->ticks_per_second);
            const float progress = PIN(elapsed / g_pda_arg.duration, 0.0f, 1.0f);
            auto *transform = fill->get_animated_state();
            transform->rotation_origin.x = 0.0f;
            transform->scale.i *= progress;
        }
    }

    const auto *ui = user_interface_shared_tag_globals_try_and_get();
    c_gui_list_widget *list = screen.get_child_list_widget(pda_string_id(0x10127));
    if (ui && list) {
        for (c_gui_widget *row = list->get_children(); row; row = row->get_next()) {
            if (row->get_type() != _gui_list_item_widget || !row->get_visible())
                continue;
            const long name = pda_get_recording_column(*list, row->get_element_handle(), 0x10549);
            if (name != -1)
                if (c_gui_text_widget *label = row->get_child_text_widget(0))
                    label->modulate_tint_color(pda_recording_listened(name, false) ? &ui->pda_played_color : &ui->pda_unplayed_color);
        }
    }
}

enum e_pda_waypoint_event
{
    _pda_clear_waypoint = 3,
    _pda_set_beacon_waypoint = 4,
    _pda_set_position_waypoint = 5
};

struct s_pda_waypoint_event
{
    e_pda_waypoint_event type;
    long player_index;
    long beacon;
    real_point3d position;
};

// The PC player-control globals lack ODST's event queue. Dispatch the same
// solo NAV actions on the next UI update without extending the checkpoint.
static s_pda_waypoint_event g_pda_waypoint_events[15];
static long g_pda_waypoint_event_count;

void pda_clear_waypoint_events()
{
    g_pda_waypoint_event_count = 0;
}

static bool pda_queue_waypoint_event(const s_pda_waypoint_event &event)
{
    if (game_is_cooperative() || g_pda_waypoint_event_count == NUMBEROF(g_pda_waypoint_events))
        return false;
    g_pda_waypoint_events[g_pda_waypoint_event_count++] = event;
    return true;
}

static void pda_dispatch_waypoint_events()
{
    for (long i = 0; i < g_pda_waypoint_event_count; ++i) {
        if (game_is_cooperative())
            break;
        const auto &event = g_pda_waypoint_events[i];
        auto *player = pda_get_player(event.player_index);
        if (!player)
            continue;
        switch (event.type) {
        case _pda_clear_waypoint:
            player->waypoint_set = false;
            break;
        case _pda_set_beacon_waypoint:
            player->beacon_waypoint = (short)event.beacon;
            player->beacon_waypoint_set = true;
            player->selected_beacon = event.beacon;
            player->waypoint_set = false;
            break;
        case _pda_set_position_waypoint:
            player->waypoint = event.position;
            player->waypoint_set = true;
            player->beacon_waypoint_set = false;
            break;
        }
    }
    pda_clear_waypoint_events();
}

static void pda_commit_waypoint(c_gui_screen_widget &screen, const s_pda_player_state &player, long user)
{
    if (game_is_cooperative())
        return;

    const long beacon = pda_beacon_under_cursor(screen, player);
    s_pda_waypoint_event event = { _pda_set_beacon_waypoint, player.player_index, beacon, {} };
    if (beacon != NONE) {
        if (player.beacon_waypoint_set && player.beacon_waypoint == beacon)
            return;
    } else {
        const s_pda_definition *map = pda_get_map(pda_map_index());
        if (!map || !player.nav_enabled || !player.camera.initialized || player.camera.definition != pda_map_index())
            return;
        event.type = _pda_set_position_waypoint;
        event.position = player.camera.center;
        float height;
        s_pda_world_pose pose;
        if (pda_sample_map(*map, map->height_map.index, event.position, height))
            event.position.z = map->min_height + height * (map->max_height - map->min_height);
        else if (pda_unit_world_pose(user, pose))
            event.position.z = pose.origin.z;
        if (player.waypoint_set && fabsf(event.position.x - player.waypoint.x) < 0.5f &&
            fabsf(event.position.y - player.waypoint.y) < 0.5f &&
            fabsf(event.position.z - player.waypoint.z) < 0.5f)
            return;
    }
    if (pda_queue_waypoint_event(event))
        user_interface_play_named_sound(pda_string_id(0x10552), screen.m_core_definition.sound_override_index);
}

static bool pda_handle_event(const s_event_record &event, c_gui_screen_widget *screen)
{
    if (!global_scenario || !g_odst_map_state || !g_pda_player_globals || !player_mapping_globals || !game_globals ||
        game_globals->options.game_mode != 1 ||
        game_globals->options.survival_mode_enabled ||
        (global_scenario->scenario_pda.index == NONE && !global_scenario->pda_definitions.count))
        return false;
    if ((unsigned long)event.controller >= 4)
        return false;
    long user = player_get_user_from_controller(event.controller);
    if ((unsigned long)user >= 4)
        return false;
    long player_index = player_mapping_globals->player_indices[user];
    s_pda_player_state *p = pda_get_player(player_index);
    if (!p)
        return false;
    long panel = pda_panel_of_screen(screen);
    const auto window = (e_window_index)user;
    const unsigned char mask = g_pda_player_globals->users[(unsigned short)player_index].input_mask;
    if (event.component == _controller_component_button_back && event.type == _event_type_button_press) {
        if (user_interface_pda_is_active(window)) {
            if (mask & 2)
                user_interface_pda_close(window);
            return true;
        }
        if (!screen && pda_open(player_index, true)) {
            g_pda_windows[user].back_pressed_at = game_time_get();
            return true;
        }
    }
    if (panel == NONE)
        return false;
    if (event.type != 13) {
        bool dpad = event.component >= 8 && event.component <= 11 && event.type <= 4;
#if defined(HALO3_64BIT)
        if (panel == 0 && (event.type == _event_type_tab_up || event.type == _event_type_tab_down)) {
            const bool wheel_zoom = event.component == _controller_component_right_stick_up ||
                event.component == _controller_component_right_stick_down;
            bool kbm_scroll = wheel_zoom;
            if (!kbm_scroll && dpad && event.controller == _controller0 && port_input_last_source_is_kbm()) {
                const bool up = event.type == _event_type_tab_up;
                const auto &buttons = input_abstraction_globals.input_states[event.controller].buttons;
                // Fallback when mouse-wheel scroll arrives on D-pad without a held D-pad key.
                kbm_scroll = !buttons[up ? 2 : 3].get_down_frames();
            }
            if (kbm_scroll) {
                if (!(mask & 32))
                    return true;
                const bool up = event.type == _event_type_tab_up;
                if (const s_pda_definition *map = pda_get_map(pda_map_index()))
                    p->camera.zoom_velocity += up ? map->zoom_speed : -map->zoom_speed;
                players_latch_pda_zoom(player_index, up);
                return true;
            }
        }
#endif
        if (!(mask & (dpad ? 16 : 32)))
            return true;
        if (panel == 0 && event.type >= 1 && event.type <= 4) {
#if defined(HALO3_64BIT)
            // On KBM, WASD and arrow keys both emit D-pad and drive free-panning in pda_update_camera;
            // don't hijack them to snap/cycle beacons (use Y to cycle focus on KBM, D-pad on gamepad).
            const bool kbm_pan = dpad && event.controller == _controller0 && port_input_last_source_is_kbm();
#else
            const bool kbm_pan = false;
#endif
            if (dpad && !kbm_pan) {
                const long previous = p->selected_beacon;
                pda_next_beacon(*p, event.type == 1 || event.type == 2);
                const bool moved = pda_focus_selected_beacon(*p);
                if (p->selected_beacon != -1 && (p->selected_beacon != previous || moved))
                    user_interface_play_named_sound(pda_string_id(0x10554), screen->m_core_definition.sound_override_index);
            }
            return true;
        }
        if (panel == 0 && event.type >= 5 && event.type <= 12)
            return true;
        return false;
    }
    switch (event.component) {
    case 0:
        if (!(mask & 1)) return true;
        if (panel == 0) {
            pda_commit_waypoint(*screen, *p, user);
            return true;
        }
        if (panel == 1) {
            pda_handle_comm_play(*screen, window, false);
            return true;
        }
        return false;
    case 1:
        if (mask & 2) {
            user_interface_pda_close(window);
            // B also melees: the press that closed the map waits to be let go before the game sees it
            input_abstraction_latch_held_buttons(event.controller);
        }
        return true;
    case 2:
        if (panel == 0 && p->waypoint_set && (mask & 4) &&
            pda_queue_waypoint_event({ _pda_clear_waypoint, player_index, NONE, {} })) {
            user_interface_play_named_sound(pda_string_id(0x10553), screen->m_core_definition.sound_override_index);
        }
        if (panel == 1 && (mask & 4))
            pda_stop_arg_sound_for_window(window);
        return true;
    case 3:
        if (panel == 0 && (mask & 8)) {
            if (pda_cycle_camera_focus(*p, user))
                user_interface_play_named_sound(pda_string_id(0x10554), screen->m_core_definition.sound_override_index);
        }
        if (panel == 1 && (mask & 8))
            pda_handle_comm_play(*screen, window, true);
        return true;
    case 4:
    case 5: {
        // The h100 tutorial switches between the enabled pages with the bumpers.
        const bool available[] = { p->nav_enabled, p->audio_enabled, p->objectives_enabled };
        const bool right = event.component == 4;
        for (long offset = 1; offset < NUMBEROF(available); ++offset) {
            const long next = (panel + (right ? offset : 3 - offset)) % 3;
            if (available[next] && pda_open_panel(player_index, next)) {
                user_interface_play_sound(right ? _ui_sound_right_bumper : _ui_sound_left_bumper, -1);
                break;
            }
        }
        return true;
    }
    }
    return false;
}

// @address 0x47ec30 ?handle_global_controller_event@c_window_manager@@QAAXPAUs_event_record@@@Z
void c_window_manager::handle_global_controller_event(s_event_record *event)
{
    c_window_manager *screen_stacks = this;
    if (g_user_interface_globals.exit_start_time != -1 || screen_stacks->m_fade_held)
        return;
    e_window_index window_index;
    c_gui_screen_widget *screen = g_window_manager.get_responding_screen(event->controller, &window_index);
    s_event_record list_event;
    if (pda_panel_of_screen(screen) == 1 &&
        event->type >= _event_type_alt_tab_up && event->type <= _event_type_alt_tab_right) {
        list_event = *event;
        list_event.type -= _event_type_alt_tab_up - _event_type_tab_up;
        event = &list_event;
    }
    if (pda_handle_event(*event, screen))
        return;
    long screen_name = screen ? screen->m_name : -1;
    c_controller_interface *controller = &g_controller_globals.controllers[event->controller];
    window_manager_update_last_input_time();
    if (simulation_starting_up() && window_game_is_ui_shell() && g_user_interface_networking_globals.start_pending)
    {
        if (event->type == 13 && event->component == 1)
        {
            window_manager_accept_sign_in_dialog(event->controller);
            user_interface_leave_squad(1);
        }
        return;
    }
    bool respond = controller->in_use() && !window_manager_player_slot_in_state(controller->user_index, 2);
    respond |= screen && screen->get_driving_controller() == event->controller;
    respond |= screen && screen->get_driving_controller() == k_any_controller
        && window_manager_screen_accepts_any_controller(screen->m_name);
    respond |= g_user_interface_networking_globals.error != -1 || g_user_interface_networking_globals.dialog != -1;
    respond |= screen && screen->m_name == _main_menu_string_main_menu && (event->type == 1 || event->type == 3);
    if (respond && !window_manager_bink_blocks_rendering())
    {
        void *storage = user_interface_malloc_tracked(sizeof(c_controller_input_message), 0, 0);
        c_controller_input_message *message = storage
            ? new (storage) c_controller_input_message(screen_name, event->controller, window_index, (e_event_type)event->type,
                  (e_controller_component)event->component, event->value)
            : 0;
        if (message)
            user_interface_messaging_post(message);
        return;
    }
    if (event->type == 13 && (event->component == 0 || event->component == 12))
    {
        long user_index = controller_get_or_allocate_user_index(controller);
        window_manager_play_input_sound(-1, event->type, event->component);
        long in_game = 0;
        e_network_join_refuse_reason reason = user_interface_squad_is_joinable();
        long slot_index = 0;
        do
        {
            if (g_network_session_interface_local_users[slot_index].state >= 3)
                in_game = 1;
            slot_index++;
        } while (slot_index < 4);
        if (!in_game)
        {
            if (reason != _network_join_refuse_reason_none)
            {
                network_session_set_player_failure_reason(user_index, reason);
                return;
            }
            if (g_network_session_interface_local_users[user_index].state != 1)
                g_network_session_interface_local_users[user_index].state = 12;
        }
    }
}


// @address 0x4e710 ??_7c_gui_screen_codeless_widget@@6B@

static __forceinline long window_manager_transition_in_animation_state(long transition_type)
{
    long animation_state = -1;
    switch (transition_type) {
    case 0: animation_state = -1; break;
    case 1: animation_state = 7; break;
    case 2: animation_state = 9; break;
    case 4: animation_state = 11; break;
    case 3: animation_state = 10; break;
    case 5: animation_state = 32; break;
    case 6: animation_state = 34; break;
    }
    return animation_state;
}

static __forceinline c_gui_screen_widget *window_manager_allocate_codeless_screen(long screen_name)
{
    c_gui_screen_widget *screen = 0;
    if (c_window_manager::locate_screen_definition_tag_by_name(screen_name) != NONE)
        screen = UI_MALLOC_NEW c_gui_screen_codeless_widget(screen_name);
    return screen;
}

// @address 0x47f6d8 ?load_screen@c_window_manager@@AAAPAVc_gui_screen_widget@@W4e_controller_index@@_NPBVc_load_screen_message@@W4e_window_index@@@Z
c_gui_screen_widget *c_window_manager::load_screen(
    e_controller_index controller_index, bool unused, const c_load_screen_message *message, e_window_index window_index)
{
    c_window_manager *window_manager = &g_window_manager;
    s_font_cache_thread_state font_state;
    c_window_manager *screen_stacks = window_manager;
    c_gui_screen_widget *screen = 0;
    bool success;
    {
        font_state.active = 0;
        if (g_font_cache_globals == 0) {
            internal_critical_section_enter(37);
            font_state.active = 1;
            g_font_cache_globals = &g_internal_font_cache_globals;
        }
        success = screen_stacks->m_active_screens && simulation_starting_up();
        font_cache_unlock(&font_state);
    }
    const long pda_panel = pda_panel_of_name(message->get_screen_name());
    if (success && pda_panel != -1)
        success = user_interface_pda_is_active(window_index) && g_pda_windows[window_index].panel == pda_panel;
    if (success) {
        {
            font_cache_lock(&font_state);
            long found_count = 0;
            for (long screen_position = screenCount(screen_stacks, window_index) - 1; screen_position >= 0; screen_position--) {
                c_gui_screen_widget *existing_screen = screen_stacks->m_screens[window_index][screen_position];
                if (pda_panel == -1 && existing_screen->m_name == message->get_screen_name()) {
                    if (found_count == 0) {
                        if (!existing_screen->transitioning_out())
                            screen_stacks->m_screens[window_index][screen_position]->transition_out_with_transition_type(0, message->get_transition_type());
                    }
                    else {
                        window_manager->dispose_screen(existing_screen);
                    }
                    found_count++;
                }
            }
            font_cache_unlock(&font_state);
        }
        {
            font_state.active = 0;
            if (g_font_cache_globals == 0) {
                internal_critical_section_enter(37);
                font_state.active = 1;
                g_font_cache_globals = &g_internal_font_cache_globals;
            }
            success = screenCount(screen_stacks, window_index) < 10;
            font_cache_unlock(&font_state);
        }
        if (success) {
            long screen_name = message->get_screen_name();
#if !defined(_XBOX) || defined(__clang__)
            if (port_settings_is_pane(screen_name))
                screen = port_allocate_settings_pane(screen_name);
            else
#endif
            if (named_screen_defined_in_code(screen_name))
                screen = window_manager->allocate_named_screen(screen_name);
            else
                screen = window_manager_allocate_codeless_screen(screen_name);
            long animation_state = NONE;
            if (screen) {
                // ODST 0x82549938 disposes the other PDA pages at a tab switch.
                if (pda_panel != -1) {
                    for (long i = screenCount(screen_stacks, window_index) - 1; i >= 0; --i) {
                        c_gui_screen_widget *previous = screen_stacks->m_screens[window_index][i];
                        const long previous_panel = pda_panel_of_screen(previous);
                        if (previous_panel != -1) {
                            if (previous_panel == 1)
                                pda_stop_arg_sound_for_window(window_index, true);
                            dispose_screen(previous);
                        }
                    }
                }
                long screen_index = datum_new(screen_stacks->m_active_screens);
                // match: 0x47f6d8: value range assumption guides branch lowering
                __assume(screen_index != NONE);
                datum_get<s_screen_handle>(screen_stacks->m_active_screens, screen_index)->screen = screen;
                screen->set_screen_index(screen_index);
                animation_state = window_manager_transition_in_animation_state(message->get_transition_type());
                screen->m_name = screen_name;
                {
                    font_cache_lock(&font_state);
                    window_manager->insert_screen_after_named_screen(window_index, screen, message->get_layered_position());
                    font_cache_unlock(&font_state);
                }
                screen->m_controller_mask &= ~0xfui64;
                if ((unsigned long)controller_index >= 4)
                    screen->m_controller_mask |= 0xfui64;
                else
                    screen->m_controller_mask |= 1ui64 << controller_index;
                if (!screen->running_in_codeless_mode() || message->get_applies_even_to_codeless_screens())
                    message->apply_initial_state(screen);
                if (message->get_focus_on_load_list_name() != NONE) {
                    if (message->get_focus_on_load_column_name() == NONE)
                        screen->set_initial_focus(message->get_focus_on_load_list_name(), message->get_focus_on_load_element_handle());
                    else
                        screen->set_initial_focus_by_name(message->get_focus_on_load_list_name(), message->get_focus_on_load_column_name(),
                            message->get_focus_on_load_column_value());
                }
                screen->initialize();
                if (pda_panel_of_screen(screen) == 2)
                    screen->add_mission_objective_parsers();
                screen->post_initialize();
                pda_initialize_panel(screen);
                screen->set_responds_to_controller_events(message->get_respond_to_controller_events() &&
                    screen_name != pregame_lobby_odst_string_id(0x100c4));
                long parent_screen_index = message->get_parent_screen_index();
                if (parent_screen_index != NONE) {
                    s_screen_handle *parent_handle = static_cast<s_screen_handle *>(datum_try_and_get(screen_stacks->m_active_screens, parent_screen_index));
                    if (parent_handle)
                        gui_widget_append_child(parent_handle->screen, screen);
                }
                gui_screen_widget_reload_and_update_datasources(screen);
                if (pda_panel == 1)
                    pda_prepare_comm(*screen);
                long current_milliseconds = g_user_interface_globals.milliseconds.peek();
                screen->update(current_milliseconds);
                if (pda_panel == 1)
                    pda_update_comm(*screen, window_index);
                screen->swap_display_group_block();
            }
            if (animation_state != NONE)
                screen->start_animation_at_time((e_animation_state)animation_state, -1, true);
        }
    }
    if (!screen && pda_panel != -1 && user_interface_pda_is_active(window_index) && g_pda_windows[window_index].panel == pda_panel) {
        c_gui_screen_widget *previous = get_topmost_screen(window_index);
        const long previous_panel = previous && !previous->transitioning_out() ? pda_panel_of_screen(previous) : -1;
        if (previous_panel == -1)
            pda_clear_active_window(window_index);
        else
            g_pda_windows[window_index].panel = previous_panel;
    }
    return screen;
}

static __forceinline bool window_manager_game_time_initialized()
{
    return game_time_globals != 0 && game_time_globals->initialized != 0;
}
static __forceinline long window_manager_game_time_get()
{
    return game_time_globals->time;
}
// @address 0x8ca78 ?process_unhandled_events@c_window_manager@@AAAXK@Z
void c_window_manager::process_unhandled_events(unsigned long current_milliseconds)
{
    if (user_interface_message_queue_is_empty())
        return;
    long current_time = window_manager_game_time_initialized() ? window_manager_game_time_get() : 0;
    const c_message *message = 0;
    bool more = user_interface_messaging_get_next_message(-1, k_any_controller, k_any_window, &message);
    if (!more)
        return;
    const c_message *current = message;
    do
    {
        long type = current->get_type();
        e_controller_index controller = current->get_controller();
        bool remove = (current_time - current->get_game_time_at_creation()) > 1;
        const c_message *next = current;
        more = user_interface_messaging_get_next_message(-1, k_any_controller, k_any_window, &next);
        switch (type)
        {
        case _ui_controller_input:
        {
            bool handled = false;
            bool allow = true;
            if (game_is_scoreboard_blocked(0) != 0 && !(simulation_starting_up() && game_is_cooperative()))
                allow = false;
            if (allow)
            {
                const c_controller_input_message *input = static_cast<const c_controller_input_message *>(current);
                bool start = c_start_menu_screen_widget::handle_global_start_button_press(input);
                handled = c_sandbox_budget_summary_screen_widget::handle_global_messages(input) | start;
            }
            if (handled)
            {
                const c_controller_input_message *input = static_cast<const c_controller_input_message *>(current);
                window_manager_play_input_sound(-1, input->get_event_type(), input->get_component());
            }
            screenCount((const c_window_manager *)&g_window_manager, _console_window);
            remove = true;
            break;
        }
        case _ui_load_screen:
            g_window_manager.load_screen(controller, false, (const c_load_screen_message *)current, current->get_window());
            remove = true;
            break;
        case _message_type_dialog_result:
            remove = window_manager_handle_dialog_result_message((const c_dialog_result_message *)current);
            break;
        }
        if (remove)
        {
            user_interface_messaging_pop(current);
            current->~c_message();
            user_interface_free(current);
        }
        current = next;
    } while (more);
}
static __forceinline c_gui_location_manager *location_manager_get()
{
    return &g_lobby_location_manager;
}
static __forceinline bool window_manager_game_options_valid()
{
    game_globals_storage *globals = tls_game_globals();
    return globals && (globals->initializing || globals->map_active);
}
static __forceinline bool window_manager_session_established(const c_network_session *session)
{
    switch (session->current_local_state()) {
    case _network_session_state_none:
    case _network_session_state_peer_creating:
    case _network_session_state_peer_joining:
    case _network_session_state_peer_join_abort:
        return false;
    case _network_session_state_peer_established:
    case _network_session_state_peer_leaving:
    case _network_session_state_host_established:
    case _network_session_state_host_disband:
    case _network_session_state_host_handoff:
    case _network_session_state_host_reestablish:
    case _network_session_state_election:
        return true;
    // match: 0x8b958: the switch assumes a valid session state (0..10).
    default: __assume(0);
    }
}



// @address 0x8c492c g_user_interface_memory_pool
static __forceinline void window_manager_ui_heap_free(s_memory_pool *heap, long handle)
{
    long header_offset = handle - 16;
    s_memory_pool_block *block = header_offset ? (s_memory_pool_block *)((char *)heap + header_offset) : 0;
    long block_size = block->size;
    heap->free_size += block_size;
    if (block->previous != 0)
        ((s_memory_pool_block *)((char *)heap + block->previous))->next = block->next;
    else
        heap->first_block_handle = block->next;
    if (block->next != 0)
        ((s_memory_pool_block *)((char *)heap + block->next))->previous = block->previous;
    else
        heap->last_block_handle = block->previous;
}
static __forceinline void window_manager_memory_pool_block_free(s_memory_pool *pool, const void **pointer)
{
    long handle = (const char *)*pointer - (const char *)pool;
    window_manager_ui_heap_free(pool, handle);
}
static __forceinline s_memory_pool *window_manager_ui_memory_pool()
{
    return g_user_interface_memory_pool;
}
static __forceinline void window_manager_user_interface_free(const void *pointer)
{
    window_manager_ui_memory_lock lock;
    window_manager_memory_pool_block_free(window_manager_ui_memory_pool(), &pointer);
}
#if !defined(_XBOX) || defined(__clang__)
extern bool g_gui_widget_bounds_authored;
static void window_manager_rescale_widget_tree(c_gui_widget *widget)
{
    if (!widget)
        return;
    s_runtime_core_widget_definition *definition = widget->get_core_definition();
    if (definition)
    {
        definition->current_bounds = definition->authored_bounds;
        real_rectangle2d bounds;
        g_gui_widget_bounds_authored = true; // a bitmap widget's sprite in authored units (c_gui_widget::initialize)
        widget->get_current_bounds(&bounds);
        g_gui_widget_bounds_authored = false;
        scale_and_position_rectangle_for_display_resolution(
            widget->m_type, &bounds, (e_widget_anchoring)definition->unknown);
        definition->current_bounds = bounds;
    }
    for (c_gui_widget *child = widget->get_children(); child != 0; child = child->get_next())
    {
        if (child->m_type != _gui_screen_widget)
            window_manager_rescale_widget_tree(child);
    }
}
#endif
// @address 0x8b958 ?update@c_window_manager@@QAAXK@Z
void c_window_manager::update(unsigned long current_milliseconds)
{
    c_window_manager *screen_stacks = this;
    c_window_manager *fade_state = this;
    if (window_manager_game_options_valid())
    {
        pda_dispatch_waypoint_events();
        pda_update_arg_playback(*this);
        location_manager_get()->update();
        for (long window = 0; window < NUMBEROF(g_pda_windows); ++window)
            pda_update_lifecycle((e_window_index)window);
        for (long controller_index = 0; controller_index < 4; controller_index++)
        {
            if (get_responding_screen((e_controller_index)controller_index, 0))
                screen_stacks->m_controller_screen_counts[controller_index] = 0;
            else
                screen_stacks->m_controller_screen_counts[controller_index]++;
        }
        for (long window_index = 0; window_index < k_number_of_windows; window_index++)
        {
            for (long screen_index = 0; screen_index < screenCount(screen_stacks, (e_window_index)window_index); screen_index++)
            {
                const c_message *message = 0;
                bool more = user_interface_messaging_get_next_message(
                    screen_stacks->m_screens[window_index][screen_index]->m_name,
                    k_any_controller, (e_window_index)window_index, &message);
                while (more)
                {
                    const c_message *next_message = message;
                    more = user_interface_messaging_get_next_message(
                        screen_stacks->m_screens[window_index][screen_index]->m_name,
                        k_any_controller, (e_window_index)window_index, &next_message);
                    if (screen_stacks->m_screens[window_index][screen_index]->process_message(message))
                    {
                        user_interface_messaging_pop(message);
                        message->~c_message();
                        window_manager_user_interface_free(message);
                    }
                    message = next_message;
                }
            }
        }
        process_unhandled_events(current_milliseconds);
        for (long window_index = 0; window_index < k_number_of_windows; window_index++)
        {
            for (long screen_index = 0; screen_index < screenCount(screen_stacks, (e_window_index)window_index); screen_index++)
            {
                if (!screen_stacks->m_screens[window_index][screen_index]->transitioning_out())
                {
                    c_gui_screen_widget *screen = screen_stacks->m_screens[window_index][screen_index];
                    const long panel = pda_panel_of_screen(screen);
                    if (panel == 2)
                        pda_initialize_panel(screen);
                    screen->update_overlay_transition((e_window_index)window_index, current_milliseconds);
                    gui_screen_widget_reload_and_update_datasources(screen);
                    if (panel == 1)
                        pda_prepare_comm(*screen);
                    screen->update(current_milliseconds);
                    if (panel == 1)
                        pda_update_comm(*screen, (e_window_index)window_index);
                    screen->swap_display_group_block();
                }
            }
            if (window_index < 4) {
                pda_update_camera(*this, (e_window_index)window_index, current_milliseconds);
                c_gui_screen_widget *screen = get_topmost_screen((e_window_index)window_index);
                if (g_odst_map_state && global_scenario && player_mapping_globals && pda_panel_of_screen(screen) == 0)
                    if (s_pda_player_state *player = pda_get_player(player_mapping_globals->player_indices[window_index]))
                        pda_update_nav_lists(*screen, *player, current_milliseconds);
            }
        }
#if !defined(_XBOX) || defined(__clang__)
        static long s_last_ui_render_width = 0;
        static long s_last_ui_render_height = 0;
        const long cur_ui_w = c_rasterizer::render_globals.width;
        const long cur_ui_h = c_rasterizer::render_globals.height;
        if (cur_ui_w != s_last_ui_render_width || cur_ui_h != s_last_ui_render_height)
        {
            if (s_last_ui_render_width != 0 && s_last_ui_render_height != 0)
            {
                calculate_authoring_to_target_dimensions_scaling();
                calculate_aspect_ratio_scaling();
                for (long window_index = 0; window_index < k_number_of_windows; window_index++)
                {
                    for (long screen_index = 0; screen_index < screenCount(screen_stacks, (e_window_index)window_index); screen_index++)
                        window_manager_rescale_widget_tree(screen_stacks->m_screens[window_index][screen_index]);
                }
            }
            s_last_ui_render_width = cur_ui_w;
            s_last_ui_render_height = cur_ui_h;
        }
#endif
        for (long window_index = 0; window_index < k_number_of_windows; window_index++)
        {
            for (long screen_index = 0; screen_index < screenCount(screen_stacks, (e_window_index)window_index); screen_index++)
            {
                window_manager_render_font_cache_lock font_lock;
                screen_stacks->m_screens[window_index][screen_index]->update_animation(current_milliseconds);
                screen_stacks->m_screens[window_index][screen_index]->update_render_state(current_milliseconds);
                c_gui_screen_widget *screen = screen_stacks->m_screens[window_index][screen_index];
                if (window_index < 4) {
                    const long panel = pda_panel_of_screen(screen);
                    if (panel == 0)
                        pda_update_nav_markers(*screen, (e_window_index)window_index, screen_stacks->m_window_bounds[window_index]);
                    if (panel == 1)
                        pda_update_comm_render_state(*screen, (e_window_index)window_index);
                }
                s_window_manager_screen_render_data *render_state = window_manager_screen_get_render_state(screen);
                if (render_state)
                {
                    e_controller_index controller_index = screen->get_driving_controller();
                    render_state->current_buffer_offset = 0;
                    render_state->current_count = 0;
                    memcpy(&render_state->render_bounds, &screen_stacks->m_window_bounds[window_index], sizeof(rectangle2d));
                    if (screen->should_render(0)) {
                        const rectangle2d &viewport = screen_stacks->m_window_bounds[window_index];
                        if (window_index < _console_window && screen->m_name == _string_id_scoreboard &&
                            game_globals->options.game_mode == 1 && game_globals->options.survival_mode_enabled &&
                            players_get_active_user_count() > 1)
                            window_manager_assemble_firefight_scorecard(viewport, screen, render_state, controller_index);
                        else
                            window_manager_assemble_widget_render_data(&viewport, screen, render_state, controller_index);
                    }
                    long render_count = render_state->current_count;
                    if (render_count > 0)
                        qsort(render_state->render_list, render_count, sizeof(s_window_manager_render_list_entry), gui_widget_depth_sort_proc);
                }
            }
        }
        bool screen_disposed;
        do
        {
            screen_disposed = false;
            for (long window_index = 0; window_index < k_number_of_windows; window_index++)
            {
                for (long screen_index = 0; screen_index < screenCount(screen_stacks, (e_window_index)window_index); screen_index++)
                {
                    if (screen_stacks->m_screens[window_index][screen_index]->can_all_children_be_disposed())
                    {
                        dispose_screen(screen_stacks->m_screens[window_index][screen_index]);
                        screen_disposed = true;
                        break;
                    }
                }
            }
        } while (screen_disposed);
        window_manager_update_sound_fade(fade_state, current_milliseconds);
    }
#if defined(HALO3_64BIT)
    if (fade_state->m_fade_held && fade_state->m_fade_save_and_quit && !fade_state->m_fade_save_progress_posted)
    {
        const long screen_name = pregame_lobby_odst_string_id(0x10688);
        auto *message = UI_MALLOC_NEW c_load_in_progress_screen_message(screen_name, k_any_controller,
            _console_window, pregame_lobby_odst_string_id(0x10687), screen_name, false, true);
        if (message)
        {
            user_interface_messaging_post(message);
            fade_state->m_fade_save_progress_posted = true;
        }
    }
#endif
    if (fade_state->m_fade_held)
    {
        float fade = fade_state->m_fade;
        if (fade == 1.0f)
        {
        bool join_in_progress = false;
        c_network_session *session = 0;
        if (network_life_cycle_in_squad_session(&session) && window_manager_session_established(session))
        {
            const c_network_session_parameters *parameters = session->get_session_parameters();
            if (parameters->m_parameters.request_campaign_quit.get_allowed())
                join_in_progress = parameters->m_parameters.request_campaign_quit.get()->quit_request_type != 0;
        }
        if (!join_in_progress && !network_squad_session_get_matchmaking_tip(1, -1))
        {
            fade_state->m_fade_held = false;
#if defined(HALO3_64BIT)
            if (fade_state->m_fade_save_progress_posted)
                if (auto *progress = get_screen_by_name(_console_window, pregame_lobby_odst_string_id(0x10688)))
                    progress->transition_out_with_transition_type(0, _screen_transition_normal);
            fade_state->m_fade_save_and_quit = false;
            fade_state->m_fade_save_progress_posted = false;
#endif
        }
        }
    }
    fade_state->m_last_update_time = current_milliseconds;
}

static __forceinline unsigned long window_manager_get_ui_milliseconds()
{
    long milliseconds = g_user_interface_globals.milliseconds.peek();
    return milliseconds;
}

__forceinline c_window_manager::c_window_manager() :
    m_last_update_time(window_manager_get_ui_milliseconds()),
    m_script_thread_index(NONE),
    m_fade(0.0f),
    m_fade_in(false),
    m_fade_held(false)
#if defined(HALO3_64BIT)
    , m_fade_save_and_quit(false)
    , m_fade_save_progress_posted(false)
#endif
{
    for (long window_index = 0; window_index < k_number_of_windows; window_index++)
        m_screen_count[window_index].set(0);
    for (long controller_index = 0; controller_index < 4; controller_index++)
        m_controller_screen_counts[controller_index] = 0;
}

c_window_manager g_window_manager;


