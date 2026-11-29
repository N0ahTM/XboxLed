cmake_minimum_required(VERSION 3.28)

# The version comes from the newest release tag (vX.Y.Z), so it is defined in exactly one place.
find_package(Git QUIET)
if (Git_FOUND)
  execute_process(COMMAND ${GIT_EXECUTABLE} describe --tags --abbrev=0 --match=v[0-9]*
                  WORKING_DIRECTORY ${CMAKE_CURRENT_LIST_DIR}
                  OUTPUT_VARIABLE GIT_VERSION_TAG
                  OUTPUT_STRIP_TRAILING_WHITESPACE
                  ERROR_QUIET)
endif()

if (GIT_VERSION_TAG MATCHES "^v([0-9]+\\.[0-9]+\\.[0-9]+)$")
  set(XBOXLED_VERSION ${CMAKE_MATCH_1})
else()
  set(XBOXLED_VERSION "0.0.1")
endif()

project(XboxLed
        VERSION ${XBOXLED_VERSION}
        DESCRIPTION "Turns the glowing Xbox button of Xbox controllers off"
        HOMEPAGE_URL "https://github.com/N0ahTM/XboxLed"
        LANGUAGES CXX RC)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Static runtime: the executable runs without the Visual C++ redistributable.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

configure_file(Resources/XboxLed.rc.in ${CMAKE_CURRENT_BINARY_DIR}/XboxLed.rc @ONLY)

# WIN32 subsystem: no console window appears when Windows starts the program at sign-in.
add_executable(xboxled WIN32
               Source/Main.cpp
               ${CMAKE_CURRENT_BINARY_DIR}/XboxLed.rc)
target_sources(xboxled PRIVATE
               FILE_SET CXX_MODULES FILES
                 Interface/XboxLed/Win32Handle.ixx
                 Interface/XboxLed/DeviceArrival.ixx
                 Interface/XboxLed/Gip.ixx)

target_compile_definitions(xboxled PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
target_compile_options(xboxled PRIVATE /W4 /utf-8)
target_link_options(xboxled PRIVATE /ENTRY:mainCRTStartup)
target_link_libraries(xboxled PRIVATE cfgmgr32)

message(STATUS "XboxLed version: ${PROJECT_VERSION}")
