// @address 0x761454 ?g_observer_default_field_of_view@@3MA
#include "camera/observer.h"
// interfacelibxbox/c_gui_model_widget.obj: from the records 0x4e7e60 0x4e7ef8 0x4e7f98 0x4e80b8 0x4e8138 0x4e8140 0x4e82b0 0x4e83d8
// @compiler xdk6021
// @flags /TP /O2 /Oc
#include "memory/datum_index.h"
#include "game/game_state_accessors.h"
#include "game/game.h"
#include "text/unicode.h"
#include <xtl.h>
#include "render/views/player_view_types.h"
#include "render/render.h"
#include "render/render_player_view_globals.h"
#include "rasterizer/rasterizer_dynamic_render_target_types.h"
#include "rasterizer/rasterizer_viewport_state.h"
#include "rasterizer/dx9/rasterizer_dx9_device.h"
#include "rasterizer/rasterizer_render_targets.h"
#include "camera/observer_globals_types.h"
#include "render/render_texture_camera_globals.h"
#include "interface/c_player_profile.h"
#include "interface/gui_model_widget_externs.h"
#include "game/player_color_types.h"
#include "memory/tls_globals.h"
#include "interface/controller_types.h"
#include "tag_files/tag_groups.h"
#include <string.h>
#include "game/game_globals_storage.h"
#include "shell/shell.h"
#include "game/player_types.h"
#include "game/game_types.h"
// @address 0x4e7e60 ?initialize@c_gui_model_widget@@UAAXPBUs_model_widget_block@@@Z
// @address 0x4e8138 ?get_core_definition@c_gui_model_widget@@UAAPAUs_runtime_core_widget_definition@@XZ
// @address 0x4e8140 ?add_definition_fields@c_gui_model_widget@@QAAXPBUs_model_widget_definition@@_N@Z
// @address 0x4e83d8 ?assemble_render_data@c_gui_model_widget@@UAAXPAUs_gui_widget_render_data@@PBTrectangle2d@@W4e_controller_index@@_N33@Z
// @address 0x7cff0c ?global_tag_instances@@3PBUcache_file_tag_instance@@B
#include "math/real_math.h"
#include "objects/object_header.h"
#include "objects/objects.h"
#include "objects/object_placement.h"
#include "objects/object_definitions.h"
#include "objects/model_customization.h"
#include "objects/model_customization_types.h"
#include "interface/player_model_choice.h"
#include "tag_files/string_ids.h"
#include "scenario/scenario_cutscene_flag.h"
#include "interface/user_interface_utilities.h"
#include "math/color_math.h"
#include "interface/c_gui_model_widget.h"
#include "interface/gui_model_widget_types.h"
#include "interface/user_interface_pda.h"
#include "interface/model_widget_definition.h"
#include "interface/controller_inline.h"
#include "physics/havok_monitor_storage.h"
#include "interface/gui_screens/start_menu/start_menu_pane_screen_widget.h"
#include "interface/core_widget_definition.h"
#include "math/function_definitions.h"
#include "interface/c_gui_list_widget.h"
#include "interface/c_gui_screen_widget.h"
#include "interface/c_gui_text_widget.h"
#include "interface/list_widget_definition.h"
#include "interface/user_interface_messages.h"
#include "objects/object_reference_types.h"
#include "interface/c_gui_bitmap_widget.h"
#include "interface/c_gui_group_widget.h"
#include "interface/c_gui_list_item_widget.h"
#include "interface/gui_animation_transform.h"
#include "interface/gui_widget_types.h"
#include "interface/gui_widget.h"
class c_font_cache;
struct s_widget_animation_definition;
class c_gui_button_key_widget;
class c_gui_model_widget;
struct s_group_widget_definition;
struct s_button_key_definition;
struct s_model_widget_block;
void c_gui_model_widget::initialize(const s_model_widget_block *model_widget_block)
{
    if (model_widget_block != 0)
    {
        bool require_nonzero_bounds = false;
        if (model_widget_block->model_widget_template.index != -1)
        {
            const cache_file_tag_instance *instance = &global_tag_instances[datum_index_to_absolute_index(model_widget_block->model_widget_template.index)];
            add_definition_fields((const s_model_widget_definition *)instance->definition, require_nonzero_bounds);
            require_nonzero_bounds = true;
        }
        add_definition_fields(&model_widget_block->definition, require_nonzero_bounds);
    }
    m_name = m_definition.name;
    c_gui_widget::initialize();

}

