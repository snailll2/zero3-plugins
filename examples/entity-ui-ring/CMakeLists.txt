cmake_minimum_required(VERSION 3.16)
project(entity_ui_ring LANGUAGES C)
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

# Standalone Ring entity-card widget-factory module. Like entity-ui, it links
# the target's exported Full LVGL SDK; the device runtime provides the actual
# liblvgl.so.9 at load time, so no LVGL path is baked into the package.
get_filename_component(_ring_platform_root "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
if(NOT Z3_FULL_LVGL_SDK_DIR)
  if(CMAKE_CROSSCOMPILING)
    set(_ring_default_full "${_ring_platform_root}/sdk/targets/zero3-linux-arm/full-lvgl")
  else()
    set(_ring_default_full "${_ring_platform_root}/sdk/targets/linux-aarch64/full-lvgl")
  endif()
  if(EXISTS "${_ring_default_full}/cmake/Zero3FullLVGL.cmake")
    set(Z3_FULL_LVGL_SDK_DIR "${_ring_default_full}")
  endif()
endif()
if(NOT Z3_FULL_LVGL_SDK_DIR)
  message(FATAL_ERROR "Set Z3_FULL_LVGL_SDK_DIR to the exact Full LVGL SDK exported by the target product build")
endif()
find_package(Zero3FullLVGL CONFIG QUIET PATHS "${Z3_FULL_LVGL_SDK_DIR}" NO_DEFAULT_PATH)
if(NOT Zero3FullLVGL_FOUND)
  # Older target exports (zero3-linux-arm, moore4c-linux-arm) predate the
  # generated lib/cmake Config wrapper; their own target file is equivalent.
  include("${Z3_FULL_LVGL_SDK_DIR}/cmake/Zero3FullLVGL.cmake")
endif()

add_library(entity-ui-ring MODULE
  src/ring_card.c
  src/ring_entry.c)
set_target_properties(entity-ui-ring PROPERTIES
  PREFIX ""
  OUTPUT_NAME "entity-ui-ring"
  C_VISIBILITY_PRESET hidden
  C_STANDARD 11
  SKIP_BUILD_RPATH TRUE)
target_include_directories(entity-ui-ring PRIVATE
  "${CMAKE_CURRENT_SOURCE_DIR}/include"
  "${CMAKE_CURRENT_SOURCE_DIR}/../../sdk/include")
target_link_libraries(entity-ui-ring PRIVATE Zero3::FullLVGL m)
target_compile_definitions(entity-ui-ring PRIVATE LV_LVGL_H_INCLUDE_SIMPLE)
target_compile_options(entity-ui-ring PRIVATE -Wall -Wextra -Werror -Wpedantic)
# No --no-undefined: the registry/resource/i18n symbols resolve from the host
# process at dlopen time (zero3-ui exports them), exactly like entity-ui.

# SDK 2.0 declaration packaging: plugin.json generates the runtime manifest
# and the signed UI factory catalog consumed by the designer.
find_package(Python3 3.9 REQUIRED COMPONENTS Interpreter)
set(Z3_DEVICE_PLUGIN_SIGN_KEY "" CACHE FILEPATH "Offline trusted publisher key (optional)")
if(TARGET entity-ui-ring AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/plugin.json")
  include("${CMAKE_CURRENT_SOURCE_DIR}/../../sdk/cmake/Z3Declaration.cmake")
  z3_declare("${CMAKE_CURRENT_BINARY_DIR}/z3-declaration")
  set(_ring_pkg "${CMAKE_CURRENT_BINARY_DIR}/entity-ui-ring.z3pkg")
  set(_ring_sign "")
  set(_ring_sign_dep)
  if(Z3_DEVICE_PLUGIN_SIGN_KEY)
    set(_ring_sign --sign-key "${Z3_DEVICE_PLUGIN_SIGN_KEY}")
    set(_ring_sign_dep "${Z3_DEVICE_PLUGIN_SIGN_KEY}")
  endif()
  add_custom_command(OUTPUT "${_ring_pkg}"
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/../../tools/build-plugin-package.py"
      ${Z3_DECL_ID} ${Z3_DECL_VERSION} $<TARGET_FILE:entity-ui-ring> "${_ring_pkg}"
      --manifest "${Z3_DECL_MANIFEST}" ${Z3_DECL_PACKAGE_ARGS} ${_ring_sign}
    DEPENDS entity-ui-ring "${Z3_DECL_MANIFEST}" "${Z3_DECL_DEPS}"
      "${CMAKE_CURRENT_SOURCE_DIR}/../../tools/build-plugin-package.py" ${_ring_sign_dep} VERBATIM)
  add_custom_target(entity-ui-ring_package DEPENDS "${_ring_pkg}")
endif()

option(RING_UI_BUILD_SMOKE_TEST "Build a host-only LVGL widget-factory render smoke test" OFF)
if(RING_UI_BUILD_SMOKE_TEST)
  enable_testing()
  # The test links the real widget registry (framework/ui/src/widget.c) plus
  # the SDK resource helpers, so the dlopened module binds against genuine
  # registry/mount behavior. ENABLE_EXPORTS makes those symbols visible to
  # the dlopened module, exactly like the production zero3-ui host.
  add_executable(entity-ui-ring-render tests/ring_render.c
    "${CMAKE_CURRENT_SOURCE_DIR}/../../framework/ui/src/widget.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/../../framework/ui/src/i18n.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/../../sdk/src/serialization/types.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/../../sdk/src/serialization/resource.c")
  target_link_libraries(entity-ui-ring-render PRIVATE Zero3::FullLVGL ${CMAKE_DL_LIBS} m)
  target_include_directories(entity-ui-ring-render PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/include"
    "${CMAKE_CURRENT_SOURCE_DIR}/../../sdk/include"
    "${CMAKE_CURRENT_SOURCE_DIR}/../../framework/ui/include")
  set_target_properties(entity-ui-ring-render PROPERTIES ENABLE_EXPORTS ON)
  target_compile_definitions(entity-ui-ring-render PRIVATE LV_LVGL_H_INCLUDE_SIMPLE)
  target_compile_options(entity-ui-ring-render PRIVATE -Wall -Wextra -Werror -Wpedantic -UNDEBUG)
  file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/rendered")
  add_test(NAME entity_ui_ring_factory_render
    COMMAND entity-ui-ring-render $<TARGET_FILE:entity-ui-ring>
      "${CMAKE_CURRENT_BINARY_DIR}/rendered")
endif()
