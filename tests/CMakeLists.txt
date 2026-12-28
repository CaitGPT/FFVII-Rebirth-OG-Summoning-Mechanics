cmake_minimum_required(VERSION 3.22)
# Offline tests for OG Summoning Mechanics; no running game needed. Use Run-Tests.ps1. MOD_BASE: the Rebirth mod base.
project(OGSummoningMechanicsTests LANGUAGES CXX)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded")
add_subdirectory("${MOD_BASE}" modbase EXCLUDE_FROM_ALL)
foreach(test logic_test sites_test find_test)
    add_executable(${test} ${test}.cpp)
    target_compile_features(${test} PRIVATE cxx_std_20)
    target_compile_options(${test} PRIVATE /W4 /permissive- /utf-8)
endforeach()
target_link_libraries(find_test PRIVATE rebirth_mod_base)
target_include_directories(find_test PRIVATE "${MOD_BASE}")
target_compile_definitions(logic_test PRIVATE
    SHIPPED_INI="${CMAKE_CURRENT_SOURCE_DIR}/../package/End/Mods/OGSummoningMechanics/OGSummoningMechanics.ini")