s_runtime_core_widget_definition *c_gui_model_widget::get_core_definition()
{
    return &m_definition;
}

void c_gui_model_widget::add_definition_fields(const s_model_widget_definition *model_widget_definition, bool require_nonzero_bounds)
{
    long bounds[6];
    robust_pointer_get_repaired_value(&m_parent)->get_authored_bounds((real_rectangle2d *)bounds);
    ::c_gui_widget::add_definition_fields((e_gui_widget_type)m_type, (s_core_widget_definition const *)model_widget_definition,
        (s_runtime_core_widget_definition *)&m_definition, (real_rectangle2d const *)bounds, require_nonzero_bounds);
    if (model_widget_definition->slices.count() > 0)
        m_definition.slices = model_widget_definition;
    if (model_widget_definition->elements.count() > 0)
        m_definition.cameras = model_widget_definition;
    if (model_widget_definition->globals.field_of_view > 0.0f)
        m_definition.globals = model_widget_definition;
}




#if !defined(_XBOX) || defined(__clang__)
// tmp/probe/src/interfacelibxbox/user_interface.cpp (GAME-CHANGES "High-Hz camera"): this main-loop pass's time in the
// console's 60 Hz frames; 1 up to HALO3_FPS=60.
float user_interface_pass_console_frames();
#endif

// @address 0x4e82b0 ?handle_camera_input@c_gui_model_widget@@QAA_NMM@Z
bool c_gui_model_widget::handle_camera_input(float angle_delta, float position_factor)
{
#if !defined(_XBOX) || defined(__clang__)
    // tmp/probe (GAME-CHANGES "High-Hz camera"): gui_screen_widget_spin_models_with_dpad steps the model one degree
    // (one zoom step) for each alt-stick event, and the event manager posts one every main-loop pass the right stick is
    // held: one a console frame, so 60 degrees a second. Above 60 Hz a pass is part of a console frame; it steps that
    // part, so the model turns 60 degrees a second at any frame rate and by an even step every frame. Up to 60 Hz the
    // steps are the console's.
    const float console_frames = user_interface_pass_console_frames();
    angle_delta *= console_frames;
    position_factor *= console_frames;
#endif
    const s_model_widget_camera *camera = get_current_model_element();
    if (!camera || !m_definition.globals)
        return false;
    m_zoom = MAX(0.0f, MIN(1.0f, m_zoom + position_factor * m_definition.globals->globals.zoom_speed));
    m_yaw += angle_delta * camera->rotation_speed;
    m_yaw = fmodf(m_yaw, 360.0f);
    c_gui_screen_widget *parent = get_parent_screen();
    if (parent != 0)
    {
        bool status = true;
        if (start_menu_pane_is_valid_type(parent) == 0)
            return status;
        ((c_start_menu_pane_screen_widget *)parent)->m_translation = m_zoom;
        ((c_start_menu_pane_screen_widget *)parent)->m_rotation = m_yaw;
        return status;
    }
    return true;
}

// @address 0x4e7ef8 ?post_initialize@c_gui_model_widget@@UAAXXZ
void c_gui_model_widget::post_initialize()
{
    float position = 0.0f;
    float angle = 0.0f;
    c_gui_widget::post_initialize();
    if (get_parent()->get_type() != _gui_list_item_widget)
        reset_player_appearance();
    const s_model_widget_camera *camera = get_current_model_element();
    if (camera) { position = camera->initial_zoom; angle = camera->initial_rotation.yaw * 57.29578f; }
    c_gui_screen_widget *parent = get_parent_screen();
    if (parent != 0 && start_menu_pane_is_valid_type(parent) != 0)
    {
        position = ((c_start_menu_pane_screen_widget *)parent)->m_translation;
        angle = ((c_start_menu_pane_screen_widget *)parent)->m_rotation;
    }
    m_zoom = position;
    m_yaw = angle;
    handle_camera_input(0.0f, 0.0f);
}

extern "C" {
}

#if defined(HALO3_64BIT)
c_gui_model_widget::~c_gui_model_widget()
{
    delete_authored_object();
}

void c_gui_model_widget::delete_authored_object()
{
    if (m_authored_object != NONE && tls_object_header_data() &&
        object_try_and_get_and_verify_type(m_authored_object, _object_mask_all))
    {
        ++g_havok_monitor_globals.lock_count_4c;
        object_delete(m_authored_object);
        --g_havok_monitor_globals.lock_count_4c;
    }
    m_authored_object = NONE;
}
#endif

