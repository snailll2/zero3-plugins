# Standalone (`z3 build`) dependencies for the AI Plan data module.
# The workspace root next to the module directories carries the shared
# history codec header (include/) and the HTML embedding tool (tools/embed.py);
# online_page.h is generated from web/online.html at build time.
get_filename_component(_ws "${Z3_PLUGIN_SOURCE_DIR}/.." ABSOLUTE)
if(NOT EXISTS "${_ws}/include/history_codec.h" AND DEFINED SDK_ROOT AND EXISTS "${SDK_ROOT}/../plugins/ai-plan-monitor/include/history_codec.h")
  get_filename_component(_ws "${SDK_ROOT}/../plugins/ai-plan-monitor" ABSOLUTE)
endif()
if(NOT EXISTS "${_ws}/include/history_codec.h" OR NOT EXISTS "${_ws}/tools/embed.py")
  message(FATAL_ERROR "ai-plan-data: workspace include/ and tools/ not found at ${_ws}")
endif()
find_package(Python3 COMPONENTS Interpreter REQUIRED)
set(_gen "${CMAKE_CURRENT_BINARY_DIR}/z3-generated")
file(MAKE_DIRECTORY "${_gen}")
add_custom_command(
  OUTPUT "${_gen}/online_page.h"
  COMMAND "${Python3_EXECUTABLE}" "${_ws}/tools/embed.py"
          "${Z3_PLUGIN_SOURCE_DIR}/web/online.html" "${_gen}/online_page.h"
  DEPENDS "${Z3_PLUGIN_SOURCE_DIR}/web/online.html" "${_ws}/tools/embed.py"
  VERBATIM)
target_sources(${Z3_PLUGIN_TARGET} PRIVATE "${_gen}/online_page.h")
target_include_directories(${Z3_PLUGIN_TARGET} PRIVATE "${_ws}/include" "${_gen}")
