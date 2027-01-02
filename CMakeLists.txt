cmake_minimum_required(VERSION 3.22)
project(LMWSynth VERSION 1.21.0 LANGUAGES C CXX)   # Spec S6.10: raised with every release
include(cmake/TutorialText.cmake)   # Spec S7.9: docs/tutorial/Tutorial.md -> generated/TutorialText.h
include(cmake/GuideText.cmake)      # Spec S11.5: docs/ai/SoundDesign.md -> generated/GuideText.h
include(cmake/ChangesText.cmake)    # Spec S6.11: architecture/Changes.md -> generated/ChangesText.h
include(cmake/TermsText.cmake)      # Spec S7.10: docs/Terms.md -> generated/TermsText.h

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(LMW_BUILD_PLUGIN "Build the JUCE standalone/VST3 targets" ON)
option(LMW_BUILD_TESTS  "Build unit tests" ON)

# Pure C++ libraries (no JUCE) -------------------------------------------
# lmw9p: small 9P client for trying the 9P server (Spec S10), tools/lmw9p.cpp
add_executable(lmw9p tools/lmw9p.cpp src/ninep/Transport.cpp)
target_include_directories(lmw9p PRIVATE src)
target_compile_features(lmw9p PRIVATE cxx_std_20)
find_package(Threads REQUIRED)
target_link_libraries(lmw9p PRIVATE Threads::Threads $<$<PLATFORM_ID:Windows>:ws2_32>)
# lmw-mcp: the MCP server for AI assistants (Spec S11), tools/lmw-mcp.cpp
add_executable(lmw-mcp tools/lmw-mcp.cpp src/ninep/Transport.cpp)
target_include_directories(lmw-mcp PRIVATE src ${CMAKE_BINARY_DIR}/generated)
target_compile_features(lmw-mcp PRIVATE cxx_std_20)
target_compile_definitions(lmw-mcp PRIVATE LMW_MCP_VERSION="${PROJECT_VERSION}")
target_link_libraries(lmw-mcp PRIVATE Threads::Threads $<$<PLATFORM_ID:Windows>:ws2_32 shell32 ole32>)

add_library(lmw_ui_core STATIC src/ui/Contrast.cpp)
target_include_directories(lmw_ui_core PUBLIC src)
# Linked into the VST3 shared library: must be position-independent. Ubuntu's GCC does this by
# default, Fedora's does not (ld: "failed to set dynamic section sizes: bad value").
set_target_properties(lmw_ui_core PROPERTIES POSITION_INDEPENDENT_CODE ON)

add_library(lmw_dsp INTERFACE)          # header-only DSP engine
target_include_directories(lmw_dsp INTERFACE src)

