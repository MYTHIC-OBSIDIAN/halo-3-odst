find_program(KEYCAP_PYTHON NAMES python3 REQUIRED NO_CMAKE_FIND_ROOT_PATH)
set(keycap_dir "${CMAKE_CURRENT_BINARY_DIR}/generated/keycaps")
add_custom_command(
  OUTPUT "${keycap_dir}/keycaps.inc" "${keycap_dir}/keycaps.bin"
  COMMAND "${KEYCAP_PYTHON}" -B "${HALO3_PORT}/tools/pack_keycaps.py" "${keycap_dir}"
  DEPENDS "${HALO3_PORT}/tools/pack_keycaps.py" "${HALO3_PORT}/tools/generate_keycap.py"
          "${HALO3_PORT}/data/fonts/halo3_tvnord.otf"
  COMMENT "Generating keyboard and mouse prompt glyphs"
  VERBATIM)
add_custom_command(
  OUTPUT "${keycap_dir}/keycaps_hd.inc" "${keycap_dir}/keycaps_hd.bin"
  COMMAND "${KEYCAP_PYTHON}" -B "${HALO3_PORT}/tools/pack_keycaps_hd.py" "${keycap_dir}"
  DEPENDS "${HALO3_PORT}/tools/pack_keycaps_hd.py" "${HALO3_PORT}/tools/pack_keycaps.py"
          "${HALO3_PORT}/tools/generate_keycap.py" "${HALO3_PORT}/data/fonts/halo3_tvnord.otf"
  COMMENT "Generating HD keyboard and mouse prompt glyphs"
  VERBATIM)
add_custom_command(
  OUTPUT "${keycap_dir}/keycaps_visr.inc" "${keycap_dir}/keycaps_visr.bin"
  COMMAND "${KEYCAP_PYTHON}" -B "${HALO3_PORT}/tools/pack_visr_bumpers.py" "${keycap_dir}"
  DEPENDS "${HALO3_PORT}/tools/pack_visr_bumpers.py" "${HALO3_PORT}/tools/pack_keycaps_hd.py"
          "${HALO3_PORT}/tools/pack_keycaps.py" "${HALO3_PORT}/tools/generate_keycap.py"
          "${HALO3_PORT}/data/fonts/halo3_tvnord.otf"
  COMMENT "Generating the VISR's keyboard and mouse bumper prompts"
  VERBATIM)
set_source_files_properties("${HALO3_PORT}/sdk/input/keycap.c" PROPERTIES
  COMPILE_OPTIONS -std=c23
  INCLUDE_DIRECTORIES "${keycap_dir}"
  OBJECT_DEPENDS "${keycap_dir}/keycaps.inc;${keycap_dir}/keycaps.bin;${keycap_dir}/keycaps_hd.inc;${keycap_dir}/keycaps_hd.bin;${keycap_dir}/keycaps_visr.inc;${keycap_dir}/keycaps_visr.bin")
