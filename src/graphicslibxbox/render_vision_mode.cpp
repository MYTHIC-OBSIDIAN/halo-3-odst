// graphicslibxbox (ODST): VISR, the vision mode (include/render/render_vision_mode.h), and the screen-effect passes
// c_player_view::render draws over the view (include/render/render_objects.h).
// ODST-only unit with no Halo 3 counterpart. Retail splits it between vision_mode.obj (0x82342c18..0x82343cb8) and a
// new render unit (0x821c8990..0x821caae0: the HUD-camera pass, then the screen shaders); the ODST addresses are noted
// per function.
// @flags /TP /O2
#include <stddef.h>
#include <string.h>
#include <math.h>
#include "render/render_vision_mode.h"
#include "cseries/cseries_wrapped.h"
#include "math/real_math.h"
#include "memory/datum_index.h"
#include "tag_files/tag_groups.h"
#include "cache/cache_file_globals.h"
#include "game/game_globals.h"
#include "game/game_allegiance.h"
#include "game/odst_arg_device.h"
#include "game/player_mapping_globals.h"
#include "game/player_mapping_types.h"
#include "interface/user_interface_pda.h"
#include "main/game_tick_time_samples.h"
#include "scenario/scenario.h"
#include "camera/director.h"
#include "objects/object_datum.h"
#include "objects/object_header_access.h"
#include "objects/object_type_access.h"
#include "objects/object_types.h"
#include "objects/objects.h"
#include "units/unit_types.h"
#include "items/weapons.h"
#include "sound/game_sound.h"
#include "sound/game_sound_types.h"
#include "bitmaps/bitmap_group_definitions.h"
#include "rasterizer/rasterizer.h"
#include "rasterizer/rasterizer_global_definitions.h"
#include "rasterizer/rasterizer_implicit_geometry_types.h"
#include "rasterizer/render_surfaces_interface.h"
#include "rasterizer/rasterizer_stencil.h"
#include "rasterizer/rasterizer_viewport_state.h"
#include "rasterizer/rasterizer_vertex_types.h"
#include "rasterizer/rasterizer_main_runtime_globals.h"
#include "rasterizer/xenon/rasterizer_xenon_d3d.h"
#include "render/render_camera_types.h"
#include "render/render_object_globals_types.h"
#include "render/render_objects_globals.h"
#include "render/object_renderer.h"
#include "render/screen_postprocess.h"
#include "render/views/player_view_types.h"
#include "render_methods/render_method_definitions.h"
#include "render_methods/render_method_submit.h"
#include "render_methods/render_method.h"
#include "render_methods/render_method_data.h"
#include "render/render.h"
#include "render/render_objects.h"
#include "rasterizer/rasterizer_states.h"
#include "cubemaps/cubemap_sample.h"
#include "game/game_time.h"
#include "game/game_time_types.h"
#include "visibility/visible_items.h"
#if defined(HALO3_64BIT)
#include "../../port/sdk/runtime/port_config.h"
#endif

extern "C" __declspec(thread) s_render_object_globals *g_render_object_globals;