# JUCE app / plugin ------------------------------------------------------
if(LMW_BUILD_PLUGIN)
    include(FetchContent)
    if(POLICY CMP0135)                   # extracted files get extraction time (rebuild-safe)
        cmake_policy(SET CMP0135 NEW)
    endif()
    # JUCE pinned to a commit and verified by SHA-256 (Spec S2.3); version in cmake/JuceVersion.cmake.
    # LMW_JUCE_ARCHIVE: optional local copy of the same archive (CI cache); the hash is checked either way.
    include(cmake/JuceVersion.cmake)
    set(LMW_JUCE_ARCHIVE "" CACHE FILEPATH "Local JUCE ${LMW_JUCE_VERSION} archive (optional)")
    if(LMW_JUCE_ARCHIVE)
        set(lmw_juce_source "${LMW_JUCE_ARCHIVE}")
    else()
        set(lmw_juce_source "${LMW_JUCE_URL}")
    endif()
    FetchContent_Declare(JUCE
        URL      "${lmw_juce_source}"
        URL_HASH SHA256=${LMW_JUCE_SHA256})
    FetchContent_MakeAvailable(JUCE)

    juce_add_plugin(LMWSynth
        COMPANY_NAME             "LMW"
        PRODUCT_NAME             "LMW-Synth"
        IS_SYNTH                 TRUE
        NEEDS_MIDI_INPUT         TRUE
        NEEDS_MIDI_OUTPUT        FALSE
        NEEDS_CURL               TRUE       # Spec S12.2: HTTPS for the Assistant tab on Linux
        IS_MIDI_EFFECT           FALSE
        EDITOR_WANTS_KEYBOARD_FOCUS TRUE
        PLUGIN_MANUFACTURER_CODE Lmwb
        PLUGIN_CODE              Lmw1
        FORMATS                  Standalone VST3
        ICON_BIG                 ${CMAKE_SOURCE_DIR}/packaging/icons/lmw-synth-1024.png   # Spec S9.10: .exe icon, macOS .icns
        ICON_SMALL               ${CMAKE_SOURCE_DIR}/packaging/icons/lmw-synth-32.png     #   (scripts/make-icons.sh)
        COPY_PLUGIN_AFTER_BUILD  FALSE)

    # Spec S9.10: the Linux window icon (JUCE's ICON_BIG is not used on Linux).
    juce_add_binary_data(lmw_icon NAMESPACE LMWIcon HEADER_NAME LMWIcon.h
        SOURCES packaging/icons/lmw-synth-128.png)

    # Spec S6.10: version and git commit, shown in the title bar, the About dialog and 9P /version.
    add_custom_target(lmw_version
        COMMAND ${CMAKE_COMMAND} -DVERSION=${PROJECT_VERSION} -DSOURCE_DIR=${CMAKE_SOURCE_DIR}
                -DOUT=${CMAKE_BINARY_DIR}/generated/LMWVersion.h -P ${CMAKE_SOURCE_DIR}/cmake/LMWVersion.cmake
        BYPRODUCTS ${CMAKE_BINARY_DIR}/generated/LMWVersion.h
        COMMENT "LMW-Synth version" VERBATIM)
    add_dependencies(LMWSynth lmw_version)
    target_include_directories(LMWSynth PRIVATE ${CMAKE_BINARY_DIR}/generated)

    target_sources(LMWSynth PRIVATE
        src/app/PluginProcessor.cpp
        src/app/ProcessorParameters.cpp
        src/app/ProcessorAudio.cpp
        src/app/ProcessorRecord.cpp
        src/app/ProcessorSession.cpp
        src/app/SessionRecorder.cpp
        src/app/ProcessorState.cpp
        src/app/PluginEditor.cpp
        src/app/EditorLayout.cpp
        src/app/EditorCables.cpp
        src/app/EditorMenus.cpp
        src/app/EditorView.cpp
        src/app/EditorPresets.cpp
        src/app/EditorScale.cpp
        src/app/EditorSession.cpp
        src/app/RoutingView.cpp
        src/app/MatrixView.cpp
        src/app/ProcessMemory.cpp
        src/app/SchematicView.cpp
        src/app/TermsView.cpp
        src/app/StandaloneApp.cpp
        src/app/NinePService.cpp
        src/app/AssistantSession.cpp
        src/app/AssistantView.cpp
        src/app/KeyStore.cpp
        src/ninep/Transport.cpp)

    target_compile_definitions(LMWSynth PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_LOAD_CURL_SYMBOLS_LAZILY=1      # Spec S12.2: libcurl (NEEDS_CURL) loaded when the Assistant first uses HTTPS
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_USE_CUSTOM_PLUGIN_STANDALONE_APP=1)   # src/app/StandaloneApp.cpp: themed window (Spec S6.2)

    target_link_libraries(LMWSynth
        PRIVATE
            lmw_ui_core
            lmw_dsp
            lmw_icon
            juce::juce_audio_utils
            juce::juce_dsp
        PUBLIC
            juce::juce_recommended_config_flags
            juce::juce_recommended_lto_flags
            juce::juce_recommended_warning_flags)
    if(APPLE)
        target_link_libraries(LMWSynth PRIVATE "-framework Security")   # Spec S12.6: the key in the Keychain
    endif()
    target_link_libraries(LMWSynth PRIVATE ${CMAKE_DL_LIBS})           # Spec S12.6: libsecret loaded at run time
    if(WIN32)
        target_link_libraries(LMWSynth PRIVATE ws2_32 advapi32)   # 9P sockets; the key in the Credential Manager (S12.6)
        # Spec S9.5: Windows installer, `cmake --build <build> --config Release --target installer` when
        # NSIS 3 is found. makensis gets native paths (backslashes; see installer/LMW-Synth.nsi).
        find_program(LMW_MAKENSIS makensis PATHS "C:/Program Files (x86)/NSIS" "C:/Program Files/NSIS")
        find_package(Python3 COMPONENTS Interpreter)   # Spec S9.8: the documents as HTML
        if(LMW_MAKENSIS AND Python3_Interpreter_FOUND)
            set(lmw_stage ${CMAKE_BINARY_DIR}/installer-stage)
            set(lmw_setup ${CMAKE_BINARY_DIR}/LMW-Synth-${PROJECT_VERSION}-setup.exe)
            file(TO_NATIVE_PATH "${lmw_stage}" lmw_stage_native)
            file(TO_NATIVE_PATH "${lmw_setup}" lmw_setup_native)
            add_custom_target(installer
                COMMAND ${CMAKE_COMMAND} -E rm -rf ${lmw_stage}
                COMMAND ${CMAKE_COMMAND} -E make_directory ${lmw_stage}
                COMMAND ${CMAKE_COMMAND} -E copy $<TARGET_FILE:LMWSynth_Standalone> $<TARGET_FILE:lmw9p> $<TARGET_FILE:lmw-mcp> ${lmw_stage}/
                COMMAND ${CMAKE_COMMAND} -E copy_directory
                        "$<TARGET_GENEX_EVAL:LMWSynth_VST3,$<TARGET_PROPERTY:LMWSynth_VST3,JUCE_PLUGIN_ARTEFACT_FILE>>"
                        ${lmw_stage}/LMW-Synth.vst3
                COMMAND ${CMAKE_COMMAND} -E copy ${CMAKE_SOURCE_DIR}/LICENSE ${lmw_stage}/LICENSE.txt
                COMMAND ${CMAKE_COMMAND} -E copy ${CMAKE_SOURCE_DIR}/packaging/icons/lmw-synth.ico ${lmw_stage}/   # S9.10
                COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_SOURCE_DIR}/scripts/md2html.py ${lmw_stage}/docs
                COMMAND ${LMW_MAKENSIS} -V2 -DVERSION=${PROJECT_VERSION} -DSTAGE=${lmw_stage_native}
                        -DOUTFILE=${lmw_setup_native} ${CMAKE_SOURCE_DIR}/installer/LMW-Synth.nsi
                DEPENDS LMWSynth_Standalone LMWSynth_VST3 lmw9p lmw-mcp
                COMMENT "Building ${lmw_setup}"
                VERBATIM)
        endif()
    endif()

    # T-S9.2-host (Phase 8): loads the built VST3 through JUCE's VST3 hosting, as a DAW would.
    juce_add_console_app(LMWHostTest PRODUCT_NAME "LMWHostTest")
    target_sources(LMWHostTest PRIVATE tests/host/HostTest.cpp src/ninep/Transport.cpp)   # 9P client (T-S10.12)
    target_include_directories(LMWHostTest PRIVATE src)
    # JUCE_MODAL_LOOPS_PERMITTED: the test runs the message loop for a while (runDispatchLoopUntil, T-S10.12).
    target_compile_definitions(LMWHostTest PRIVATE
        JUCE_PLUGINHOST_VST3=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_MODAL_LOOPS_PERMITTED=1
        LMW_MCP_PATH="$<TARGET_FILE:lmw-mcp>"               # Spec S11: lmw-mcp end to end
        LMW_SOURCE_DIR="${CMAKE_SOURCE_DIR}")               # Spec S7.18: docs/modules.json
    find_package(Python3 COMPONENTS Interpreter)                # Spec S10.15: the Python GUI's check
    if(Python3_Interpreter_FOUND)
        target_compile_definitions(LMWHostTest PRIVATE LMW_PYTHON="${Python3_EXECUTABLE}")
    endif()
    add_dependencies(LMWHostTest lmw-mcp)
    target_link_libraries(LMWHostTest PRIVATE $<$<PLATFORM_ID:Windows>:ws2_32>
        juce::juce_audio_processors juce::juce_audio_utils
        juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
    add_dependencies(LMWHostTest LMWSynth_VST3)

    # T-S9.10-icon: the committed program icon (packaging/icons) loads, sizes, ICO frames equal to the PNGs.
    if(LMW_BUILD_TESTS)
        juce_add_console_app(test_icons PRODUCT_NAME "test_icons")
        target_sources(test_icons PRIVATE tests/test_icons.cpp)
        target_compile_definitions(test_icons PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0
            LMW_ICON_DIR="${CMAKE_SOURCE_DIR}/packaging/icons")
        target_link_libraries(test_icons PRIVATE juce::juce_graphics
            juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
        add_test(NAME T-S9.10-icon COMMAND test_icons)
    endif()
    if(LMW_BUILD_TESTS)
        add_test(NAME T-S9.2-host
                 COMMAND LMWHostTest "$<TARGET_GENEX_EVAL:LMWSynth_VST3,$<TARGET_PROPERTY:LMWSynth_VST3,JUCE_PLUGIN_ARTEFACT_FILE>>")
    endif()
endif()

# Tests ------------------------------------------------------------------
if(LMW_BUILD_TESTS)
    enable_testing()
    if(MSVC)
        # Several tests hold ten and more engines (150 KB each) in one function; MSVC adds them all up, and Windows gives
        # 1 MB of stack (CI run 51393892849: segfaults). 8 MB as on Linux; the app has its engines on the heap.
        add_link_options(/STACK:8388608)
    endif()
    add_executable(test_contrast tests/test_contrast.cpp)
    target_link_libraries(test_contrast PRIVATE lmw_ui_core)
    add_test(NAME T-S6.2-contrast COMMAND test_contrast)
    add_executable(test_engine tests/test_engine.cpp)
    target_link_libraries(test_engine PRIVATE lmw_dsp)
    add_test(NAME T-S5-engine COMMAND test_engine)
    add_executable(test_paramtext tests/test_paramtext.cpp)
    target_link_libraries(test_paramtext PRIVATE lmw_ui_core)
    add_test(NAME T-S6.1-text COMMAND test_paramtext)
    add_executable(test_spsc tests/test_spsc.cpp)
    target_link_libraries(test_spsc PRIVATE lmw_dsp)
    add_test(NAME T-S10.2-spsc COMMAND test_spsc)
    add_executable(test_modules tests/test_modules.cpp)
    target_link_libraries(test_modules PRIVATE lmw_dsp)
    add_test(NAME T-S5-modules COMMAND test_modules)
    add_executable(test_schematic tests/test_schematic.cpp)
    target_link_libraries(test_schematic PRIVATE lmw_ui_core)
    add_test(NAME T-S6.7-schematic COMMAND test_schematic)
    add_executable(test_matrixlayout tests/test_matrixlayout.cpp)   # Spec S6.48: the Matrix tab layout
    target_include_directories(test_matrixlayout PRIVATE src)
    target_link_libraries(test_matrixlayout PRIVATE lmw_dsp)
    add_test(NAME T-S6.48-matrix COMMAND test_matrixlayout)
    add_executable(test_rack tests/test_rack.cpp)
    target_link_libraries(test_rack PRIVATE lmw_ui_core)
    add_test(NAME T-S6.5-layout COMMAND test_rack)
    add_executable(test_layoutdefault tests/test_layoutdefault.cpp)
    target_link_libraries(test_layoutdefault PRIVATE lmw_ui_core)
    add_test(NAME T-S6.44-default COMMAND test_layoutdefault)
    add_executable(test_history tests/test_history.cpp)
    target_link_libraries(test_history PRIVATE lmw_ui_core)
    add_test(NAME T-S6.14-history COMMAND test_history)
    add_executable(test_scale tests/test_scale.cpp)
    target_link_libraries(test_scale PRIVATE lmw_ui_core)
    add_test(NAME T-S6.17-scale COMMAND test_scale)
    add_executable(test_ensemble tests/test_ensemble.cpp)
    target_include_directories(test_ensemble PRIVATE src)
    add_test(NAME T-S7.11-ensemble COMMAND test_ensemble)
    add_executable(test_terms tests/test_terms.cpp)
    target_include_directories(test_terms PRIVATE src ${CMAKE_BINARY_DIR}/generated)
    add_test(NAME T-S7.10-terms COMMAND test_terms)
    add_test(NAME T-S7.17-terms COMMAND test_terms)
    find_package(Python3 COMPONENTS Interpreter)    # Spec S9.8: the documents as HTML (no other packages)
    if(Python3_Interpreter_FOUND)
        add_test(NAME T-S9.8-html COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_SOURCE_DIR}/tests/test_md2html.py
                 ${CMAKE_BINARY_DIR}/test-html)
        # Spec S7.18: docs/Modules.md — every panel, parameter and socket in its tables, the tables as generated.
        add_test(NAME T-S7.18-modules COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_SOURCE_DIR}/scripts/modules-doc.py check)
        # Spec S2.6: the top-level Makefile — every target (make -n), clean only the build folders.
        find_program(LMW_MAKE make)
        if(UNIX AND LMW_MAKE)
            add_test(NAME T-S2.6-makefile COMMAND bash ${CMAKE_SOURCE_DIR}/tests/test_makefile.sh)
        endif()
        # Spec S10.15: the Python GUI's 9P client and model, without a window.
        add_test(NAME T-S10.15-py9p COMMAND ${Python3_EXECUTABLE} -I -B ${CMAKE_SOURCE_DIR}/tests/python/test_lmw_gui.py)
    endif()
    if(NOT WIN32)                                   # Spec S9.7: the cleanup monitor's selection (bash)
        add_test(NAME T-S9.7-cleanup COMMAND bash ${CMAKE_SOURCE_DIR}/tests/test_cleanup.sh)
    endif()
    add_executable(test_presets tests/test_presets.cpp)
    target_include_directories(test_presets PRIVATE src)
    add_test(NAME T-S7.5-presets COMMAND test_presets)
    add_executable(test_patchtext tests/test_patchtext.cpp)
    target_link_libraries(test_patchtext PRIVATE lmw_dsp)
    add_test(NAME T-S5.4-text COMMAND test_patchtext)
    add_executable(test_keys tests/test_keys.cpp)
    target_link_libraries(test_keys PRIVATE lmw_dsp)
    add_test(NAME T-S5.8-keys COMMAND test_keys)
    add_executable(test_vcfmodes tests/test_vcfmodes.cpp)
    target_link_libraries(test_vcfmodes PRIVATE lmw_dsp)
    add_test(NAME T-S5.9-vcfmodes COMMAND test_vcfmodes)
    add_executable(test_vcos tests/test_vcos.cpp)
    target_link_libraries(test_vcos PRIVATE lmw_dsp)
    add_test(NAME T-S5.10-vcos COMMAND test_vcos)
    add_executable(test_vcf2 tests/test_vcf2.cpp)
    target_link_libraries(test_vcf2 PRIVATE lmw_dsp)
    add_test(NAME T-S5.11-vcf2 COMMAND test_vcf2)
    add_executable(test_lfo2 tests/test_lfo2.cpp)
    target_link_libraries(test_lfo2 PRIVATE lmw_dsp)
    add_test(NAME T-S5.12-lfo2 COMMAND test_lfo2)
    add_executable(test_vcfkey tests/test_vcfkey.cpp)
    target_link_libraries(test_vcfkey PRIVATE lmw_dsp)
    add_test(NAME T-S5.13-vcfkey COMMAND test_vcfkey)
    add_executable(test_pins tests/test_pins.cpp)
    target_link_libraries(test_pins PRIVATE lmw_dsp)
    add_test(NAME T-S5.14-pins COMMAND test_pins)
    add_executable(test_portuse tests/test_portuse.cpp)    # Spec S7.18
    target_link_libraries(test_portuse PRIVATE lmw_dsp)
    add_test(NAME T-S7.18-portuse COMMAND test_portuse)
    add_executable(test_noise tests/test_noise.cpp)
    target_link_libraries(test_noise PRIVATE lmw_dsp)
    add_test(NAME T-S5.15-noise COMMAND test_noise)
    add_executable(test_formant tests/test_formant.cpp)
    target_link_libraries(test_formant PRIVATE lmw_dsp)
    add_test(NAME T-S5.16-formant COMMAND test_formant)
    add_executable(test_routing tests/test_routing.cpp)
    target_link_libraries(test_routing PRIVATE lmw_dsp)
    add_test(NAME T-S5.17-routing COMMAND test_routing)
    add_executable(test_lforate tests/test_lforate.cpp)
    target_link_libraries(test_lforate PRIVATE lmw_dsp)
    add_test(NAME T-S5.19-lforate COMMAND test_lforate)
    add_executable(test_lfodelay tests/test_lfodelay.cpp)
    target_link_libraries(test_lfodelay PRIVATE lmw_dsp)
    add_test(NAME T-S5.24-lfodelay COMMAND test_lfodelay)
    add_executable(test_pan tests/test_pan.cpp)
    target_link_libraries(test_pan PRIVATE lmw_dsp)
    add_test(NAME T-S5.25-pan COMMAND test_pan)
    add_executable(test_glide tests/test_glide.cpp)
    target_link_libraries(test_glide PRIVATE lmw_dsp)
    add_test(NAME T-S6.24-playing COMMAND test_glide)
    add_executable(test_effectorder tests/test_effectorder.cpp)
    target_link_libraries(test_effectorder PRIVATE lmw_ui_core)
    add_test(NAME T-S7.14-order COMMAND test_effectorder)
    add_executable(test_fxmatrix tests/test_fxmatrix.cpp)
    target_link_libraries(test_fxmatrix PRIVATE lmw_ui_core)
    add_test(NAME T-S6.25-fxmatrix COMMAND test_fxmatrix)
    add_executable(test_unused tests/test_unused.cpp)
    target_link_libraries(test_unused PRIVATE lmw_ui_core)
    add_test(NAME T-S6.26-unused COMMAND test_unused)
    add_executable(test_hint tests/test_hint.cpp)
    target_link_libraries(test_hint PRIVATE lmw_ui_core)
    add_test(NAME T-S6.27-hint COMMAND test_hint)
    add_executable(test_load tests/test_load.cpp)
    target_link_libraries(test_load PRIVATE lmw_ui_core)
    add_test(NAME T-S6.28-load COMMAND test_load)
    set_tests_properties(T-S6.28-load PROPERTIES RUN_SERIAL TRUE)   # the benchmark: not beside other tests
    add_executable(test_shape tests/test_shape.cpp)
    target_link_libraries(test_shape PRIVATE lmw_ui_core)
    add_test(NAME T-S5.28-shape COMMAND test_shape)
    add_executable(test_polarity tests/test_polarity.cpp)
    target_link_libraries(test_polarity PRIVATE lmw_ui_core)
    add_test(NAME T-S5.30-polarity COMMAND test_polarity)   # also T-S5.29-formantres
    add_executable(test_mvca tests/test_mvca.cpp)
    target_link_libraries(test_mvca PRIVATE lmw_ui_core)
    add_test(NAME T-S5.32-mvca COMMAND test_mvca)
    add_executable(test_units tests/test_units.cpp)   # Spec S5.53, S5.54: ENV 3, ENV 4, VCA 2
    target_link_libraries(test_units PRIVATE lmw_ui_core)
    add_test(NAME T-S5.53-units COMMAND test_units)
    add_executable(test_fm6route tests/test_fm6route.cpp)   # Spec S5.52: FM 6's own algorithms
    target_link_libraries(test_fm6route PRIVATE lmw_ui_core)
    add_test(NAME T-S5.52-route COMMAND test_fm6route)
    add_executable(test_scope tests/test_scope.cpp)
    target_link_libraries(test_scope PRIVATE lmw_ui_core)
    add_test(NAME T-S6.32-scope COMMAND test_scope)
    add_executable(test_viewsize tests/test_viewsize.cpp)
    target_link_libraries(test_viewsize PRIVATE lmw_ui_core)
    add_test(NAME T-S6.34-view COMMAND test_viewsize)
    add_executable(test_layer tests/test_layer.cpp)
    target_link_libraries(test_layer PRIVATE lmw_ui_core)
    add_test(NAME T-S5.33-layer COMMAND test_layer)
    add_executable(test_sines tests/test_sines.cpp)
    target_link_libraries(test_sines PRIVATE lmw_ui_core)
    add_test(NAME T-S5.34-sines COMMAND test_sines)
    add_executable(test_sineshape tests/test_sineshape.cpp)
    target_link_libraries(test_sineshape PRIVATE lmw_ui_core)
    add_test(NAME T-S5.46-sineshape COMMAND test_sineshape)
    add_executable(test_modular tests/test_modular.cpp)
    target_link_libraries(test_modular PRIVATE lmw_ui_core)
    add_test(NAME T-S5.47-modular COMMAND test_modular)
    add_executable(test_seq tests/test_seq.cpp)
    target_link_libraries(test_seq PRIVATE lmw_ui_core)
    add_test(NAME T-S5.35-seq COMMAND test_seq)
    add_executable(test_player tests/test_player.cpp)
    target_link_libraries(test_player PRIVATE lmw_ui_core)
    add_test(NAME T-S5.37-player COMMAND test_player)
    add_executable(test_record tests/test_record.cpp)
    target_link_libraries(test_record PRIVATE lmw_ui_core)
    add_test(NAME T-S5.45-record COMMAND test_record)
    add_executable(test_session tests/test_session.cpp)
    target_link_libraries(test_session PRIVATE lmw_ui_core)
    add_test(NAME T-S7.19-session COMMAND test_session)
    add_executable(test_resonator tests/test_resonator.cpp)
    target_link_libraries(test_resonator PRIVATE lmw_ui_core)
    add_test(NAME T-S5.38-resonator COMMAND test_resonator)
    add_executable(test_drums tests/test_drums.cpp)
    target_link_libraries(test_drums PRIVATE lmw_ui_core)
    add_test(NAME T-S5.39-drums COMMAND test_drums)
    add_executable(test_drumsrun tests/test_drumsrun.cpp)   # Spec S5.41
    target_link_libraries(test_drumsrun PRIVATE lmw_ui_core)
    add_test(NAME T-S5.41-drumsrun COMMAND test_drumsrun)
    add_executable(test_envshape tests/test_envshape.cpp)   # Spec S5.43
    target_link_libraries(test_envshape PRIVATE lmw_ui_core)
    add_test(NAME T-S5.43-envshape COMMAND test_envshape)
    add_executable(test_additive tests/test_additive.cpp)   # Spec S5.44
    target_link_libraries(test_additive PRIVATE lmw_ui_core)
    add_test(NAME T-S5.44-additive COMMAND test_additive)
    set_tests_properties(T-S5.44-additive PROPERTIES RUN_SERIAL TRUE)   # its CPU check (20 % of a core) needs a quiet machine
    add_executable(test_fm6 tests/test_fm6.cpp)   # Spec S5.50
    target_link_libraries(test_fm6 PRIVATE lmw_ui_core)
    add_test(NAME T-S5.50-fm6 COMMAND test_fm6)
    set_tests_properties(T-S5.50-fm6 PROPERTIES RUN_SERIAL TRUE)   # its CPU check needs a quiet machine
    add_executable(test_outgain tests/test_outgain.cpp)
    target_link_libraries(test_outgain PRIVATE lmw_ui_core)
    add_test(NAME T-S5.31-out COMMAND test_outgain)
    add_test(NAME T-S6.29-scan COMMAND ${CMAKE_COMMAND} -DSRC=${CMAKE_SOURCE_DIR}/src -P ${CMAKE_SOURCE_DIR}/cmake/ScanColours.cmake)
    add_executable(test_reverb tests/test_reverb.cpp)
    target_link_libraries(test_reverb PRIVATE lmw_dsp)
    add_test(NAME T-S7.15-reverb COMMAND test_reverb)
    add_executable(test_pm tests/test_pm.cpp)
    target_link_libraries(test_pm PRIVATE lmw_dsp)
    add_test(NAME T-S5.20-pm COMMAND test_pm)
    add_executable(test_comb tests/test_comb.cpp)
    target_link_libraries(test_comb PRIVATE lmw_dsp)
    add_test(NAME T-S7.6-comb COMMAND test_comb)
    add_executable(test_delay tests/test_delay.cpp)
    target_link_libraries(test_delay PRIVATE lmw_dsp)
    add_test(NAME T-S7.8-delay COMMAND test_delay)
    add_executable(test_instruments tests/test_instruments.cpp)
    target_include_directories(test_instruments PRIVATE src ${CMAKE_BINARY_DIR}/generated)
    target_link_libraries(test_instruments PRIVATE lmw_dsp)
    add_test(NAME T-S7.7-instruments COMMAND test_instruments)
    add_test(NAME T-S7.21-info COMMAND test_instruments ${CMAKE_SOURCE_DIR}/docs/Instruments.md)  # Phase 119
    add_executable(test_loudness tests/test_loudness.cpp)   # Spec S7.20: K-weighted loudness, instrument ranges
    target_include_directories(test_loudness PRIVATE src ${CMAKE_BINARY_DIR}/generated)
    target_link_libraries(test_loudness PRIVATE lmw_dsp)
    add_test(NAME T-S7.20-loudness COMMAND test_loudness)
    add_executable(test_opfm tests/test_opfm.cpp)          # Spec S5.48: the wave Op FM
    target_include_directories(test_opfm PRIVATE src)
    target_link_libraries(test_opfm PRIVATE lmw_dsp)
    add_test(NAME T-S5.48-opfm COMMAND test_opfm)
    add_executable(test_tuning tests/test_tuning.cpp)        # Spec S5.55: scales
    target_include_directories(test_tuning PRIVATE src)
    target_link_libraries(test_tuning PRIVATE lmw_dsp)
    add_test(NAME T-S5.55-scale COMMAND test_tuning)
    add_executable(test_steps tests/test_steps.cpp)        # Spec S5.49: STEPS
    target_include_directories(test_steps PRIVATE src)
    target_link_libraries(test_steps PRIVATE lmw_dsp)
    add_test(NAME T-S5.49-steps COMMAND test_steps)
    add_executable(test_tutorial tests/test_tutorial.cpp)
    target_include_directories(test_tutorial PRIVATE src ${CMAKE_BINARY_DIR}/generated)
    add_test(NAME T-S7.9-tutorial COMMAND test_tutorial)
    add_executable(test_mcp tests/test_mcp.cpp)          # Spec S11: lmw-mcp against a fake synth
    target_include_directories(test_mcp PRIVATE src)
    add_test(NAME T-S11-mcp COMMAND test_mcp)
    add_executable(test_assistant tests/test_assistant.cpp)  # Spec S12: the Assistant tab's Claude client, fake service
    target_include_directories(test_assistant PRIVATE src)
    add_test(NAME T-S12-client COMMAND test_assistant)
    add_executable(test_keystore tests/test_keystore.cpp src/app/KeyStore.cpp)   # Spec S12.6: the system keychain
    target_include_directories(test_keystore PRIVATE src)
    target_link_libraries(test_keystore PRIVATE ${CMAKE_DL_LIBS})
    if(WIN32)
        target_link_libraries(test_keystore PRIVATE advapi32)
    elseif(APPLE)
        target_link_libraries(test_keystore PRIVATE "-framework Security" "-framework CoreFoundation")
    endif()
    add_test(NAME T-S12-key COMMAND test_keystore)
    add_executable(test_patchfile tests/test_patchfile.cpp)
    target_include_directories(test_patchfile PRIVATE src)
    add_test(NAME T-S7.1-patchfile COMMAND test_patchfile)
    add_executable(test_ninep tests/test_ninep.cpp)
    target_include_directories(test_ninep PRIVATE src)
    add_test(NAME T-S10.1a-ninep COMMAND test_ninep)
    add_executable(test_ninep_socket tests/test_ninep_socket.cpp src/ninep/Transport.cpp)
    target_include_directories(test_ninep_socket PRIVATE src)
    find_package(Threads REQUIRED)
    target_link_libraries(test_ninep_socket PRIVATE Threads::Threads $<$<PLATFORM_ID:Windows>:ws2_32>)
    add_test(NAME T-S10.4-socket COMMAND test_ninep_socket)
endif()