// @address 0x4e7f98 ?reset_player_appearance@c_gui_model_widget@@QAAXXZ
void c_gui_model_widget::reset_player_appearance()
{
    c_gui_screen_widget *screen = get_parent_screen();
    if (screen != 0)
    {
#if defined(HALO3_64BIT)
        const auto *camera = get_current_model_element();
        // The spartan/elite cameras and roster portraits use the stage characters.
        const bool player_camera = m_name == k_odst_roster_model_name ||
            (camera && (camera->name == k_model_camera_masterchief || camera->name == k_model_camera_dervish));
        delete_authored_object();
        if (camera && !player_camera && camera->model.index != NONE && game_is_ui_shell() && game_is_map_active())
        {
            object_placement_data placement;
            object_placement_data_new(&placement, camera->model.index, NONE, nullptr);
            placement.flags |= 1u << 9;
            placement.position = camera->model_world_position;
            placement.model_variant_index = camera->variant;
            ++g_havok_monitor_globals.lock_count_4c;
            m_authored_object = object_new(&placement);
            if (m_authored_object != NONE)
                object_disconnect_from_physics(m_authored_object);
            --g_havok_monitor_globals.lock_count_4c;
            return;
        }
#endif
        e_controller_index controller_index = ((c_gui_widget *)screen)->get_any_responding_controller();
        if ((unsigned long)controller_index <= 3)
        {
#if defined(HALO3_64BIT)
            s_player_appearance appearance = {};
            controller_get(controller_index)->get_player_profile_interface()->get_player_appearance(&appearance);
#else
            const c_player_profile_interface *profile = controller_get(controller_index)->get_player_profile_interface();
            s_player_appearance appearance;
            memset(&appearance, 0, sizeof(appearance));
            appearance.primary_color = (signed char)profile->customization.primary_change_color;
            appearance.secondary_color = (signed char)profile->customization.secondary_change_color;
            appearance.tertiary_color = (signed char)profile->customization.tertiary_change_color;
            unsigned int model = profile->customization.player_model_choice;
            if (model >= 9)
                model = 0;
            appearance.model_choice = (signed char)model;
            appearance.emblem = profile->customization.emblem_info;
            int choice = 0;
            do {
                int index = 0;
                do {
                    appearance.selections[choice][index] = profile->get_model_customization_selection((e_player_model_choice)choice, index);
                    index++;
                } while (index < 4);
                choice++;
            } while (choice < 2);
            ustrnzcpy_inline(appearance.service_tag, profile->get_desired_service_tag(), 4);
#endif
            set_player_appearance(&appearance, -1);
        }
    }
}

extern "C" {
}

// @address 0x4e80b8 ?set_player_appearance@c_gui_model_widget@@QAAXPBUs_player_appearance@@J@Z
void c_gui_model_widget::set_player_appearance(const s_player_appearance *appearance, long appearance_index)
{
    if (memcmp(&m_player_appearance, appearance, sizeof(s_player_appearance)) != 0 || m_appearance_index != appearance_index)
    {
        memcpy(&m_player_appearance, appearance, sizeof(s_player_appearance));
        m_appearance_index = appearance_index;
        user_interface_update_main_menu_character_model(appearance, roster_seat());
    }
}


// @address 0x74b910 g_havok_monitor_globals



static __forceinline unsigned long c_gui_model_widget_get_pixel_tint(c_gui_widget *widget, real_argb_color *tint)
{
    return real_argb_color_to_pixel32(widget->get_cumulative_color_tint(tint));
}


static real_rgb_color gui_model_widget_tertiary_color(long definition_index, const s_player_appearance &appearance)
{
    long variant = _string_id_default;
    if (appearance.model_choice == spartan)
    {
        const s_multiplayer_customized_model_character *character = get_multiplayer_customized_model_character(spartan);
        if (character && character->regions.count() > 3)
        {
            const auto &bodies = character->regions[3].permutations;
            const long body = appearance.model_permutations[spartan][3];
            if (body < bodies.count() && bodies[body].overrides.count() > 0)
                variant = bodies[body].overrides[0].permutation_name;
        }
    }

    const s_object_definition *definition = TAG_TRY_AND_GET('bipd', s_object_definition, definition_index);
    if (definition && definition->change_colors.count > 2)
    {
        const s_tag_block &permutations =
            TAG_BLOCK_GET_ELEMENT(&definition->change_colors, 2, s_object_change_color_definition)->initial_permutations;
        for (long i = 0; i < permutations.count; ++i)
        {
            const auto *permutation = TAG_BLOCK_GET_ELEMENT(&permutations, i, s_object_change_color_initial_permutation);
            if (permutation->variant_name == variant)
                return permutation->color_a;
        }
    }
    const real_rgb_color white = {1.0f, 1.0f, 1.0f};
    return white;
}