namespace
{
// ODST g_vision_mode_globals (TLS +0x23c, "vision mode globals", 0xd0): one 0x34 record per user (0x82342c70). The
// TLS slot is reserved opaque in include/game/odst_tls_globals.h and no unit allocates it yet, so the port keeps the
// records here; they only time the ping and are rebuilt when a map loads, as retail's game-state reset does.
struct s_vision_mode_user_state
{
    float ping_time;                         // [0, 1) during the first ping, then [1, 2)
    s_vision_mode_ping_parameters previous;  // parameters blended from ...
    s_vision_mode_ping_parameters target;    // ... to these, over one second
    float blend;
    float elevation;                         // +0x30: retail's height fade (not ported, see the report)
};
static_assert(sizeof(s_vision_mode_user_state) == 0x34, "0x82342d08: addi r11, r11, 0x34");

enum
{
    k_vision_mode_users = 4,
    // ODST explicit shaders (rasterizer globals slots; the tags keep ODST's numbering).
    k_vision_mode_explicit_shader = 91, // hud_camera_nightvision
    // Halo 3 surfaces. ODST inserted a depth surface at 8, so retail's 9 (the depth-stencil read through an 8888
    // header) and 18 (an 8888 target aliasing the LDR accumulation) are Halo 3's 8 and 17 here.
    k_vision_mode_stencil_as_color_surface = 8,
    k_vision_mode_object_color_surface = 17,
    k_vision_mode_display_surface = 1,
    // The stencil the object pass clears to (descriptor +0x114, 0x823439ac); it reads back as class 4, the environment.
    k_vision_mode_environment_stencil = 0xfe,
};

// ODST 0x82793114: the class of each object type before the team test (1 asks for the team, -1 is not outlined).
// Retail indexes it with ODST's types; the port's object types keep Halo 3's numbers and move the device to 14.
const signed char k_vision_mode_type_classes[k_odst_object_type_count] = {
    1,  // biped
    1,  // vehicle
    1,  // weapon: its holder's team, else a weapon
    0,  // equipment
    3,  // terminal
    -1, // projectile
    -1, // scenery
    0,  // machine
    0,  // control
    -1, // sound scenery
    -1, // crate
    -1, // creature
    1,  // giant
    -1, // effect scenery
    3,  // device (ODST type 4)
};

struct s_vision_mode_port_globals
{
    s_vision_mode_user_state users[k_vision_mode_users];
    const void *scenario;
    long checksum;
    bool initialized;
};

s_vision_mode_port_globals g_vision_mode_port_globals;

struct s_vision_mode_matrix
{
    double m[4][4];
};

s_vision_mode_matrix vision_mode_matrix_multiply(const s_vision_mode_matrix &a, const s_vision_mode_matrix &b)
{
    s_vision_mode_matrix result;
    for (long row = 0; row < 4; ++row)
        for (long column = 0; column < 4; ++column)
            result.m[row][column] = a.m[row][0] * b.m[0][column] + a.m[row][1] * b.m[1][column] +
                a.m[row][2] * b.m[2][column] + a.m[row][3] * b.m[3][column];
    return result;
}

bool vision_mode_matrix_inverse(const s_vision_mode_matrix &source, s_vision_mode_matrix *result)
{
    double work[4][8];
    for (long row = 0; row < 4; ++row)
        for (long column = 0; column < 4; ++column)
        {
            work[row][column] = source.m[row][column];
            work[row][column + 4] = row == column ? 1.0 : 0.0;
        }
    for (long column = 0; column < 4; ++column)
    {
        long pivot = column;
        for (long row = column + 1; row < 4; ++row)
            if (fabs(work[row][column]) > fabs(work[pivot][column]))
                pivot = row;
        if (fabs(work[pivot][column]) < 1e-12)
            return false;
        if (pivot != column)
            for (long k = 0; k < 8; ++k)
            {
                const double swap = work[column][k];
                work[column][k] = work[pivot][k];
                work[pivot][k] = swap;
            }
        const double scale = 1.0 / work[column][column];
        for (long k = 0; k < 8; ++k)
            work[column][k] *= scale;
        for (long row = 0; row < 4; ++row)
        {
            if (row == column)
                continue;
            const double factor = work[row][column];
            if (factor != 0.0)
                for (long k = 0; k < 8; ++k)
                    work[row][k] -= factor * work[column][k];
        }
    }
    for (long row = 0; row < 4; ++row)
        for (long column = 0; column < 4; ++column)
            result->m[row][column] = work[row][column + 4];
    return true;
}

// ODST 0x82342c70: every user starts on the on-foot ping, fully blended.
void vision_mode_initialize_users(const s_vision_mode_definition *definition)
{
    memset(g_vision_mode_port_globals.users, 0, sizeof(g_vision_mode_port_globals.users));
    for (long user = 0; user < k_vision_mode_users; ++user)
    {
        s_vision_mode_user_state &state = g_vision_mode_port_globals.users[user];
        if (definition)
        {
            state.previous = definition->ping[_vision_mode_ping_on_foot];
            state.target = definition->ping[_vision_mode_ping_on_foot];
        }
        state.blend = 1.0f;
        state.elevation = 0.0f;
    }
}

void vision_mode_update_map(const s_vision_mode_definition *definition)
{
    const long checksum = cache_files_get_header()->checksum;
    if (!g_vision_mode_port_globals.initialized || g_vision_mode_port_globals.scenario != global_scenario ||
        g_vision_mode_port_globals.checksum != checksum)
    {
        vision_mode_initialize_users(definition);
        g_vision_mode_port_globals.scenario = global_scenario;
        g_vision_mode_port_globals.checksum = checksum;
        g_vision_mode_port_globals.initialized = true;
    }
}

// ODST 0x821c9828..0x821c99bc: the class an object is outlined with, or -1.
long vision_mode_object_class(long object_index, const real_point3d *camera_position, float cull_radius, bool cull)
{
    const object_datum *object = object_get(object_index);
    if (object->identifier_source == _object_source_sky || object->vision_mode_disabled ||
        object->m_damage_flags.test(_object_damage_body_depleted_bit))
        return -1;
    const long type = object_get_type(object_index);
    if (type < 0 || type >= k_odst_object_type_count)
        return -1;
    long result = k_vision_mode_type_classes[type];
    if (cull)
    {
        real_vector3d delta;
        vector_from_points3d(camera_position, &object->bounding_center, &delta);
        const float reach = object->bounding_radius + cull_radius;
        if (magnitude_squared3d(&delta) > reach * reach)
            return -1;
    }
    if (result == 1)
    {
        const long team = vision_mode_object_team(object_index);
        if (team == NONE)
            result = _vision_mode_class_weapon;
        else if (game_team_is_friendly(_game_team_player, (e_game_team)team))
            result = _vision_mode_class_ally;
        else if (game_team_is_enemy(_game_team_player, (e_game_team)team))
            result = _vision_mode_class_enemy;
        else
            result = _vision_mode_class_weapon;
    }
    if (type == _object_type_weapon && !weapon_can_be_fired(object_index))
        result = -1;
    // An audio log is outlined only once it can be used, not while it is still locked.
    if (type == _object_type_arg_device && !device_arg_is_available(*(const device_datum *)object))
        result = -1;
    return result;
}

// ODST 0x82342ed8: the ping parameters of the user's situation, blended from the previous ones. A change of situation
// starts a new one-second blend from wherever the old one was.
void vision_mode_compute_ping(const s_vision_mode_definition *definition, long user_index, s_vision_mode_user_state *state,
    s_vision_mode_ping_parameters *out)
{
    long ping = _vision_mode_ping_on_foot;
    const long unit_index = director_get_user_unit(user_index);
    if (unit_index != NONE)
    {
        const unit_datum *unit = (const unit_datum *)object_get(unit_index);
        if (unit->object.parent_object_index != NONE && unit->unit.parent_seat_index != NONE)
            ping = _vision_mode_ping_in_vehicle;
    }
    const s_vision_mode_ping_parameters &selected = definition->ping[ping];
    const float blend = state->blend;
    out->radius = state->previous.radius + (state->target.radius - state->previous.radius) * blend;
    out->speed = state->previous.speed + (state->target.speed - state->previous.speed) * blend;
    out->width = state->previous.width + (state->target.width - state->previous.width) * blend;
    out->falloff = state->previous.falloff + (state->target.falloff - state->previous.falloff) * blend;
    out->delay = state->previous.delay + (state->target.delay - state->previous.delay) * blend;
    if (memcmp(&selected, &state->target, sizeof(selected)) != 0)
    {
        state->target = selected;
        state->previous = *out;
        state->blend = 0.0f;
    }
}

// ODST 0x82342d38: the ping sound, at the user's unit.
void vision_mode_play_ping(const s_vision_mode_definition *definition, long user_index)
{
    if (definition->ping_sound.index == NONE)
        return;
    const long unit_index = director_get_user_unit(user_index);
    if (unit_index == NONE)
        return;
    s_sound_location location;
    object_get_origin(unit_index, &location.position);
    real_vector3d forward, up;
    object_get_orientation(unit_index, &forward, &up);
    game_sound_location_set_rotation_from_direction(&location, &forward);
    location.velocity.i = 0.0f;
    location.velocity.j = 0.0f;
    location.velocity.k = 0.0f;
    unattached_impulse_sound_new(definition->ping_sound.index, &location, 1.0f);
}

}

