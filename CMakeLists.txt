cmake_minimum_required(VERSION 3.20)
project(BatteryPercent LANGUAGES CXX RC)

if(NOT WIN32 OR NOT MSVC OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
    message(FATAL_ERROR "Build with the Windows x64 MSVC toolchain.")
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY MultiThreaded)
add_compile_options($<$<COMPILE_LANGUAGE:CXX>:/utf-8>)

add_library(BatteryText SHARED text.cpp text.def)
target_link_libraries(BatteryText PRIVATE windowsapp user32 ole32)

add_executable(BatteryPercent WIN32 start.cpp settings.cpp settings.rc)
target_link_libraries(BatteryPercent PRIVATE windowsapp user32 ole32 shell32 uuid)
add_dependencies(BatteryPercent BatteryText)
