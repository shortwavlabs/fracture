# SPDX-License-Identifier: AGPL-3.0-only
# Copyright 2026 Shortwav Labs
cmake_minimum_required(VERSION 3.22)

# macOS: Apple Silicon. Ignored on Windows and Linux (x86-64).
set(CMAKE_OSX_ARCHITECTURES "arm64" CACHE STRING "macOS architectures")
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Oldest macOS the build runs on")

project(FRACTURE VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif()

option(FRACTURE_BUILD_PLUGIN "Build the JUCE plug-in" ON)
option(FRACTURE_BUILD_TESTS "Build the oracle and engine tests" ON)
option(FRACTURE_WEB_EDITOR "Build the WebView editor (needs Node.js and npm); off: the native editor only" ON)
option(FRACTURE_FLAT_EDITOR "Build the flat editor, without the 3D pedal: a diagnostic and recovery fallback" OFF)
set(FRACTURE_RUNTIME_ASSETS "${CMAKE_CURRENT_SOURCE_DIR}/assets/pedal" CACHE PATH
    "Folder with the pedal's GLB, HDRI and light maps, pinned by packaging/production-assets.sha256 (assets/pedal/README.md)")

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
    if(MSVC)
        # M_PI for stmlib, and no-op GNU attributes (src/engine/compat).
        target_compile_definitions(${target} PUBLIC _USE_MATH_DEFINES)
        target_compile_options(${target} PUBLIC
            /FI${CMAKE_CURRENT_SOURCE_DIR}/src/engine/compat/msvc_upstream.h)
    endif()
endfunction()

# Unmodified upstream: the oracle. Its variable-length arrays and packed
# bitfields are GNU C++, so MSVC cannot build it (docs/P1-PLAN.md, A3).
if(NOT MSVC)
    add_library(beads_pristine STATIC ${BEADS_SOURCES} ${UPSTREAM_DIR}/stmlib/utils/random.cc)
    target_include_directories(beads_pristine SYSTEM PUBLIC ${UPSTREAM_DIR})
    fracture_upstream_settings(beads_pristine)
endif()

# Upstream plus the overlay in src/engine/overlay, which shadows the patched
# files. The overlay directory and the generated resources.cc below are the
# complete list of modified upstream files (docs/UPSTREAM-MODIFICATIONS.md).
set(OVERLAY_DIR ${CMAKE_CURRENT_SOURCE_DIR}/src/engine/overlay)
set(OVERLAY_SOURCES ${BEADS_SOURCES})
list(REMOVE_ITEM OVERLAY_SOURCES ${UPSTREAM_DIR}/beads/dsp/processor.cc
    ${UPSTREAM_DIR}/beads/dsp/delay_controller.cc
    ${UPSTREAM_DIR}/beads/dsp/trigger_generator.cc
    ${UPSTREAM_DIR}/beads/resources.cc)

# resources.cc (450 KB of tables) is patched at configure time rather than
# copied: its two empty, never-referenced pointer tables are zero-size arrays,
# which MSVC rejects. Each gets one null entry; nothing else changes.
file(READ ${UPSTREAM_DIR}/beads/resources.cc FRACTURE_RESOURCES)
foreach(table lookup_table_i16_table lookup_table_i8_table)
    string(FIND "${FRACTURE_RESOURCES}" "${table}[] = {\n};" found)
    if(found EQUAL -1)
        message(FATAL_ERROR "resources.cc: empty ${table} not found; the upstream file changed")
    endif()
    string(REPLACE "${table}[] = {\n};" "${table}[] = {\n  0,  // FRACTURE: MSVC has no zero-size arrays\n};"
        FRACTURE_RESOURCES "${FRACTURE_RESOURCES}")
endforeach()
set(generated ${CMAKE_CURRENT_BINARY_DIR}/fracture_overlay/beads/resources.cc)
file(WRITE ${generated}.new "${FRACTURE_RESOURCES}")
file(COPY_FILE ${generated}.new ${generated} ONLY_IF_DIFFERENT)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${UPSTREAM_DIR}/beads/resources.cc)

add_library(beads_overlay STATIC ${OVERLAY_SOURCES}
    ${OVERLAY_DIR}/beads/dsp/processor.cc
    ${OVERLAY_DIR}/beads/dsp/delay_controller.cc
    ${OVERLAY_DIR}/beads/dsp/trigger_generator.cc
    ${CMAKE_CURRENT_BINARY_DIR}/fracture_overlay/beads/resources.cc
    ${OVERLAY_DIR}/beads/gain_control.cc
    ${OVERLAY_DIR}/stmlib/utils/random.cc)
target_include_directories(beads_overlay BEFORE PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src/engine/overlay)
target_include_directories(beads_overlay SYSTEM PUBLIC ${UPSTREAM_DIR})
fracture_upstream_settings(beads_overlay)