// ODST 0x823431c0 and 0x821c9fa0: screen_to_world maps (u, v, depth, 1), u and v in [0, 1]
// across the view, to the camera-relative position (x, y, z, w) the shader divides by w.
void render_hud_camera_set_screen_to_world(const render_camera *camera, const render_projection *projection)
{
    const real_matrix4x3 &world_to_view = projection->world_to_view;
    const double scale = world_to_view.scale;
    s_vision_mode_matrix view = { {
        { world_to_view.forward.i * scale, world_to_view.forward.j * scale, world_to_view.forward.k * scale, 0.0 },
        { world_to_view.left.i * scale, world_to_view.left.j * scale, world_to_view.left.k * scale, 0.0 },
        { world_to_view.up.i * scale, world_to_view.up.j * scale, world_to_view.up.k * scale, 0.0 },
        { world_to_view.position.x, world_to_view.position.y, world_to_view.position.z, 1.0 },
    } };
    s_vision_mode_matrix projection_matrix;
    for (long row = 0; row < 4; ++row)
        for (long column = 0; column < 4; ++column)
            projection_matrix.m[row][column] = projection->projection_matrix[row][column];
    s_vision_mode_matrix inverse;
    if (!vision_mode_matrix_inverse(vision_mode_matrix_multiply(view, projection_matrix), &inverse))
        return;
    const s_vision_mode_matrix screen_to_clip = { {
        { 2.0, 0.0, 0.0, 0.0 },
        { 0.0, -2.0, 0.0, 0.0 },
        { 0.0, 0.0, 1.0, 0.0 },
        { -1.0, 1.0, 0.0, 1.0 },
    } };
    const s_vision_mode_matrix camera_relative = { {
        { 1.0, 0.0, 0.0, 0.0 },
        { 0.0, 1.0, 0.0, 0.0 },
        { 0.0, 0.0, 1.0, 0.0 },
        { -camera->position.x, -camera->position.y, -camera->position.z, 1.0 },
    } };
    const s_vision_mode_matrix screen_to_world =
        vision_mode_matrix_multiply(vision_mode_matrix_multiply(screen_to_clip, inverse), camera_relative);
    real_vector4d rows[4];
    for (long row = 0; row < 4; ++row)
    {
        rows[row].i = (float)screen_to_world.m[row][0];
        rows[row].j = (float)screen_to_world.m[row][1];
        rows[row].k = (float)screen_to_world.m[row][2];
        rows[row].l = (float)screen_to_world.m[row][3];
    }
    c_rasterizer::set_pixel_shader_constant(95, 4, rows);
}

