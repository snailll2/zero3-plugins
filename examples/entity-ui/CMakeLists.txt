# Entity UI native widget-factory module (in-tree build).
# The published/standalone build is driven by plugin.json + sdk/cmake; this
# mirrors the same source list for source-tree builds.
if(TARGET lvgl)
  add_library(z3_entity_ui_module MODULE
    src/free_card_adapter.c
    src/statusbar_widgets.c
    src/z3_free_card.c
    src/z3_free_card_lvgl.c
    src/ha_free_layout.c
    src/z3_theme_palette.c
    src/z3_fan_asset.c
    src/entity_card_templates.c
    src/freelayout_module_entry.c)
  target_include_directories(z3_entity_ui_module PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/include"
    "${CMAKE_CURRENT_SOURCE_DIR}/../../sdk/include"
    "${Z3_YYJSON_DIR}")
  target_compile_definitions(z3_entity_ui_module PRIVATE
    LV_LVGL_H_INCLUDE_SIMPLE Z3_FREELAYOUT_DYNAMIC_MODULE=1)
  target_link_libraries(z3_entity_ui_module PRIVATE lvgl m)
  target_compile_options(z3_entity_ui_module PRIVATE -Wall -Wextra -Wpedantic)
  set_target_properties(z3_entity_ui_module PROPERTIES
    PREFIX ""
    OUTPUT_NAME "entity-ui"
    C_VISIBILITY_PRESET hidden
    BUILD_RPATH "$ORIGIN")
endif()

if(TARGET z3_entity_ui_module)
  find_package(Python3 COMPONENTS Interpreter REQUIRED)
  set(_fl_manifest "${CMAKE_CURRENT_SOURCE_DIR}/manifest.json")
  set(_fl_version 1.0.0)
  set(_fl_sign "")
  set(_fl_sign_dep)
  if(Z3_DEVICE_PLUGIN_SIGN_KEY)
    set(_fl_sign --sign-key "${Z3_DEVICE_PLUGIN_SIGN_KEY}")
    set(_fl_sign_dep "${Z3_DEVICE_PLUGIN_SIGN_KEY}")
  endif()
  if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/plugin.json")
    include("${CMAKE_CURRENT_SOURCE_DIR}/../../sdk/cmake/Z3Declaration.cmake")
    z3_declare("${CMAKE_BINARY_DIR}/z3-declarations/entity-ui")
    set(_fl_manifest "${Z3_DECL_MANIFEST}")
    set(_fl_version "${Z3_DECL_VERSION}")
  endif()
  set(entity_ui_package "${CMAKE_BINARY_DIR}/plugin-packages/entity-ui.z3pkg")
  add_custom_command(OUTPUT "${entity_ui_package}"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_BINARY_DIR}/plugin-packages"
    COMMAND "${Python3_EXECUTABLE}"
      "${CMAKE_CURRENT_SOURCE_DIR}/../../tools/build-plugin-package.py"
      entity-ui ${_fl_version} $<TARGET_FILE:z3_entity_ui_module>
      "${entity_ui_package}" --manifest "${_fl_manifest}" ${Z3_DECL_PACKAGE_ARGS} ${_fl_sign}
    DEPENDS z3_entity_ui_module "${_fl_manifest}" "${CMAKE_CURRENT_SOURCE_DIR}/../../sdk/tools/z3" ${_fl_sign_dep}
    VERBATIM)
  add_custom_target(z3_entity_ui_package DEPENDS "${entity_ui_package}")
endif()
