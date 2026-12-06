# Steinberg's VST3 validator alone (the SDK builds it even with the hosting examples, which want gtkmm, off). Linux or MinGW.
cmake_minimum_required(VERSION 3.20)
project(vst3validator CXX)
set(CMAKE_CXX_STANDARD 17)
set(SDK ${CMAKE_CURRENT_SOURCE_DIR}/../../third_party/vst3sdk)
set(SMTG_ENABLE_VST3_PLUGIN_EXAMPLES OFF CACHE BOOL "" FORCE)
set(SMTG_ENABLE_VST3_HOSTING_EXAMPLES OFF CACHE BOOL "" FORCE)
set(SMTG_ENABLE_VSTGUI_SUPPORT OFF CACHE BOOL "" FORCE)
set(SMTG_CREATE_PLUGIN_LINK OFF CACHE BOOL "" FORCE)
set(SMTG_RUN_VST_VALIDATOR OFF CACHE BOOL "" FORCE)
add_subdirectory(${SDK} vst3sdk)
if(MINGW)
  target_link_options(validator PRIVATE -municode)   # wmain
endif()