namespace
{
// ODST 0x823431c0 (the rest): hud_camera_nightvision's falloff (c94), ping (c99), colors (c100..c109), overlapping
// dimming (c110..c114) and screenshot transform (c251), and the vision mode's mask bitmap in sampler 2.
void vision_mode_set_constants(const s_vision_mode_definition *definition, const s_vision_mode_user_state *state,
    const s_vision_mode_ping_parameters &ping, float intensity)
{
    const float period = ping.speed * ping.delay + ping.width + ping.radius;
    const float travelled = state->ping_time * period;
    const float wave = period > 0.0f ? travelled - (float)floor(travelled / period) * period : 0.0f;
    const float reach = travelled > ping.radius ? ping.radius : travelled;
    real_vector4d falloff = { { ping.radius != 0.0f ? (float)pow(8.0, 0.125) / ping.radius : 0.0f, 0.0f, 0.0f, 0.0f } };
    c_rasterizer::set_pixel_shader_constant(94, 1, &falloff);
    real_vector4d ping_constant = { { wave, reach, ping.width != 0.0f ? -1.0f / ping.width : 0.0f, ping.falloff } };
    c_rasterizer::set_pixel_shader_constant(99, 1, &ping_constant);

    const float phase = state->ping_time - (float)(long)state->ping_time;
    real_vector4d colors[2 * k_vision_mode_class_count];
    real_vector4d dimming[k_vision_mode_class_count];
    for (long index = 0; index < k_vision_mode_class_count; ++index)
    {
        const s_vision_mode_ping_color &color = definition->colors[index];
        const float default_scale = color.default_intensity * intensity;
        const float ping_scale = intensity * color.ping_intensity;
        real_rgb_color value;
        color.default_color.evaluate_color(phase, 0.0f, &value);
        colors[2 * index].i = value.red * default_scale;
        colors[2 * index].j = value.green * default_scale;
        colors[2 * index].k = value.blue * default_scale;
        colors[2 * index].l = color.alpha * intensity;
        color.ping_color.evaluate_color(phase, 0.0f, &value);
        colors[2 * index + 1].i = value.red * ping_scale;
        colors[2 * index + 1].j = value.green * ping_scale;
        colors[2 * index + 1].k = value.blue * ping_scale;
        colors[2 * index + 1].l = color.alpha * intensity;
        dimming[index].i = color.overlapping_dimming_factor;
        dimming[index].j = 0.0f;
        dimming[index].k = 0.0f;
        dimming[index].l = 0.0f;
    }
    c_rasterizer::set_pixel_shader_constant(100, 2 * k_vision_mode_class_count, colors);
    c_rasterizer::set_pixel_shader_constant(110, k_vision_mode_class_count, dimming);
    // Retail fills c251 from the screenshot rectangle (0x829255ec) and leaves (1, 1, 0, 0) otherwise.
    real_vector4d screenspace = { { 1.0f, 1.0f, 0.0f, 0.0f } };
    c_rasterizer::set_pixel_shader_constant(251, 1, &screenspace);

    const long mask_index = definition->mask_bitmap.index;
    if (mask_index != NONE && TAG_GET('bitm', const bitmap_group, mask_index)->bitmaps.count > 0)
        render_method_submit_set_texture(2, mask_index, 0);
    c_rasterizer::set_sampler_address_mode(2, c_rasterizer::_sampler_address_clamp);
    c_rasterizer::set_sampler_filter_mode(2, c_rasterizer::_sampler_filter_mode_bilinear);
}

// ODST 0x821c97ec..0x821c9b08: every visible object with a class is drawn again, depth only and without culling, with
// its class * 63.75 written into the stencil where it passes the depth test. Retail adds a one-object hierarchy that
// points at the object's existing visibility entry and submits it between visible-item and object-renderer markers.
void vision_mode_render_object_classes(const render_camera *camera, float cull_radius, bool cull)
{
    simple_list<s_object_hierarchy, 768> &hierarchies = c_visible_items::m_items.hierarchies;
    simple_list<s_object_visibility, 896> &objects = c_visible_items::m_items.objects;
    const long last = hierarchies.get_count();
    for (long hierarchy_index = c_visible_items::get_root_objects_starting_index(); hierarchy_index < last; ++hierarchy_index)
    {
        const s_object_hierarchy hierarchy = hierarchies.entries[hierarchy_index];
        if (!(hierarchy.flags & 8) || hierarchy.object_count == 0)
            continue;
        for (long offset = 0; offset < hierarchy.object_count; ++offset)
        {
            const long visible_index = hierarchy.first_object + offset;
            if (visible_index < 0 || visible_index >= objects.get_count())
                break;
            const s_render_objects_static_lighting_setup &setup = objects.entries[visible_index].render_setup;
            if (!(setup.flags & 1) || (setup.flags & 0x10) || setup.object_index == NONE)
                continue;
            const long object_class = vision_mode_object_class(setup.object_index, &camera->position, cull_radius, cull);
            if (object_class < 0)
                continue;

            c_visible_items::push_marker();
            s_render_object_globals *globals = g_render_object_globals;
            globals->marker_depth++;
            globals->marker_object_counts[globals->marker_depth] = globals->object_count;
            globals->marker_mesh_part_counts[globals->marker_depth] = globals->mesh_part_count;
            const long added = hierarchies.add();
            if (added != NONE)
            {
                s_object_hierarchy &entry = hierarchies.entries[added];
                entry.flags = 0xf;
                entry.region_cluster_bitvector_index = 0xffff;
                entry.first_object = visible_index;
                entry.object_count = 1;
                entry.levels_word = hierarchy.levels_word;
            }
            c_object_renderer::submit_visibility(0);
            rasterizer_set_stencil_mode_with_ref(c_rasterizer::_stencil_mode_hud_camera_object_write,
                (unsigned char)(long)((float)object_class * 63.75f));
            // ODST c_object_renderer::render_static_lighting (0x821c3638) with cull mode 0: depth-only shadow pass.
            c_rasterizer::set_z_buffer_mode(c_rasterizer::_z_buffer_mode_normal);
            D3DDevice_SetRenderState_CullMode(c_rasterizer::get_device(), 0);
            D3DDevice_SetRenderState_ColorWriteEnable(c_rasterizer::get_device(), 0);
            c_object_renderer::render_object_contexts(_entry_point_shadow_generate, 2);
            c_object_renderer::render_object_widgets(_entry_point_shadow_generate);
            c_object_renderer::render_unattached_widgets(_entry_point_shadow_generate);
            c_object_renderer::pop_marker();
            c_visible_items::pop_marker();
        }
    }
}

// ODST 0x821c9600 for the vision-mode descriptor (0x823438e8: flags 0xc6, explicit shader 91, distance cull with the
// ping radius when the vmdx exists).
void vision_mode_render_pass(c_player_view *view, const s_vision_mode_definition *definition,
    const s_vision_mode_user_state *state, const s_vision_mode_ping_parameters &ping, float intensity)
{
    const render_camera *camera = view->get_rasterizer_camera();
    const render_projection *projection = view->get_rasterizer_projection();

    // Object classes into the depth-stencil surface (0x821c9640..0x821c9b50).
    c_rasterizer::set_depth_stencil_surface(c_rasterizer::_surface_depth_stencil);
    c_rasterizer::set_render_target(0, (c_rasterizer::e_surface)k_vision_mode_object_color_surface);
    c_rasterizer::set_render_target(1, c_rasterizer::_surface_none);
    c_rasterizer::set_render_target(2, c_rasterizer::_surface_none);
    c_rasterizer::set_render_target(3, c_rasterizer::_surface_none);
    c_rasterizer::set_viewport(g_rasterizer_last_rectangles.viewport, 0.0f, 1.0f);
    c_rasterizer::set_scissor_rect(&g_rasterizer_last_rectangles.scissor);
    c_rasterizer::end_high_quality_blend();
    c_rasterizer::set_stencil_mode(c_rasterizer::_stencil_mode_off);
    c_rasterizer::clear(0x20 /* D3DCLEAR_STENCIL */, 0x80808080, 1.0f, k_vision_mode_environment_stencil);
    c_rasterizer::set_z_buffer_mode(c_rasterizer::_z_buffer_mode_normal);
    g_render_static_lighting_active = true;
    vision_mode_render_object_classes(camera, ping.radius, true);
    g_render_static_lighting_active = false;
    D3DDevice_SetRenderState_ColorWriteEnable(c_rasterizer::get_device(), 15);
    D3DDevice_SetRenderState_CullMode(c_rasterizer::get_device(), 2);
    D3DDevice_FlushHiZStencil(c_rasterizer::get_device(), 1);

    // Depth and stencil to their texture, then the full-screen pass over the display (0x821c9b54..0x821ca33c).
    rectangle2d bounds = camera->window_pixel_bounds;
    bounds.x0 = (short)(bounds.x0 & ~7);
    bounds.y0 = (short)(bounds.y0 & ~7);
    bounds.x1 = (short)((bounds.x1 + 7) & ~7);
    bounds.y1 = (short)((bounds.y1 + 7) & ~7);
    c_rasterizer::resolve_surface(c_rasterizer::_surface_depth_stencil, 4, &bounds, bounds.x0, bounds.y0);
    c_screen_postprocess::setup_rasterizer_for_postprocess(false);
    c_rasterizer::set_depth_stencil_surface(c_rasterizer::_surface_postprocess_depth);
    c_rasterizer::set_render_target(0, (c_rasterizer::e_surface)k_vision_mode_display_surface);
    c_rasterizer::set_scissor_rect(&g_rasterizer_last_rectangles.scissor);
    D3DDevice *device = c_rasterizer::get_device();
    D3DDevice_SetRenderState_AlphaBlendEnable(device, 1);
    D3DDevice_SetRenderState_BlendOp(device, 0);
    D3DDevice_SetRenderState_SrcBlend(device, 1);
    D3DDevice_SetRenderState_DestBlend(device, 7);
    c_rasterizer::set_stencil_mode(c_rasterizer::_stencil_mode_off);
    if (c_rasterizer::set_explicit_shaders(k_vision_mode_explicit_shader, _vertex_type_screen, _transfer_vector_vertex_none,
            _entry_point_default))
    {
        c_rasterizer::set_aliased_surface_as_texture(0, c_rasterizer::_surface_depth_stencil);
        c_rasterizer::set_sampler_address_mode(0, c_rasterizer::_sampler_address_clamp);
        c_rasterizer::set_sampler_filter_mode(0, c_rasterizer::_sampler_filter_mode_point);
        c_rasterizer::set_aliased_surface_as_texture(1, (c_rasterizer::e_surface)k_vision_mode_stencil_as_color_surface);
        c_rasterizer::set_sampler_address_mode(1, c_rasterizer::_sampler_address_clamp);
        c_rasterizer::set_sampler_filter_mode(1, c_rasterizer::_sampler_filter_mode_point);
        render_hud_camera_set_screen_to_world(camera, projection);
        vision_mode_set_constants(definition, state, ping, intensity);
        const s_surface_description &display = c_render_surfaces_interface::get_render_surface(c_rasterizer::_surface_display)->description;
        c_rasterizer::draw_fullscreen_quad(display.width, display.height);
    }
    c_rasterizer::clear_sampler_textures(0x7);
    D3DDevice_SetRenderState_AlphaBlendEnable(device, 0);
    c_rasterizer::set_current_alpha_blend_mode(c_rasterizer::_alpha_blend_opaque);
    c_rasterizer::set_stencil_mode(c_rasterizer::_stencil_mode_off);
    c_rasterizer::set_render_target(0, (c_rasterizer::e_surface)k_vision_mode_display_surface);
}
}

