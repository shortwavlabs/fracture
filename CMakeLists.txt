cmake_minimum_required(VERSION 3.22)

# Apple Silicon first (P0). Override on the command line for other targets.
set(CMAKE_OSX_ARCHITECTURES "arm64" CACHE STRING "macOS architectures")
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Oldest macOS the build runs on")

project(FRACTURE VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif()

option(FRACTURE_BUILD_PLUGIN "Build the JUCE plug-in and standalone app" ON)
option(FRACTURE_BUILD_TESTS "Build the oracle and engine tests" ON)

# --- Upstream Beads DSP (vendored byte-identical, see third_party/eurorack/UPSTREAM.md)

set(UPSTREAM_DIR ${CMAKE_CURRENT_SOURCE_DIR}/third_party/eurorack)
set(BEADS_SOURCES
    beads/dsp/processor.cc
    beads/dsp/delay_clock.cc
    beads/dsp/delay_controller.cc
    beads/dsp/trigger_generator.cc
    beads/dsp/mu_law.cc
    beads/resources.cc
    stmlib/dsp/units.cc)
list(TRANSFORM BEADS_SOURCES PREPEND ${UPSTREAM_DIR}/)

function(fracture_upstream_settings target)
    # TEST selects stmlib's portable C paths instead of ARM inline assembly,
    # as upstream's desktop test makefile does. Upstream warnings are not ours.
    target_compile_definitions(${target} PUBLIC TEST)
    target_compile_options(${target} PRIVATE -w)
    set_target_properties(${target} PROPERTIES POSITION_INDEPENDENT_CODE ON)
endfunction()

# Unmodified upstream: the oracle.
add_library(beads_pristine STATIC ${BEADS_SOURCES} ${UPSTREAM_DIR}/stmlib/utils/random.cc)
target_include_directories(beads_pristine SYSTEM PUBLIC ${UPSTREAM_DIR})
fracture_upstream_settings(beads_pristine)

# Upstream plus the overlay in src/engine/overlay, which shadows the patched
# headers. The overlay directory is the complete list of modified upstream files.
add_library(beads_overlay STATIC ${BEADS_SOURCES}
    ${CMAKE_CURRENT_SOURCE_DIR}/src/engine/overlay/stmlib/utils/random.cc)
target_include_directories(beads_overlay BEFORE PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src/engine/overlay)
target_include_directories(beads_overlay SYSTEM PUBLIC ${UPSTREAM_DIR})
fracture_upstream_settings(beads_overlay)

# --- FRACTURE engine (no JUCE)

add_library(fracture_engine STATIC src/engine/beads_core.cpp src/engine/engine.cpp)
target_include_directories(fracture_engine PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src/engine)
target_link_libraries(fracture_engine PUBLIC beads_overlay)
set_target_properties(fracture_engine PROPERTIES POSITION_INDEPENDENT_CODE ON)

# --- Tests

if(FRACTURE_BUILD_TESTS)
    enable_testing()
    add_executable(beads_oracle tests/beads_oracle.cpp)
    target_link_libraries(beads_oracle PRIVATE beads_pristine)
    target_include_directories(beads_oracle PRIVATE tests)

    add_executable(fracture_tests tests/engine_tests.cpp)
    target_link_libraries(fracture_tests PRIVATE fracture_engine)
    target_include_directories(fracture_tests PRIVATE tests)
    # Assertions stay on in every build type.
    target_compile_options(fracture_tests PRIVATE -UNDEBUG)
    target_compile_options(beads_oracle PRIVATE -UNDEBUG)

    set(ORACLE_DIR ${CMAKE_CURRENT_BINARY_DIR}/oracle)
    add_test(NAME oracle_render COMMAND beads_oracle ${ORACLE_DIR})
    add_test(NAME engine_tests COMMAND fracture_tests ${ORACLE_DIR})
    set_tests_properties(engine_tests PROPERTIES DEPENDS oracle_render)

    # The approved P0 sound, as digests of host-rate engine renders. Exact only
    # for the toolchain that wrote them; any other reports "not compared" (3),
    # which CTest shows as skipped, never as passed.
    add_executable(fracture_p0_reference tests/p0_reference.cpp)
    target_link_libraries(fracture_p0_reference PRIVATE fracture_engine)
    target_include_directories(fracture_p0_reference PRIVATE tests)
    add_test(NAME p0_reference COMMAND fracture_p0_reference check
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/p0-reference.txt)
    set_tests_properties(p0_reference PROPERTIES SKIP_RETURN_CODE 3)
endif()

# --- JUCE plug-in

if(FRACTURE_BUILD_PLUGIN)
    add_subdirectory(third_party/JUCE EXCLUDE_FROM_ALL)

    juce_add_plugin(Fracture
        COMPANY_NAME "Shortwav Labs"
        BUNDLE_ID com.shortwavlabs.fracture
        PLUGIN_MANUFACTURER_CODE SwLb
        PLUGIN_CODE Frct
        FORMATS Standalone AU VST3
        PRODUCT_NAME "FRACTURE"
        IS_SYNTH FALSE
        NEEDS_MIDI_INPUT FALSE
        NEEDS_MIDI_OUTPUT FALSE
        IS_MIDI_EFFECT FALSE
        EDITOR_WANTS_KEYBOARD_FOCUS FALSE
        AU_MAIN_TYPE kAudioUnitType_Effect
        VST3_CATEGORIES Fx Delay
        MICROPHONE_PERMISSION_ENABLED TRUE
        MICROPHONE_PERMISSION_TEXT "FRACTURE processes the audio from your interface input."
        COPY_PLUGIN_AFTER_BUILD FALSE)

    target_sources(Fracture PRIVATE
        src/plugin/PluginProcessor.cpp
        src/plugin/PluginEditor.cpp)
    target_include_directories(Fracture PRIVATE src/plugin)

    target_compile_definitions(Fracture PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0)

    target_link_libraries(Fracture
        PRIVATE
            fracture_engine
            juce::juce_audio_utils
        PUBLIC
            juce::juce_recommended_config_flags
            juce::juce_recommended_lto_flags
            juce::juce_recommended_warning_flags)

    if(FRACTURE_BUILD_TESTS)
        # Headless plug-in checks: layouts, state, audio-thread allocations, editor snapshot.
        add_executable(fracture_plugin_tests tests/plugin_tests.cpp)
        target_link_libraries(fracture_plugin_tests PRIVATE Fracture fracture_engine)
        # Compile with the shared-code target's exact JUCE configuration (no second copy of JUCE).
        target_include_directories(fracture_plugin_tests PRIVATE
            $<TARGET_PROPERTY:Fracture,INCLUDE_DIRECTORIES>)
        target_compile_definitions(fracture_plugin_tests PRIVATE
            $<TARGET_PROPERTY:Fracture,COMPILE_DEFINITIONS>)
        target_compile_options(fracture_plugin_tests PRIVATE -UNDEBUG)
        target_compile_definitions(fracture_plugin_tests PRIVATE
            FRACTURE_FIXTURES_DIR="${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures")
        add_test(NAME plugin_tests COMMAND fracture_plugin_tests
            ${CMAKE_CURRENT_BINARY_DIR}/fracture_editor.png)
    endif()
endif()
