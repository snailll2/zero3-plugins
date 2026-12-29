# Target development dependencies for standalone (`z3 build`) builds.
# monitoring-dashboard needs the exact Full LVGL SDK exported by the target product
# build (LVGL headers/config/library and z3/lvgl_target_id.h).
if(NOT Z3_FULL_LVGL_SDK_DIR AND DEFINED ENV{Z3_FULL_LVGL_SDK_DIR})
  set(Z3_FULL_LVGL_SDK_DIR "$ENV{Z3_FULL_LVGL_SDK_DIR}")
endif()
if(NOT Z3_FULL_LVGL_SDK_DIR AND Z3_TARGET_DEPS)
  set(Z3_FULL_LVGL_SDK_DIR "${Z3_TARGET_DEPS}/full-lvgl")
endif()
if(NOT Z3_FULL_LVGL_SDK_DIR)
  get_filename_component(_z3_platform_root "${CMAKE_CURRENT_LIST_DIR}/../../.." ABSOLUTE)
  if(NOT EXISTS "${_z3_platform_root}/sdk/targets/linux-aarch64" AND DEFINED SDK_ROOT AND EXISTS "${SDK_ROOT}/../sdk/targets/linux-aarch64")
    get_filename_component(_z3_platform_root "${SDK_ROOT}/.." ABSOLUTE)
  endif()
  if(CMAKE_CROSSCOMPILING)
    set(Z3_FULL_LVGL_SDK_DIR "${_z3_platform_root}/sdk/targets/zero3-linux-arm/full-lvgl")
  else()
    set(Z3_FULL_LVGL_SDK_DIR "${_z3_platform_root}/sdk/targets/linux-aarch64/full-lvgl")
  endif()
endif()
if(NOT Z3_FULL_LVGL_SDK_DIR)
  message(FATAL_ERROR "monitoring-dashboard: set Z3_FULL_LVGL_SDK_DIR to the exact Full LVGL SDK export from the target product build")
endif()
# Cross toolchains set FIND_ROOT_PATH_MODE_PACKAGE ONLY, which relocates and
# otherwise drops find_package PATHS: register the SDK dir as a search root.
list(APPEND CMAKE_FIND_ROOT_PATH "${Z3_FULL_LVGL_SDK_DIR}")
find_package(Zero3FullLVGL CONFIG REQUIRED PATHS "${Z3_FULL_LVGL_SDK_DIR}" NO_DEFAULT_PATH)
target_link_libraries(${Z3_PLUGIN_TARGET} PRIVATE Zero3::FullLVGL m)
# The device runtime already provides liblvgl.so.9; never bake the build
# machine's Full LVGL SDK path into the package RUNPATH.
if(TARGET ${Z3_PLUGIN_TARGET})
  set_target_properties(${Z3_PLUGIN_TARGET} PROPERTIES SKIP_BUILD_RPATH TRUE)
endif()
