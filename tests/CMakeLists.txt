cmake_minimum_required(VERSION 3.22)
# Offline tests for OG Summoning Mechanics; no running game or UE4SS needed. Use Run-Tests.ps1.
project(OGSummoningMechanicsTests LANGUAGES CXX)
foreach(test logic_test detour_test sites_test)
    add_executable(${test} ${test}.cpp)
    target_compile_features(${test} PRIVATE cxx_std_20)
    if(MSVC)
        target_compile_options(${test} PRIVATE /W4 /permissive- /utf-8)
    endif()
endforeach()
target_compile_definitions(logic_test PRIVATE
    SHIPPED_INI="${CMAKE_CURRENT_SOURCE_DIR}/../package/End/Mods/OGSummoningMechanics/OGSummoningMechanics.ini")