static __forceinline void c_gui_model_widget_set_biped_change_colors(long object_index, e_game_team team_index, const s_player_appearance *appearance)
{
    real_rgb_color colors[4];
    network_get_player_colors(team_index, false, (const c_enum<e_player_color_index, char, -1, 32> *)&appearance->primary_color, colors);
    if (object_header_get(object_index)->object_type == 0)
        object_set_base_change_color_by_index(object_index, 0, &colors[0]);
    if (object_header_get(object_index)->object_type == 0)
        object_set_base_change_color_by_index(object_index, 1, &colors[1]);
    if (object_header_get(object_index)->object_type == 0)
    {
        const real_rgb_color tertiary = gui_model_widget_tertiary_color(object_get(object_index)->definition_index, *appearance);
        object_set_base_change_color_by_index(object_index, 2, &tertiary);
    }
}

// @rdata 0x82024fd4
static const float k_model_degrees_to_radians = 0.017453292f;
// @rdata 0x8203867c
static const float k_model_radians_to_degrees = 57.29578f;
// @rdata 0x8202490c
static const float k_model_distance_epsilon = 0.0001f;

void c_gui_model_widget::assemble_render_data(s_gui_widget_render_data *render_data, const rectangle2d *window_bounds,
    e_controller_index local_controller_index, bool apply_translation, bool apply_scale, bool apply_rotation)
{
    c_gui_widget::assemble_render_data(render_data, window_bounds, local_controller_index, apply_translation, apply_scale, apply_rotation);
    s_gui_model_widget_render_data *model = (s_gui_model_widget_render_data *)render_data;
    model->object_index = NONE;
    model->render_pda_map = false;
    if (pda_assemble_map(*this, *model))
        return;
    const s_model_widget_camera *settings = get_current_model_element();
    if (!settings || !m_definition.globals || !game_is_ui_shell())
        return;
    const long seat = roster_seat();
#if defined(HALO3_64BIT)
    const bool authored = m_authored_object != NONE && tls_object_header_data() &&
        object_try_and_get_and_verify_type(m_authored_object, _object_mask_all);
    long object = authored ? m_authored_object : user_interface_find_menu_character(&m_player_appearance, seat);
#else
    const bool authored = false;
    long object = user_interface_find_menu_character(&m_player_appearance, seat);
#endif
    if (object == NONE || !g_render_texture_camera_globals)
        return;
    long anchor = NONE;
    const scenario_cutscene_flag *placement = authored ? nullptr : user_interface_get_roster_placement(seat, &anchor);
    const real_point3d center = object_get(anchor == NONE ? object : anchor)->bounding_center;
    set_real_rectangle2d(&model->texture_bounds, 0.0f, 1.0f, 0.0f, 1.0f);
    model->render_roster_stage = placement && anchor != NONE;
    if (model->render_roster_stage && m_definition.slices)
    {
        const c_typed_tag_block<s_model_widget_camera_slice> &slices = m_definition.slices->slices;
        for (long i = 0; i < slices.count(); ++i)
            if (slices[i].name == placement->name)
            {
                model->texture_bounds = slices[i].bounds;
                break;
            }
    }
    const s_tag_block &zoom_function = m_definition.globals->globals.zoom_function;
    const float zoom = zoom_function.count ? ((const c_function_definition *)zoom_function.address)->evaluate_scalar(m_zoom, 0.0f) : m_zoom;
    const real_point3d &near_eye = settings->minimum_camera_offset, &far_eye = settings->maximum_camera_offset;
    const real_point3d &near_target = settings->minimum_focal_offset, &far_target = settings->maximum_focal_offset;
    real_point3d eye, target;
    for (long axis = 0; axis < 3; ++axis)
    {
        eye.n[axis] = center.n[axis] + near_eye.n[axis] + zoom * (far_eye.n[axis] - near_eye.n[axis]);
        target.n[axis] = center.n[axis] + near_target.n[axis] + zoom * (far_target.n[axis] - near_target.n[axis]);
    }
    vector_from_points3d(&eye, &target, &model->camera_forward);
    if (normalize3d(&model->camera_forward) <= k_model_distance_epsilon)
        return;
    model->object_index = object;
    model->player_appearance = m_player_appearance;
    model->camera_position = eye;
    model->camera_up = *global_up3d;
    const float fov = m_definition.globals->globals.field_of_view;
    model->field_of_view = fov * k_model_degrees_to_radians;
    real_argb_color tint;
    model->tint = c_gui_model_widget_get_pixel_tint(this, &tint);
    const float yaw = m_yaw * k_model_degrees_to_radians;
    real_vector3d forward = {cosf(yaw), sinf(yaw), 0.0f};
    g_havok_monitor_globals.lock_count_4c++;
    if (model->render_roster_stage)
        user_interface_reset_inactive_menu_characters(&m_player_appearance, seat);
    object_set_position_direct(object, model->render_roster_stage ? &placement->position : NULL, &forward, global_up3d, NULL, false);
    g_havok_monitor_globals.lock_count_4c--;
    if (!authored)
        c_gui_model_widget_set_biped_change_colors(object, (e_game_team)(seat == NONE ? m_appearance_index : NONE), &m_player_appearance);
}

