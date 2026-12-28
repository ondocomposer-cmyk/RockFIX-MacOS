cmake_minimum_required(VERSION 3.22)

# ==============================================================================
# 1. ПЕРЕМЕННЫЕ ПЛАГИНА (ASANOV-SOUND.RU FIX SERIES)
# ==============================================================================
set(SET_PLUGIN_NAME "OthersFIX")
set(SET_PLUGIN_CODE "Othx")
set(SET_PLUGIN_DESC "OthersFIX - ASANOV-SOUND.RU Audio Suite")
set(SET_PLUGIN_MANUFACTURER "ASANOV-SOUND.RU")
set(SET_PLUGIN_MANUFACTURER_CODE "Asnd")

if(APPLE)
    if(NOT DEFINED CMAKE_OSX_DEPLOYMENT_TARGET)
        set(CMAKE_OSX_DEPLOYMENT_TARGET "10.15" CACHE STRING "macOS minimum deployment target")
    endif()
    if(NOT DEFINED CMAKE_OSX_ARCHITECTURES)
        set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "macOS Universal Binary architectures")
    endif()
endif()

project(${SET_PLUGIN_NAME} VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# ==============================================================================
# 2. ПОДКЛЮЧЕНИЕ JUCE
# ==============================================================================
if(NOT TARGET juce::juce_core)
    if(DEFINED ROCKFIX_JUCE_DIR AND EXISTS "${ROCKFIX_JUCE_DIR}/CMakeLists.txt")
        add_subdirectory("${ROCKFIX_JUCE_DIR}" JUCE EXCLUDE_FROM_ALL)
    elseif(DEFINED ENV{JUCE_DIR} AND EXISTS "$ENV{JUCE_DIR}/CMakeLists.txt")
        add_subdirectory("$ENV{JUCE_DIR}" JUCE EXCLUDE_FROM_ALL)
    elseif(EXISTS "D:/JUCE/CMakeLists.txt")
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

# ==============================================================================
# 3. ДЕКЛАРАЦИЯ ПЛАГИНА JUCE
# ==============================================================================
juce_add_plugin("${SET_PLUGIN_NAME}"
    COMPANY_NAME "${SET_PLUGIN_MANUFACTURER}"
    BUNDLE_ID "ru.asanovsound.rockfix.others"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    PLUGIN_MANUFACTURER_CODE ${SET_PLUGIN_MANUFACTURER_CODE}
    PLUGIN_CODE ${SET_PLUGIN_CODE}
    FORMATS ${ROCKFIX_PLUGIN_FORMATS}
    PRODUCT_NAME "RockFIX Others"
    DESCRIPTION "${SET_PLUGIN_DESC}"
)

# ==============================================================================
# 4. СБОР ИСХОДНЫХ ФАЙЛОВ
# ==============================================================================
file(GLOB_RECURSE Plugin_Sources CONFIGURE_DEPENDS
    "Source/*.cpp"
    "Source/*.h"
)

target_sources("${SET_PLUGIN_NAME}" PRIVATE ${Plugin_Sources})

# ==============================================================================
# 5. ДИРЕКТОРИИ ВКЛЮЧЕНИЯ И ОПРЕДЕЛЕНИЯ
# ==============================================================================
target_include_directories("${SET_PLUGIN_NAME}" PRIVATE
    Source
    ../Shared
    Source/Common
    Source/DSP
    Source/UI
)

target_compile_definitions("${SET_PLUGIN_NAME}" PRIVATE
    OTHERSFIX_PLUGIN=1
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
)

# ==============================================================================
# 6. МОДУЛИ JUCE И БИБЛИОТЕКИ СИСТЕМЫ
# ==============================================================================
target_link_libraries("${SET_PLUGIN_NAME}" PRIVATE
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

# ==============================================================================
# 7. ОПТИМИЗАЦИЯ И СИСТЕМНЫЕ БИБЛИОТЕКИ WINDOWS
# ==============================================================================
if(MSVC)
    target_compile_options("${SET_PLUGIN_NAME}" PRIVATE
        /utf-8 /O2 /fp:fast /W3 /MP
    )
elseif(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    target_compile_options("${SET_PLUGIN_NAME}" PRIVATE
        -O3 -ffast-math -Wall -Wno-deprecated-declarations -Wno-pedantic
        -finput-charset=utf-8 -fexec-charset=utf-8
    )
else()
    target_compile_options("${SET_PLUGIN_NAME}" PRIVATE
        -O3 -ffast-math -fno-finite-math-only -Wall -Wno-deprecated-declarations -Wno-pedantic
    )
endif()

if(WIN32)
    set(WIN_LIBS
        imm32 d2d1 d3d11 dxgi dcomp version shlwapi comctl32 ole32 uuid shell32
        windowscodecs oleaut32 ws2_32 wininet winmm dwmapi dbghelp sapi dxguid
        ksuser ksguid
    )
    target_link_libraries("${SET_PLUGIN_NAME}" PRIVATE ${WIN_LIBS})

    foreach(target "${SET_PLUGIN_NAME}" "${SET_PLUGIN_NAME}_VST3" "${SET_PLUGIN_NAME}_Standalone")
        if(TARGET ${target})
            target_link_libraries(${target} PRIVATE ${WIN_LIBS})
            target_link_options(${target} PRIVATE -static)
        endif()
    endforeach()
endif()
