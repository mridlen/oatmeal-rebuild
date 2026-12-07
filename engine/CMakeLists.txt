cmake_minimum_required(VERSION 3.20)
project(oatmeal_engine CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)   # everything may end up in a plugin module
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()
# x86-64: SSE3 for fisttp, so the many truncating long double -> int conversions (the original's _ftol) don't switch
# the x87 rounding mode twice each (fnstcw/fldcw stalls); results are identical. Every x86-64 CPU since ~2005 has it,
# and Apple's x86_64 target already does.
option(OAT_SSE3 "x86-64: build with -msse3" ON)
if(OAT_SSE3 AND NOT APPLE AND CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|AMD64|amd64)$")
  add_compile_options(-msse3)
endif()

add_library(oatmeal_engine STATIC src/wavetables.cpp src/fftreal.cpp src/oscillator.cpp)
target_include_directories(oatmeal_engine PUBLIC src)

add_executable(osc_vs_dll tests/osc_vs_dll.cpp)
target_link_libraries(osc_vs_dll oatmeal_engine)

target_sources(oatmeal_engine PRIVATE src/envelope.cpp)
add_executable(env_vs_dll tests/env_vs_dll.cpp)
target_link_libraries(env_vs_dll oatmeal_engine)

target_sources(oatmeal_engine PRIVATE src/lfo.cpp src/patch.cpp src/voice.cpp src/noise.cpp src/voicemanager.cpp src/notehandler.cpp src/filter.cpp src/effects.cpp)
add_executable(voice_vs_dll tests/voice_vs_dll.cpp)
target_link_libraries(voice_vs_dll oatmeal_engine)

target_sources(oatmeal_engine PRIVATE src/preset.cpp src/synth.cpp src/param.cpp src/random_patch.cpp)
add_executable(preset_vs_dll tests/preset_vs_dll.cpp)
target_link_libraries(preset_vs_dll oatmeal_engine)
add_executable(param_vs_dll tests/param_vs_dll.cpp)
target_link_libraries(param_vs_dll oatmeal_engine)
add_executable(oatpreset tools/oatpreset.cpp)
target_link_libraries(oatpreset oatmeal_engine)
add_executable(oatrender tools/oatrender.cpp)
target_link_libraries(oatrender oatmeal_engine)

# CLAP plugin (phase 8): build/Oatmeal64.clap
set_target_properties(oatmeal_engine PROPERTIES POSITION_INDEPENDENT_CODE ON)
add_library(oatmeal_clap MODULE plugin/oatmeal_clap.cpp)
target_include_directories(oatmeal_clap PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../third_party/clap/include)
target_link_libraries(oatmeal_clap oatmeal_engine oatmeal_gui_native)
set_target_properties(oatmeal_clap PROPERTIES PREFIX "" OUTPUT_NAME "Oatmeal64" SUFFIX ".clap" CXX_VISIBILITY_PRESET hidden)
add_executable(clap_host_test plugin/clap_host_test.cpp)
target_include_directories(clap_host_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../third_party/clap/include)
target_link_libraries(clap_host_test ${CMAKE_DL_LIBS})