long c_gui_model_widget::render(const s_gui_model_widget_render_data *model)
{
    c_player_view *view = c_player_view::get_current();
    if (!view) view = &c_player_view::x_global_player_views[0];
    if (model->object_index == NONE || !g_render_texture_camera_globals || !g_dynamic_render_targets)
        return NONE;
    const long dim = rasterizer_dynamic_render_target_dimension();
    s_dynamic_render_target *target = c_dynamic_render_targets::get_target_from_target_type(_render_target_type_texture_camera);
    if (!target)
    {
        if (c_dynamic_render_targets::allocate_target(_render_target_type_texture_camera, dim, dim, NONE,
            c_render_globals::get_frame_index(), "menu portrait") == NONE)
            return NONE;
        target = c_dynamic_render_targets::get_target_from_target_type(_render_target_type_texture_camera);
    }
    if (!target) return NONE;
    D3DDevice *device = c_rasterizer::get_device();
    const D3DVECTOR4 pixel_exposure = device->m_Constants.PixelShaderF[0];
    const D3DVECTOR4 vertex_exposure = device->m_Constants.VertexShaderF[232];
    D3DSURFACES surfaces;
    surfaces.pDepthStencilSurface = D3DDevice_GetDepthStencilSurface(device);
    for (long i = 0; i < 4; ++i) surfaces.pRenderTarget[i] = D3DDevice_GetRenderTarget(device, i);
    const s_rasterizer_last_rectangles rectangles = g_rasterizer_last_rectangles;
    const s_render_texture_camera_globals saved_camera = *g_render_texture_camera_globals;
    const unsigned long saved_flags = g_frame_texture_flags;
    g_frame_texture_flags &= ~2u;
    render_texture_camera_set_position_and_direction(true, &model->camera_position, &model->camera_forward, &model->camera_up,
        model->field_of_view * k_model_radians_to_degrees);
    g_render_texture_camera_globals->enabled = true;
    g_render_texture_camera_globals->dynamic_lights = false;
    g_render_texture_camera_globals->render_lights = true;
    g_render_texture_camera_globals->render_mode = 0;
    g_render_texture_camera_globals->width = dim;
    g_render_texture_camera_globals->height = dim;
    view->create_frame_textures(0);
    const bool rendered = (g_frame_texture_flags & 2u) != 0;
    g_frame_texture_flags = saved_flags;
    *g_render_texture_camera_globals = saved_camera;
    D3DDevice_SetSurfaces(device, &surfaces, 0);
    device->SetPixelShaderConstantF(0, &pixel_exposure.x, 1);
    device->SetVertexShaderConstantF(232, &vertex_exposure.x, 1);
    if (surfaces.pDepthStencilSurface) D3DResource_Release((D3DResource *)surfaces.pDepthStencilSurface);
    for (long i = 0; i < 4; ++i)
        if (surfaces.pRenderTarget[i]) D3DResource_Release((D3DResource *)surfaces.pRenderTarget[i]);
    c_rasterizer::set_viewport(rectangles.viewport, 0.0f, 1.0f);
    c_rasterizer::set_scissor_rect(&rectangles.scissor);
    g_rasterizer_last_rectangles = rectangles;
    return rendered && target->accumulation_texture.valid() ? target->accumulation_texture.get_datum_ref() : NONE;
}
