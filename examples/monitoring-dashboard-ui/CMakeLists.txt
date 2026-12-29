cmake_minimum_required(VERSION 3.16)
project(monitoring_dashboard_native LANGUAGES C)
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

get_filename_component(_z3_platform_root "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
if(NOT Z3_FULL_LVGL_SDK_DIR)
  if(CMAKE_CROSSCOMPILING)
    set(_z3_default_full "${_z3_platform_root}/sdk/targets/zero3-linux-arm/full-lvgl")
  else()
    set(_z3_default_full "${_z3_platform_root}/sdk/targets/linux-aarch64/full-lvgl")
  endif()
  if(EXISTS "${_z3_default_full}/cmake/Zero3FullLVGL.cmake")
    set(Z3_FULL_LVGL_SDK_DIR "${_z3_default_full}")
  endif()
endif()
if(NOT Z3_FULL_LVGL_SDK_DIR)
  message(FATAL_ERROR "Set Z3_FULL_LVGL_SDK_DIR to the exact Full LVGL SDK exported by the target product build")
endif()
find_package(Zero3FullLVGL CONFIG REQUIRED PATHS "${Z3_FULL_LVGL_SDK_DIR}" NO_DEFAULT_PATH)

add_library(monitoring-dashboard-ui MODULE src/monitoring_dashboard.c)
set_target_properties(monitoring-dashboard-ui PROPERTIES
  PREFIX ""
  OUTPUT_NAME "monitoring-dashboard-ui"
  C_VISIBILITY_PRESET hidden
  C_STANDARD 11
  SKIP_BUILD_RPATH TRUE)
target_link_libraries(monitoring-dashboard-ui PRIVATE Zero3::FullLVGL m)
# The module follows the merged SDK contracts in the source checkout; the
# Full LVGL export carries the target LVGL headers and library only.
target_include_directories(monitoring-dashboard-ui PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../../sdk/include")
target_compile_options(monitoring-dashboard-ui PRIVATE -Wall -Wextra -Werror -Wpedantic)
target_link_options(monitoring-dashboard-ui PRIVATE "-Wl,--no-undefined")

find_package(Python3 3.9 REQUIRED COMPONENTS Interpreter)
add_custom_target(package-help
  COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tools/package.py" --help
  VERBATIM)

# SDK 2.0 declaration packaging: plugin.json generates the runtime manifest,
# signed UI settings/instance schema/preview and the preview component.
set(Z3_DEVICE_PLUGIN_SIGN_KEY "" CACHE FILEPATH "Offline trusted publisher key (optional)")
if(TARGET monitoring-dashboard-ui AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/plugin.json")
  include("${CMAKE_CURRENT_SOURCE_DIR}/../../sdk/cmake/Z3Declaration.cmake")
  z3_declare("${CMAKE_CURRENT_BINARY_DIR}/z3-declaration")
  set(_md_pkg "${CMAKE_CURRENT_BINARY_DIR}/monitoring-dashboard-ui.z3pkg")
  set(_md_sign "")
  set(_md_sign_dep)
  if(Z3_DEVICE_PLUGIN_SIGN_KEY)
    set(_md_sign --sign-key "${Z3_DEVICE_PLUGIN_SIGN_KEY}")
    set(_md_sign_dep "${Z3_DEVICE_PLUGIN_SIGN_KEY}")
  endif()
  add_custom_command(OUTPUT "${_md_pkg}"
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/../../tools/build-plugin-package.py"
      ${Z3_DECL_ID} ${Z3_DECL_VERSION} $<TARGET_FILE:monitoring-dashboard-ui> "${_md_pkg}"
      --manifest "${Z3_DECL_MANIFEST}" ${Z3_DECL_PACKAGE_ARGS} ${_md_sign}
    DEPENDS monitoring-dashboard-ui "${Z3_DECL_MANIFEST}" "${Z3_DECL_DEPS}"
      "${CMAKE_CURRENT_SOURCE_DIR}/../../tools/build-plugin-package.py" ${_md_sign_dep} VERBATIM)
  add_custom_target(monitoring-dashboard-ui_package DEPENDS "${_md_pkg}")
endif()

option(MONITORING_UI_BUILD_SMOKE_TEST "Build a host-only LVGL lifecycle/render smoke test" OFF)
if(MONITORING_UI_BUILD_SMOKE_TEST)
  enable_testing()
endif()
if(MONITORING_UI_BUILD_SMOKE_TEST)
  add_executable(monitoring-dashboard-ui-render tests/lvgl_render.c)
  target_link_libraries(monitoring-dashboard-ui-render PRIVATE Zero3::FullLVGL ${CMAKE_DL_LIBS} m)
  target_compile_options(monitoring-dashboard-ui-render PRIVATE -Wall -Wextra -Werror -Wpedantic -UNDEBUG)
endif()
if(MONITORING_UI_BUILD_SMOKE_TEST)
  file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/rendered")
  add_test(NAME monitoring_dashboard_framebuffer_render
    COMMAND monitoring-dashboard-ui-render $<TARGET_FILE:monitoring-dashboard-ui> "${CMAKE_CURRENT_BINARY_DIR}/rendered")
endif()