// ODST 0x82342e58
const s_vision_mode_definition *vision_mode_get_definition()
{
    const s_vision_mode_definition *definition = 0;
    if (global_game_globals)
    {
        const long rasterizer_index = global_game_globals->rasterizer_globals_ref.index;
        if (rasterizer_index != NONE)
        {
            const c_rasterizer_globals *rasterizer_globals = TAG_GET('rasg', const c_rasterizer_globals, rasterizer_index);
            if (rasterizer_globals->m_default_vision_mode.index != NONE)
                definition = TAG_GET('vmdx', const s_vision_mode_definition, rasterizer_globals->m_default_vision_mode.index);
        }
    }
    if (global_scenario)
    {
        // TagTool Scenario.MissionVisionMode, ODST +0x824 (its index at +0x830, read at 0x82342ebc).
        const s_tag_reference *mission = (const s_tag_reference *)((const char *)global_scenario + 0x824);
        if (mission->index != NONE)
            definition = TAG_GET('vmdx', const s_vision_mode_definition, mission->index);
    }
    return definition;
}

// ODST 0x82343a08, called from c_player_view::render with the view's screen-effect intensity and frame time.
// 0x8234b050 checks all three PDA pages before running the VISR pass.
void vision_mode_render(c_player_view *view, long user_index, float intensity, float dt)
{
    if (!view || user_index < 0 || user_index >= k_vision_mode_users)
        return;
    if (player_mapping_globals && pda_screen_is_open(player_mapping_globals->player_indices[user_index]))
        return;
    const s_vision_mode_definition *definition = vision_mode_get_definition();
    vision_mode_update_map(definition);
    s_vision_mode_user_state *state = &g_vision_mode_port_globals.users[user_index];
    if (intensity <= 0.0f || !definition)
    {
        state->ping_time = 0.0f;
        state->elevation = 0.0f;
        return;
    }

    s_vision_mode_ping_parameters ping;
    vision_mode_compute_ping(definition, user_index, state, &ping);
    float period = (ping.delay * ping.speed + ping.width + ping.radius) / (ping.speed != 0.0f ? ping.speed : 1.0f);
    if (!(period > 0.01f))
        period = 0.01f;
    const long whole = (long)state->ping_time;
    state->ping_time += dt / period;
    if ((long)state->ping_time != whole)
    {
        state->ping_time = state->ping_time - (float)(long)state->ping_time + 1.0f;
        vision_mode_play_ping(definition, user_index);
    }
    if (state->blend < 1.0f)
    {
        state->blend += dt;
        if (!(state->blend > 0.0f))
            state->blend = 0.0f;
        else if (state->blend >= 1.0f)
            state->blend = 1.0f;
    }

    // The descriptor callback recomputes the parameters with the updated blend (0x823431f8).
    vision_mode_compute_ping(definition, user_index, state, &ping);
    vision_mode_render_pass(view, definition, state, ping, intensity);
}