# --- FRACTURE engine (no JUCE)

add_library(fracture_engine STATIC src/engine/beads_core.cpp src/engine/engine.cpp
    src/engine/input_stage.cpp)
target_include_directories(fracture_engine PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src/engine)
target_link_libraries(fracture_engine PUBLIC beads_overlay)
set_target_properties(fracture_engine PROPERTIES POSITION_INDEPENDENT_CODE ON)

# --- Tests

if(FRACTURE_BUILD_TESTS)
    enable_testing()
    if(TARGET beads_pristine)
        add_executable(beads_oracle tests/beads_oracle.cpp)
        target_link_libraries(beads_oracle PRIVATE beads_pristine)
        target_include_directories(beads_oracle PRIVATE tests)
        target_compile_options(beads_oracle PRIVATE -UNDEBUG)
    endif()

    add_executable(fracture_tests tests/engine_tests.cpp)
    target_link_libraries(fracture_tests PRIVATE fracture_engine)
    target_include_directories(fracture_tests PRIVATE tests)
    # Assertions stay on in every build type.
    target_compile_options(fracture_tests PRIVATE -UNDEBUG)

    # Without a local oracle (MSVC), FRACTURE_FOREIGN_ORACLE names renders made by
    # another platform's pristine build: the core is then measured against them,
    # not required to match bit for bit (docs/P1-PLAN.md, A3/A4).
    set(FRACTURE_FOREIGN_ORACLE "" CACHE PATH "Oracle renders from another platform")
    if(TARGET beads_oracle)
        set(ORACLE_DIR ${CMAKE_CURRENT_BINARY_DIR}/oracle)
        add_test(NAME oracle_render COMMAND beads_oracle ${ORACLE_DIR})
        add_test(NAME engine_tests COMMAND fracture_tests ${ORACLE_DIR})
        set_tests_properties(engine_tests PROPERTIES DEPENDS oracle_render)
    else()
        add_test(NAME engine_tests COMMAND fracture_tests --foreign ${FRACTURE_FOREIGN_ORACLE})
    endif()

    # AUTO GAIN: the overlay gain control against the unmodified upstream file
    # (GNU compilers only, like the oracle), behaviour and toggling.
    add_executable(fracture_input_stage_tests tests/input_stage_tests.cpp)
    target_link_libraries(fracture_input_stage_tests PRIVATE fracture_engine)
    target_compile_options(fracture_input_stage_tests PRIVATE -UNDEBUG)
    if(NOT MSVC)
        add_library(gain_control_pristine STATIC tests/gain_control_pristine.cpp)
        target_include_directories(gain_control_pristine PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}/tests/shims ${UPSTREAM_DIR})
        target_compile_definitions(gain_control_pristine PRIVATE TEST)
        target_compile_options(gain_control_pristine PRIVATE -w)
        target_link_libraries(fracture_input_stage_tests PRIVATE gain_control_pristine)
        target_include_directories(fracture_input_stage_tests PRIVATE tests)
        target_compile_definitions(fracture_input_stage_tests PRIVATE FRACTURE_HAVE_PRISTINE_GAIN=1)
    endif()
    add_test(NAME input_stage_tests COMMAND fracture_input_stage_tests)

    # The approved P0 sound, as digests of host-rate engine renders. Exact only
    # for the toolchain that wrote them; any other reports "not compared" (3),
    # which CTest shows as skipped, never as passed.
    add_executable(fracture_p0_reference tests/p0_reference.cpp)
    target_link_libraries(fracture_p0_reference PRIVATE fracture_engine)
    target_include_directories(fracture_p0_reference PRIVATE tests)
    # One digest file per CPU architecture (see tests/p0_reference.cpp).
    if(CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|AMD64|amd64)$")
        set(FRACTURE_P0_DIGESTS p0-reference-x86_64.txt)
    else()
        set(FRACTURE_P0_DIGESTS p0-reference.txt)
    endif()
    add_test(NAME p0_reference COMMAND fracture_p0_reference check
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/${FRACTURE_P0_DIGESTS})
    set_tests_properties(p0_reference PROPERTIES SKIP_RETURN_CODE 3)
endif()

# --- JUCE plug-in

