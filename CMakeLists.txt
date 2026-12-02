cmake_minimum_required(VERSION 3.21)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64")
set(CMAKE_CXX_VISIBILITY_PRESET hidden)

project(MHOverlay VERSION 0.1.0)

file(GLOB_RECURSE SOURCES CONFIGURE_DEPENDS src/*.cpp)
add_library(${PROJECT_NAME} SHARED ${SOURCES})
target_include_directories(${PROJECT_NAME} PRIVATE src)

if (NOT DEFINED ENV{GEODE_SDK})
    message(FATAL_ERROR "Unable to find Geode SDK! Define the GEODE_SDK environment variable (Geode v6.0.0+, CLI 4.0.0+).")
endif()
add_subdirectory($ENV{GEODE_SDK} ${CMAKE_CURRENT_BINARY_DIR}/geode)

# Dear ImGui bridge for Cocos2d. matcool's `main` branch does not match current Cocos signatures;
# this fork's `geode` branch does (needs ImGui 1.92+). Once it builds, pin a commit hash instead of
# the branch name so the build is reproducible. Fallback: gh:matcool/gd-imgui-cocos#geode
set(IMGUI_VERSION "v1.92.5")
CPMAddPackage("gh:meticulousRose/gd-imgui-cocos#geode")
target_link_libraries(${PROJECT_NAME} imgui-cocos)

setup_geode_mod(${PROJECT_NAME})