float vision_mode_render_frame_time()
{
    const s_game_tick_time_samples *timing = tls_game_tick_time_samples();
    return timing ? timing->total : 0.0f;
}

// ---- Screen-effect passes ----------------------------------------------------------------------------------------

#if defined(HALO3_64BIT)
extern "C" unsigned int port_string_id_translate(unsigned int odst_string_id); // port/data/string_id_map.h
#endif

namespace
{
// The list render_objects_render_screen_shaders is drawing; c_render_method_data::m_context is an index into it
// (retail stores the entry's address, which a long cannot hold on the 64-bit builds).
const render_objects_screen_shader_list *g_screen_shader_list_rendering = 0;

long screen_shader_string_id(unsigned long odst_string_id)
{
#if defined(HALO3_64BIT)
    return (long)port_string_id_translate(odst_string_id);
#else
    return (long)odst_string_id;
#endif
}

// ODST 0x821ca690: the screen shader's function inputs. time (0x1f1) is the game time, render_time (0x1f2) the render
// frame count in game seconds, parent_time (0x1f3) the effect's time fraction and alpha (0x1f4) its weight; any other
// name is a function of the effect's object (the time fraction without one).
float screen_shader_context_interface(long context, long function_name, long argument)
{
    const render_objects_screen_shader_list *list = g_screen_shader_list_rendering;
    if (!list || context < 0 || context >= list->count)
        return 0.0f;
    const render_objects_screen_shader &shader = list->shaders[context];
    if (function_name == screen_shader_string_id(0x1f1))
        return game_time_get_safe_in_seconds();
    if (function_name == screen_shader_string_id(0x1f2))
    {
#if defined(HALO3_64BIT)
        if (port_config_visual_deterministic())
            return game_time_get_safe_in_seconds();
#endif
        return game_time_globals->tick_length * (float)c_render_globals::get_frame_index();
    }
    if (function_name == screen_shader_string_id(0x1f3))
        return shader.time;
    if (function_name == screen_shader_string_id(0x1f4))
        return shader.weight;
    float value = shader.time;
    if (shader.object_index != NONE)
    {
        bool deterministic;
        object_get_function_value(shader.object_index, function_name, argument, &value, &deterministic);
    }
    return value;
}

void screen_shader_set_render_method_data(bool valid, long context, float (*context_interface)(long, long, long))
{
    c_render_method_data::m_cubemap_blend_factor = 0.0f;
    c_render_method_data::m_valid = valid;
    c_render_method_data::m_lightmap_cluster_reference = invalid_cluster_reference_get();
    c_render_method_data::m_cubemap_dynamic_0_cluster_reference = invalid_cluster_reference_get();
    c_render_method_data::m_cubemap_dynamic_1_cluster_reference = invalid_cluster_reference_get();
    c_render_method_data::m_lightmap_bsp_index = NONE;
    c_render_method_data::m_lightmap_instance_index = NONE;
    c_render_method_data::m_cubemap_dynamic_0_index = NONE;
    c_render_method_data::m_cubemap_dynamic_1_index = NONE;
    c_render_method_data::m_context_interface = context_interface;
    c_render_method_data::m_context = context;
}

// Material submission binds dynamic texture type 6 to the full display. Replace just the
// samplers routed to that texture with this window's resolved image (also for cached materials).
void screen_shader_bind_window_texture(const s_render_method_postprocess_definition *material, c_rasterizer::e_surface surface)
{
    const auto *shader_template = TAG_GET('rmt2', const rasterizer_implicit_geometry_template, material->template_reference.index);
    const auto *entry_points = (const unsigned short *)shader_template->entry_points.address;
    const auto *entries = (const rasterizer_implicit_geometry_entry *)shader_template->entries.address;
    const auto *bindings = (const rasterizer_implicit_geometry_binding *)shader_template->bindings.address;
    const auto *textures = (const s_render_method_texture *)material->textures.address;
    const unsigned short range = entries[entry_points[_entry_point_default] & 0x3ff].textures;
    for (long i = 0; i < (range >> 10); ++i)
    {
        const auto &binding = bindings[(range & 0x3ff) + i];
        if (textures[binding.source].type == 6)
            c_rasterizer::set_aliased_surface_as_texture(binding.destination + ((binding.flags & 1) ? 20 : 0), surface);
    }
}
}

