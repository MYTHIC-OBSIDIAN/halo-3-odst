#ifndef INTERFACE_PLAYER_PROFILE_TYPES_H
#define INTERFACE_PLAYER_PROFILE_TYPES_H

// Profile input presets, shared by the profile interface and its storage format.
enum e_button_presets {
    button_preset_default = 0,
    button_preset_south_paw,
    button_preset_boxer,
    button_preset_green_thumb,
    button_preset_professional,
    button_preset_walkie_talkie,
#if !defined(_XBOX) || defined(__clang__)
    button_preset_classic, // PC: Halo 1 and 2's layout (c_player_profile_interface::propagate_settings)
#endif
    button_preset_count
};

#if !defined(_XBOX) || defined(__clang__)
// PC: CLASSIC, the button layouts' seventh (user_interface_data.cpp adds it to their datasource): its name and
// description, string ids no string list holds (c_gui_screen_widget::get_string_by_string_id answers them)
#define k_port_string_id_button_layout_classic 0x7f000001
#define k_port_string_id_button_layout_classic_description 0x7f000002
// PC: the Switch Lobby's DIGSITE row (gui_screen_pregame_switch_lobby.cpp): its name and description
#define k_port_string_id_lobby_digsite 0x7f000003
#define k_port_string_id_lobby_digsite_description 0x7f000004
// PC: Firefight's Variant row (model_customization.cpp, start_menu_settings_appearance_model.cpp): its choices'
// names and descriptions, Yes's by character
#define k_port_string_id_survival_variant_no 0x7f000005
#define k_port_string_id_survival_variant_no_description 0x7f000006
#define k_port_string_id_survival_variant_yes 0x7f000007
#define k_port_string_id_survival_variant_yes_description 0x7f000008
#define k_port_string_id_survival_variant_romeo_description 0x7f000009
#define k_port_string_id_survival_variant_buck_description 0x7f00000a
#endif
enum e_joystick_presets { joystick_preset_default = 0, joystick_preset_count = 4 };

// XStringVerify's six-byte string descriptor, also used by profile verification.
#ifdef __XONLINE__
typedef STRING_DATA s_player_profile_string_data;
#else
#pragma pack(push, 1)
struct s_player_profile_string_data
{
    unsigned short wStringSize;
    wchar_t *pszString;
};
#pragma pack(pop)
#endif

typedef char player_profile_string_data_size[(sizeof(void *) != 4 || sizeof(s_player_profile_string_data) == 6) ? 1 : -1];

#endif // INTERFACE_PLAYER_PROFILE_TYPES_H