if(FRACTURE_BUILD_PLUGIN)
    add_subdirectory(third_party/JUCE EXCLUDE_FROM_ALL)

    # No Standalone in the product (docs/PRD.md); AU exists only on macOS.
    if(APPLE)
        set(FRACTURE_FORMATS AU VST3)
    else()
        set(FRACTURE_FORMATS VST3)
    endif()

    juce_add_plugin(Fracture
        COMPANY_NAME "Shortwav Labs"
        BUNDLE_ID com.shortwavlabs.fracture
        PLUGIN_MANUFACTURER_CODE SwLb
        PLUGIN_CODE Frct
        FORMATS ${FRACTURE_FORMATS}
        PRODUCT_NAME "FRACTURE"
        IS_SYNTH FALSE
        NEEDS_MIDI_INPUT FALSE
        NEEDS_MIDI_OUTPUT FALSE
        IS_MIDI_EFFECT FALSE
        EDITOR_WANTS_KEYBOARD_FOCUS FALSE
        NEEDS_WEB_BROWSER ${FRACTURE_WEB_EDITOR}
        NEEDS_WEBVIEW2 ${FRACTURE_WEB_EDITOR}
        AU_MAIN_TYPE kAudioUnitType_Effect
        VST3_CATEGORIES Fx Delay
        COPY_PLUGIN_AFTER_BUILD FALSE)

    target_sources(Fracture PRIVATE
        src/plugin/PluginProcessor.cpp
        src/plugin/PluginEditor.cpp
        src/plugin/UserPresets.cpp)
    target_include_directories(Fracture PRIVATE src/plugin)

    target_compile_definitions(Fracture PUBLIC
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0)

    if(FRACTURE_WEB_EDITOR)
        # The page (web/) is built by esbuild into one flat folder and embedded.
        find_program(FRACTURE_NODE node REQUIRED)
        find_program(FRACTURE_NPM NAMES npm.cmd npm REQUIRED)
        set(FRACTURE_WEB ${CMAKE_CURRENT_SOURCE_DIR}/web)
        set(FRACTURE_WEB_DIST ${CMAKE_CURRENT_BINARY_DIR}/web-dist)
        file(GLOB FRACTURE_WEB_SOURCES CONFIGURE_DEPENDS ${FRACTURE_WEB}/src/*.js)
        set(FRACTURE_WEB_FILES index.html main.js style.css Doto-Medium.ttf Doto-OFL.txt)
        set(FRACTURE_WEB_ARGS)
        set(FRACTURE_WEB_INPUTS)
        if(NOT FRACTURE_FLAT_EDITOR)
            set(FRACTURE_PEDAL_FILES fracture_pbr_opt.glb studio_small_09_2k.hdr plate_light.png ground_ao.png)  # web/build.mjs
            # Only the approved asset is ever embedded: each file must have the hash pinned in
            # packaging/production-assets.sha256 (checked again whenever a file changes).
            file(STRINGS ${CMAKE_CURRENT_SOURCE_DIR}/packaging/production-assets.sha256 FRACTURE_ASSET_PINS REGEX "^[0-9a-f]+  ")
            foreach(pin IN LISTS FRACTURE_ASSET_PINS)
                string(REGEX MATCH "^([0-9a-f]+)  (.+)$" matched "${pin}")
                set(asset ${FRACTURE_RUNTIME_ASSETS}/${CMAKE_MATCH_2})
                if(NOT EXISTS ${asset})
                    message(FATAL_ERROR "FRACTURE_RUNTIME_ASSETS: ${CMAKE_MATCH_2} is missing from ${FRACTURE_RUNTIME_ASSETS}; "
                        "configure with -DFRACTURE_FLAT_EDITOR=ON for the flat editor without the 3D pedal")
                endif()
                file(SHA256 ${asset} got)
                if(NOT got STREQUAL CMAKE_MATCH_1)
                    message(FATAL_ERROR "FRACTURE_RUNTIME_ASSETS: ${CMAKE_MATCH_2} has sha256 ${got}, not the approved ${CMAKE_MATCH_1}")
                endif()
                set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${asset})
            endforeach()
            list(LENGTH FRACTURE_ASSET_PINS pinned)
            message(STATUS "FRACTURE: production pedal asset, ${pinned} files at their approved hashes")
            list(APPEND FRACTURE_WEB_FILES ${FRACTURE_PEDAL_FILES})
            list(APPEND FRACTURE_WEB_ARGS --assets ${FRACTURE_RUNTIME_ASSETS})
            list(TRANSFORM FRACTURE_PEDAL_FILES PREPEND ${FRACTURE_RUNTIME_ASSETS}/ OUTPUT_VARIABLE FRACTURE_WEB_INPUTS)
        endif()
        list(TRANSFORM FRACTURE_WEB_FILES PREPEND ${FRACTURE_WEB_DIST}/ OUTPUT_VARIABLE FRACTURE_WEB_OUTPUTS)
        add_custom_command(
            OUTPUT ${FRACTURE_WEB}/node_modules/.package-lock.json
            COMMAND ${FRACTURE_NPM} ci --no-audit --no-fund
            WORKING_DIRECTORY ${FRACTURE_WEB}
            DEPENDS ${FRACTURE_WEB}/package.json ${FRACTURE_WEB}/package-lock.json
            COMMENT "Installing the editor page's pinned packages"
            VERBATIM)
        add_custom_command(
            OUTPUT ${FRACTURE_WEB_OUTPUTS}
            COMMAND ${FRACTURE_NODE} ${FRACTURE_WEB}/build.mjs --out ${FRACTURE_WEB_DIST} ${FRACTURE_WEB_ARGS}
            DEPENDS ${FRACTURE_WEB}/build.mjs ${FRACTURE_WEB}/index.html ${FRACTURE_WEB}/style.css
                    ${FRACTURE_WEB}/fonts/Doto-Medium.ttf ${FRACTURE_WEB}/fonts/Doto-OFL.txt ${FRACTURE_WEB_SOURCES}
                    ${FRACTURE_WEB}/assets/shortwav-labs-logo.svg
                    ${FRACTURE_WEB}/node_modules/.package-lock.json
                    ${CMAKE_CURRENT_SOURCE_DIR}/docs/design/p2-mapping-v03.json
                    ${CMAKE_CURRENT_SOURCE_DIR}/docs/design/p3-layout.json
                    ${FRACTURE_WEB_INPUTS}
            COMMENT "Building the editor page"
            VERBATIM)
        juce_add_binary_data(FractureWebData
            HEADER_NAME FractureWebData.h
            NAMESPACE FractureWebData
            SOURCES ${FRACTURE_WEB_OUTPUTS})
        set_target_properties(FractureWebData PROPERTIES POSITION_INDEPENDENT_CODE ON)

        target_sources(Fracture PRIVATE src/plugin/WebEditor.cpp)
        if(APPLE)
            target_sources(Fracture PRIVATE src/plugin/WebViewTeardown_mac.mm)
        endif()
        target_link_libraries(Fracture PRIVATE FractureWebData)
        target_compile_definitions(Fracture PUBLIC JUCE_WEB_BROWSER=1 FRACTURE_WEB_EDITOR=1)
        if(WIN32)
            target_compile_definitions(Fracture PUBLIC JUCE_USE_WIN_WEBVIEW2_WITH_STATIC_LINKING=1)
        endif()
    else()
        target_compile_definitions(Fracture PUBLIC JUCE_WEB_BROWSER=0 FRACTURE_WEB_EDITOR=0)
    endif()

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
        # assert() stays live in the engine headers the tests compile. JUCE's own debug
        # mode is unaffected: _NDEBUG=1 (from the shared-code target) keeps JUCE_DEBUG off.
        target_compile_options(fracture_plugin_tests PRIVATE -UNDEBUG)
        if(FRACTURE_WEB_EDITOR)
            # The runner compiles the WebView editor: it needs the browser's own dependencies.
            if(TARGET juce::pkgconfig_JUCE_BROWSER_LINUX_DEPS)
                target_link_libraries(fracture_plugin_tests PRIVATE juce::pkgconfig_JUCE_BROWSER_LINUX_DEPS)
            endif()
            if(WIN32)
                list(APPEND CMAKE_MODULE_PATH "${JUCE_CMAKE_UTILS_DIR}")
                find_package(WebView2 REQUIRED)
                target_link_libraries(fracture_plugin_tests PRIVATE juce::juce_webview2)
            endif()
        endif()
        target_compile_definitions(fracture_plugin_tests PRIVATE
            FRACTURE_FIXTURES_DIR="${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures"
            FRACTURE_DESIGN_DIR="${CMAKE_CURRENT_SOURCE_DIR}/docs/design")
        if(FRACTURE_WEB_EDITOR AND NOT FRACTURE_FLAT_EDITOR)
            # The page test then requires the 3D pedal's first frame, not the flat fallback.
            target_compile_definitions(fracture_plugin_tests PRIVATE FRACTURE_EXPECT_PEDAL=1)
        endif()
        add_test(NAME plugin_tests COMMAND fracture_plugin_tests
            ${CMAKE_CURRENT_BINARY_DIR}/fracture_editor.png)
        if(APPLE AND FRACTURE_WEB_EDITOR)
            # Test only, never shipped: the WebView editor in real windows, without a host or an install.
            add_executable(fracture_editor_harness MACOSX_BUNDLE tests/editor_harness.mm)
            target_link_libraries(fracture_editor_harness PRIVATE Fracture fracture_engine "-framework WebKit")
            target_include_directories(fracture_editor_harness PRIVATE $<TARGET_PROPERTY:Fracture,INCLUDE_DIRECTORIES>)
            target_compile_definitions(fracture_editor_harness PRIVATE $<TARGET_PROPERTY:Fracture,COMPILE_DEFINITIONS>
                FRACTURE_DESIGN_DIR="${CMAKE_CURRENT_SOURCE_DIR}/docs/design")
            set_target_properties(fracture_editor_harness PROPERTIES
                MACOSX_BUNDLE_GUI_IDENTIFIER com.shortwavlabs.fracture.editor-harness)
        endif()
    endif()
endif()