// ODST 0x821ca760, called from c_player_view::render before the HUD (pre_ui, 0x8216e464) and after it (0x8216e63c),
// with target 1 (the display) and ODST resolve surface 22 (Halo 3's 20, or the PC split window's own texture).
// Each shader of the matching render layer may first resolve the display into that texture, then
// draws over its bounds, or the whole target. The quad maps screen space through VS c251 and PS c200: (1, 1, 0, 0),
// or the view's bounds normalized when given.
void render_objects_render_screen_shaders(const render_objects_screen_shader_list *shaders, bool pre_ui, long target,
    long resolve_surface, const real_rectangle2d *view_bounds)
{
    const long k_display_resolve_surface = 20;
    const c_player_view *view = c_player_view::get_current();
    // The post-HUD damage shaders also need the current window's display snapshot.
    if (resolve_surface == k_display_resolve_surface && target == c_rasterizer::_surface_display &&
        view && view->window_count > 1)
        resolve_surface = view->window_type;

    const auto resolve = (c_rasterizer::e_surface)resolve_surface;
    const bool window_texture = resolve_surface != k_display_resolve_surface;
    const rectangle2d &viewport = g_rasterizer_last_rectangles.viewport;
    real_vector4d screen_transform;
    screen_transform.i = 1.0f;
    screen_transform.j = 1.0f;
    screen_transform.k = 0.0f;
    screen_transform.l = 0.0f;
    if (view_bounds)
    {
        screen_transform.i = 1.0f / (view_bounds->x1 - view_bounds->x0);
        screen_transform.j = 1.0f / (view_bounds->y1 - view_bounds->y0);
        screen_transform.k = -(view_bounds->x0 * screen_transform.i);
        screen_transform.l = -(view_bounds->y0 * screen_transform.j);
    }
    g_screen_shader_list_rendering = shaders;
    for (long index = 0; index < shaders->count; ++index)
    {
        const render_objects_screen_shader &shader = shaders->shaders[index];
        const c_render_method *definition = c_render_method::get(shader.definition_index);
        const s_shader_screen_fields *fields = shader_screen_get_fields(definition);
        if ((fields->render_layer == 0) != pre_ui)
            continue;
        if (fields->flags & 1)
            c_rasterizer::resolve_surface(resolve, 0, window_texture ? &viewport : 0, 0, 0);
        const s_render_method_postprocess_definition *postprocess = definition->get_postprocess_definition();
        if (definition->postprocess.count > 0 && postprocess->alpha_blend_mode != 0)
            c_rasterizer::begin_high_quality_blend();
        c_rasterizer::set_render_target(0, (c_rasterizer::e_surface)target);
        screen_shader_set_render_method_data(true, index, screen_shader_context_interface);
        c_rasterizer::set_vertex_shader_constant(251, 1, &screen_transform);
        c_rasterizer::set_pixel_shader_constant(200, 1, &screen_transform);
        if (!render_method_submit(shader.definition_index, definition, _vertex_type_screen, _transfer_vector_vertex_none,
                _entry_point_default, false))
            continue;
        const s_surface_description &output = c_render_surfaces_interface::get_render_surface((c_rasterizer::e_surface)target)->description;
        const real_rectangle2d &bounds = shader.bounds;
        if (window_texture)
        {
            screen_shader_bind_window_texture(postprocess, resolve);
            const s_surface_description &input = c_render_surfaces_interface::get_render_surface(resolve)->description;
            const float u = (float)(viewport.x1 - viewport.x0) / input.width;
            const float v = (float)(viewport.y1 - viewport.y0) / input.height;
            const real_rectangle2d full_view = { { 0.0f, 1.0f, 0.0f, 1.0f } };
            const auto &quad = bounds.x0 < bounds.x1 && bounds.y0 < bounds.y1 ? bounds : full_view;
            const real_rectangle2d uv = { { quad.x0 * u, quad.x1 * u, quad.y0 * v, quad.y1 * v } };
            c_rasterizer::draw_screen_quad_with_texture_transform(output.width, output.height, &quad, &uv);
        }
        else if (bounds.x0 < bounds.x1 && bounds.y0 < bounds.y1)
            c_rasterizer::draw_screen_quad_with_texture_transform(output.width, output.height, &bounds, &bounds);
        else
            c_rasterizer::draw_fullscreen_quad(output.width, output.height);
    }
    screen_shader_set_render_method_data(false, NONE, 0);
    g_screen_shader_list_rendering = 0;
}

