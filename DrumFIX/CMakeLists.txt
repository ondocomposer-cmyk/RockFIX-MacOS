cmake_minimum_required(VERSION 3.22)

if(APPLE)
    if(NOT DEFINED CMAKE_OSX_DEPLOYMENT_TARGET)
        set(CMAKE_OSX_DEPLOYMENT_TARGET "10.15" CACHE STRING "macOS minimum deployment target")
    endif()
    if(NOT DEFINED CMAKE_OSX_ARCHITECTURES)
        set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "macOS Universal Binary architectures")
    endif()
endif()

project(DrumFIX VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(NOT TARGET juce::juce_core)
    if(DEFINED ROCKFIX_JUCE_DIR AND EXISTS "${ROCKFIX_JUCE_DIR}/CMakeLists.txt")
        add_subdirectory("${ROCKFIX_JUCE_DIR}" JUCE EXCLUDE_FROM_ALL)
    elseif(DEFINED ENV{JUCE_DIR} AND EXISTS "$ENV{JUCE_DIR}/CMakeLists.txt")
        add_subdirectory("$ENV{JUCE_DIR}" JUCE EXCLUDE_FROM_ALL)
    elseif(EXISTS "D:/JUCE/CMakeLists.txt")
        message(STATUS "Using local JUCE from D:/JUCE")
        add_subdirectory("D:/JUCE" JUCE EXCLUDE_FROM_ALL)
    elseif(EXISTS "C:/JUCE/CMakeLists.txt")
        add_subdirectory("C:/JUCE" JUCE EXCLUDE_FROM_ALL)
    elseif(EXISTS "${CMAKE_CURRENT_LIST_DIR}/../JUCE/CMakeLists.txt")
        add_subdirectory("${CMAKE_CURRENT_LIST_DIR}/../JUCE" JUCE EXCLUDE_FROM_ALL)
    elseif(EXISTS "$ENV{HOME}/JUCE/CMakeLists.txt")
        add_subdirectory("$ENV{HOME}/JUCE" JUCE EXCLUDE_FROM_ALL)
    else()
        find_package(JUCE CONFIG QUIET)
        if(NOT TARGET juce::juce_core)
            include(FetchContent)
            message(STATUS "Fetching JUCE 8.0.4...")
            FetchContent_Declare(
                JUCE
                GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
                GIT_TAG 8.0.4
                GIT_SHALLOW TRUE
            )
            FetchContent_MakeAvailable(JUCE)
        endif()
    endif()
endif()

if(APPLE)
    set(ROCKFIX_PLUGIN_FORMATS VST3 AU Standalone)
else()
    set(ROCKFIX_PLUGIN_FORMATS VST3 Standalone)
endif()

juce_add_plugin(DrumFIX
    COMPANY_NAME "ASANOV-SOUND"
    BUNDLE_ID "ru.asanovsound.rockfix.drum"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    PLUGIN_MANUFACTURER_CODE Asan
    PLUGIN_CODE Dmfx
    FORMATS ${ROCKFIX_PLUGIN_FORMATS}
    PRODUCT_NAME "RockFIX Drum"
)

file(GLOB_RECURSE DRUMFIX_SOURCES CONFIGURE_DEPENDS
    Source/*.h
    Source/*.cpp
)

target_sources(DrumFIX PRIVATE
    ${DRUMFIX_SOURCES}
)

target_include_directories(DrumFIX PRIVATE
    Source
    ../Shared
    Source/Common
    Source/UI
    Source/SubPlugins/KickFixer
    Source/SubPlugins/SnareFix
    Source/SubPlugins/HatFix
    Source/SubPlugins/OverFix
    Source/SubPlugins/RoomFix
    Source/SubPlugins/TomFix
    Source/SubPlugins/DrumBusFix
)

target_compile_definitions(DrumFIX PRIVATE
    DRUMFIX_CONTAINER=1
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
)

target_compile_options(DrumFIX PRIVATE
    $<$<CXX_COMPILER_ID:MSVC>:/utf-8>
    $<$<CXX_COMPILER_ID:GNU>:-finput-charset=utf-8>
    $<$<CXX_COMPILER_ID:GNU>:-fexec-charset=utf-8>
)

target_link_libraries(DrumFIX PRIVATE
    juce::juce_audio_basics
    juce::juce_audio_devices
    juce::juce_audio_formats
    juce::juce_audio_processors
    juce::juce_audio_utils
    juce::juce_core
    juce::juce_data_structures
    juce::juce_dsp
    juce::juce_events
    juce::juce_graphics
    juce::juce_gui_basics
    juce::juce_gui_extra
    PUBLIC
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags
    juce::juce_recommended_warning_flags
)

if(WIN32)
    set(WIN_LIBS
        imm32 d2d1 d3d11 dxgi dcomp version shlwapi comctl32 ole32 uuid shell32
        windowscodecs oleaut32 ws2_32 wininet winmm dwmapi dbghelp sapi dxguid
        ksuser ksguid
    )
    target_link_libraries(DrumFIX PRIVATE ${WIN_LIBS})

    foreach(target DrumFIX DrumFIX_VST3 DrumFIX_Standalone)
        if(TARGET ${target})
            target_link_libraries(${target} PRIVATE ${WIN_LIBS})
            target_link_options(${target} PRIVATE -static)
        endif()
    endforeach()
endif()
