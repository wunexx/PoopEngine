cmake_minimum_required(VERSION 3.30)

set(CMAKE_TOOLCHAIN_FILE "${CMAKE_CURRENT_SOURCE_DIR}/vcpkg/scripts/buildsystems/vcpkg.cmake"
    CACHE STRING "Vcpkg toolchain file")

project(PoopEngine VERSION 0.1)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED True)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

find_package(SDL3 CONFIG REQUIRED)
find_package(SDL3_ttf CONFIG REQUIRED)
find_package(box2d CONFIG REQUIRED)
find_package(Lua REQUIRED)
find_package(sol2 CONFIG REQUIRED)

file(GLOB_RECURSE CORE_SOURCES CONFIGURE_DEPENDS src/*.cpp src/*.h)
list(REMOVE_ITEM CORE_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/src/main.cpp)

add_library(PoopEngineCore STATIC ${CORE_SOURCES})
target_include_directories(PoopEngineCore PUBLIC src ${LUA_INCLUDE_DIR})
target_link_libraries(PoopEngineCore PUBLIC SDL3::SDL3 SDL3_ttf::SDL3_ttf box2d::box2d sol2::sol2 ${LUA_LIBRARIES})
target_compile_definitions(PoopEngineCore PUBLIC SOL_ALL_SAFETIES_ON=1 SOL_PRINT_ERRORS=0)

add_executable(PoopEngine src/main.cpp)
target_link_libraries(PoopEngine PRIVATE PoopEngineCore)

set(POOP_GAME "" CACHE STRING "Game folder in games/ to build")

if(NOT POOP_GAME)
    message(FATAL_ERROR "POOP_GAME is not set, pick a game with -DPOOP_GAME=<folder in games/>")
endif()
if(NOT IS_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/games/${POOP_GAME})
    message(FATAL_ERROR "POOP_GAME: games/${POOP_GAME} does not exist")
endif()

set(POOP_DIST_DIR ${CMAKE_BINARY_DIR}/dist)
if(DEFINED POOP_DIST_GAME AND NOT POOP_DIST_GAME STREQUAL POOP_GAME)
    file(REMOVE_RECURSE ${POOP_DIST_DIR})
endif()
set(POOP_DIST_GAME ${POOP_GAME} CACHE INTERNAL "Game currently in the dist folder")

target_compile_definitions(PoopEngine PRIVATE POOP_GAME="${POOP_GAME}")
set_target_properties(PoopEngine PROPERTIES
    OUTPUT_NAME ${POOP_GAME}
    RUNTIME_OUTPUT_DIRECTORY ${POOP_DIST_DIR}
    PDB_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/symbols)

set(SCRIPTS_OUTPUT_DIR $<TARGET_FILE_DIR:PoopEngine>/scripts)

add_custom_target(PoopEngineScripts ALL
    COMMAND ${CMAKE_COMMAND} -E rm -rf ${SCRIPTS_OUTPUT_DIR}
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        ${CMAKE_CURRENT_SOURCE_DIR}/games/${POOP_GAME} ${SCRIPTS_OUTPUT_DIR})
add_dependencies(PoopEngine PoopEngineScripts)