// ODST 0x8216e498..0x8216e614 (c_player_view::render, after game_engine_render_ui): the screen effects' blur. The
// display is blurred into surface 50 (sigma = blur - 0.5, at least 0.35) and copied back over it with constant alpha
// min(max(blur x, blur y) * 300, 255) / 255 (alpha blend mode 13, set inline as retail does).
void render_objects_render_screen_effect_blur(const render_objects_screen_effect_settings *values)
{
    const float blur_x = values->horizontal_blur;
    const float blur_y = values->vertical_blur;
    if (!(blur_x > 0.0f) && !(blur_y > 0.0f))
        return;
    const float strength = blur_x > blur_y ? blur_x : blur_y;
    const float sigma_x = blur_x - 0.5f > 0.35f ? blur_x - 0.5f : 0.35f;
    const float sigma_y = blur_y - 0.5f > 0.35f ? blur_y - 0.5f : 0.35f;
    c_screen_postprocess::setup_rasterizer_for_postprocess(false);
    const c_rasterizer::e_surface blurred = c_screen_postprocess::blur_display(sigma_x, sigma_y, (c_rasterizer::e_surface)50);

    D3DDevice *device = c_rasterizer::get_device();
    const long k_constant_alpha_blend_mode = 13;
    if (g_rasterizer_alpha_blend_mode != k_constant_alpha_blend_mode)
    {
        g_rasterizer_alpha_blend_mode = k_constant_alpha_blend_mode;
        D3DDevice_SetRenderState_AlphaBlendEnable(device, 1);
        D3DDevice_SetRenderState_BlendOp(device, 0);   // D3DBLENDOP_ADD
        D3DDevice_SetRenderState_SrcBlend(device, 14); // D3DBLEND_CONSTANTALPHA
        D3DDevice_SetRenderState_DestBlend(device, 15); // D3DBLEND_INVCONSTANTALPHA
    }
    float alpha = strength * 300.0f;
    if (!(alpha > 0.0f))
        alpha = 0.0f;
    else if (alpha >= 255.0f)
        alpha = 255.0f;
    const unsigned long alpha_byte = (unsigned long)(long)alpha & 0xff;
    D3DDevice_SetRenderState_BlendFactor(device, alpha_byte | (alpha_byte << 8) | (alpha_byte << 16) | (alpha_byte << 24));
    c_screen_postprocess::copy(2, blurred, (c_rasterizer::e_surface)1, (c_rasterizer::e_sampler_filter_mode)2,
        (c_rasterizer::e_sampler_address_mode)1, 1.0f, 1.0f, 1.0f, 0.03125f, 0);
    if (g_rasterizer_alpha_blend_mode != 0)
    {
        g_rasterizer_alpha_blend_mode = 0;
        rasterizer_set_device_alpha_blend_mode(device, 0);
    }
}