# GUI (phase 8): skin loader + editor, platform independent; libpng for the skin images (macOS has zlib but no libpng:
# a static one is built from source, without SIMD so one build serves both slices of a universal binary)
if(APPLE)
  enable_language(OBJCXX)
  include(FetchContent)
  set(PNG_SHARED OFF CACHE BOOL "" FORCE)
  set(PNG_STATIC ON CACHE BOOL "" FORCE)
  set(PNG_FRAMEWORK OFF CACHE BOOL "" FORCE)
  set(PNG_TESTS OFF CACHE BOOL "" FORCE)
  set(PNG_TOOLS OFF CACHE BOOL "" FORCE)
  set(PNG_HARDWARE_OPTIMIZATIONS OFF CACHE BOOL "" FORCE)
  set(SKIP_INSTALL_ALL ON CACHE BOOL "" FORCE)
  FetchContent_Declare(libpng GIT_REPOSITORY https://github.com/pnggroup/libpng.git GIT_TAG v1.6.44 GIT_SHALLOW TRUE)
  FetchContent_MakeAvailable(libpng)
  target_include_directories(png_static PUBLIC ${libpng_SOURCE_DIR} ${libpng_BINARY_DIR})
  add_library(PNG::PNG ALIAS png_static)
else()
  find_package(PNG REQUIRED)
endif()
add_library(oatmeal_gui STATIC gui/image.cpp gui/skin.cpp gui/editor.cpp)
set_target_properties(oatmeal_gui PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_link_libraries(oatmeal_gui PUBLIC oatmeal_engine PNG::PNG)
add_executable(oatgui_render tools/oatgui_render.cpp)
target_link_libraries(oatgui_render oatmeal_gui)
if(WIN32)   # MinGW-w64 (cmake/mingw64.cmake): x87 long double like the original; MSVC's is only double
  add_library(oatmeal_gui_native STATIC gui/window_win32.cpp gui/dialog_win32.cpp)
  target_link_libraries(oatmeal_gui_native PUBLIC oatmeal_gui comdlg32 user32 gdi32)
  # self-contained: no libstdc++ / libgcc / winpthread DLLs next to the plugin
  target_link_options(oatmeal_clap PRIVATE -static -static-libgcc -static-libstdc++)
  add_executable(clap_gui_test plugin/clap_gui_test.cpp)
  target_include_directories(clap_gui_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../third_party/clap/include)
  target_link_libraries(clap_gui_test oatmeal_gui user32 gdi32)
elseif(APPLE)
  add_library(oatmeal_gui_native STATIC gui/window_cocoa.mm gui/dialog_cocoa.mm)
  target_compile_options(oatmeal_gui_native PRIVATE -fobjc-arc)
  target_link_libraries(oatmeal_gui_native PUBLIC oatmeal_gui "-framework Cocoa")
  # CLAP on macOS is a bundle: Oatmeal64.clap/Contents/{MacOS/Oatmeal64, Resources}
  set_target_properties(oatmeal_clap PROPERTIES BUNDLE TRUE BUNDLE_EXTENSION clap SUFFIX ""
                        MACOSX_BUNDLE_GUI_IDENTIFIER org.oatmeal-rebuild.oatmeal.clap MACOSX_BUNDLE_BUNDLE_NAME Oatmeal64
                        MACOSX_BUNDLE_BUNDLE_VERSION 1.0.0 MACOSX_BUNDLE_SHORT_VERSION_STRING 1.0.0)
  add_executable(clap_gui_test plugin/clap_gui_test.cpp plugin/clap_gui_host_cocoa.mm)
  target_compile_options(clap_gui_test PRIVATE $<$<COMPILE_LANGUAGE:OBJCXX>:-fobjc-arc>)
  target_include_directories(clap_gui_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../third_party/clap/include)
  target_link_libraries(clap_gui_test oatmeal_gui "-framework Cocoa")
else()
  find_package(X11 REQUIRED)
  add_library(oatmeal_gui_native STATIC gui/window_x11.cpp gui/dialog_posix.cpp)
  set_target_properties(oatmeal_gui_native PROPERTIES POSITION_INDEPENDENT_CODE ON)
  target_link_libraries(oatmeal_gui_native PUBLIC oatmeal_gui X11::X11)
  add_executable(clap_gui_test plugin/clap_gui_test.cpp)
  target_include_directories(clap_gui_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../third_party/clap/include)
  target_link_libraries(clap_gui_test oatmeal_gui X11::X11 dl)
endif()
add_executable(random_vs_dll tests/random_vs_dll.cpp)
target_link_libraries(random_vs_dll oatmeal_engine)

# Self-contained VST3: the same plugin code with clap-wrapper's VST3 layer compiled in (no separate .clap at runtime).
# Output: <build>/Release/Oatmeal64.vst3/Contents/{x86_64-linux/Oatmeal64.so | x86_64-win/Oatmeal64.vst3}; build_plugin.sh
# adds Contents/Resources (bank + skins). -DOATMEAL_VST3=OFF to skip (needs ../third_party/{clap-wrapper, vst3sdk}).
option(OATMEAL_VST3 "Build the self-contained VST3" ON)
if(OATMEAL_VST3)
  set(TP ${CMAKE_CURRENT_SOURCE_DIR}/../third_party)
  set(CLAP_SDK_ROOT ${TP}/clap CACHE PATH "")
  set(VST3_SDK_ROOT ${TP}/vst3sdk CACHE PATH "")
  set(AUDIOUNIT_SDK_ROOT ${TP}/AudioUnitSDK CACHE PATH "")   # macOS AUv2 only (AudioUnitSDK-1.1.0)
  add_subdirectory(${TP}/clap-wrapper clap-wrapper EXCLUDE_FROM_ALL)
  add_library(oatmeal_vst3 MODULE plugin/oatmeal_clap.cpp)
  target_include_directories(oatmeal_vst3 PRIVATE ${TP}/clap/include)
  target_link_libraries(oatmeal_vst3 PRIVATE oatmeal_engine oatmeal_gui_native)
  set_target_properties(oatmeal_vst3 PROPERTIES CXX_VISIBILITY_PRESET hidden PREFIX "")
  # (no SINGLE_PLUGIN_TUID: the class ID derives from the CLAP id, as with the earlier stand-alone shim, so saved
  # projects keep finding the plugin)
  target_add_vst3_wrapper(TARGET oatmeal_vst3 OUTPUT_NAME Oatmeal64 WINDOWS_FOLDER_VST3 TRUE)
  # the wrapper uses this module's own clap_entry instead of searching the CLAP folders
  target_compile_definitions(clap-wrapper-shared-detail PRIVATE STATICALLY_LINKED_CLAP_ENTRY=1)
  if(WIN32)
    target_link_options(oatmeal_vst3 PRIVATE -static -static-libgcc -static-libstdc++)
  endif()
endif()

# Audio Unit (AUv2, macOS: GarageBand / Logic): the same plugin code with clap-wrapper's AUv2 layer (and the same
# statically linked clap_entry). Codes: type aumu (instrument), subtype Oatm, manufacturer Fzpz (registered with no
# one; Apple only asks for one upper-case letter). Output <build>/Oatmeal64.component; build_plugin.sh adds the bank
# and skins to Contents/Resources. Needs the VST3 block above (clap-wrapper); fetches Apple's AudioUnitSDK.
option(OATMEAL_AU "Build the Audio Unit (macOS)" ON)
if(APPLE AND OATMEAL_VST3 AND OATMEAL_AU)
  add_library(oatmeal_auv2 MODULE plugin/oatmeal_clap.cpp)
  target_include_directories(oatmeal_auv2 PRIVATE ${TP}/clap/include)
  target_link_libraries(oatmeal_auv2 PRIVATE oatmeal_engine oatmeal_gui_native)
  set_target_properties(oatmeal_auv2 PROPERTIES CXX_VISIBILITY_PRESET hidden)
  target_add_auv2_wrapper(TARGET oatmeal_auv2 OUTPUT_NAME "Oatmeal64" BUNDLE_IDENTIFIER "org.oatmeal-rebuild.oatmeal64"
    BUNDLE_VERSION "1.0.0" MANUFACTURER_NAME "Fuzzpilz" MANUFACTURER_CODE "Fzpz" SUBTYPE_CODE "Oatm"
    INSTRUMENT_TYPE "aumu")
  target_sources(oatmeal_auv2-build-helper PRIVATE plugin/au_helper_stubs.cpp)
  target_include_directories(oatmeal_auv2-build-helper PRIVATE ${TP}/clap/include ${TP}/clap-wrapper/src)
endif()
