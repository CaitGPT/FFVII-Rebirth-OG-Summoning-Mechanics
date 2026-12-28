cmake_minimum_required(VERSION 3.22)
# OG Summoning Mechanics. Use Build.ps1. MOD_BASE: the Rebirth mod base, compiled into the DLL.
project(OGSummoningMechanics LANGUAGES CXX)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded")
add_subdirectory("${MOD_BASE}" modbase EXCLUDE_FROM_ALL)
add_library(OGSummoningMechanics SHARED "src/dllmain.cpp")
target_link_libraries(OGSummoningMechanics PRIVATE rebirth_mod_base)
target_compile_options(OGSummoningMechanics PRIVATE /W3)
set_target_properties(OGSummoningMechanics PROPERTIES OUTPUT_NAME "OGSummoningMechanics.mod")
rebirth_relink_helper(OGSummoningMechanics)   # OGSummoningMechanics-reLink.dll: reLink starts the mod through it
