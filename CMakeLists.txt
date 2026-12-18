cmake_minimum_required(VERSION 3.22)
project(SimpleDAW VERSION 0.33.0 LANGUAGES C CXX)

include(FetchContent)
# Use the JUCE revision recorded by Tracktion Engine v3.2.0.
FetchContent_Declare(juce
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 19edd538429c93d277bf95b55aaa7e3eb545f951)
FetchContent_Declare(tracktion
    GIT_REPOSITORY https://github.com/Tracktion/tracktion_engine.git
    GIT_TAG 0a5f4e6a5f53d09c89b414a44386a12df7fa1ec6 # v3.2.0
    GIT_SUBMODULES ""
    SOURCE_SUBDIR modules)
FetchContent_MakeAvailable(juce tracktion)
include(cmake/JuceDeviceSelector.cmake)
include(cmake/JucePunchUndo.cmake)
include(cmake/RestoreTracktionOverlap.cmake)
include(cmake/TracktionLiveMidi.cmake)
include(cmake/TracktionClipLock.cmake)
include(cmake/TracktionVmi.cmake)
include(cmake/TracktionHybridMidi.cmake)
include(cmake/TracktionSoundFont.cmake)
include(cmake/TracktionEffectMeter.cmake)
include(cmake/TracktionDrumMaster.cmake)
include(cmake/TracktionLinuxAudio.cmake)
include(cmake/TracktionLoopStart.cmake)
include(cmake/TracktionProjectMedia.cmake)
include(cmake/TracktionVst3State.cmake)
include(cmake/TracktionMetronome.cmake)
include(cmake/TracktionTransportStart.cmake)
include(cmake/TracktionAudioPunch.cmake)
include(cmake/TracktionMidiPunch.cmake)
include(cmake/Batch2Effects.cmake)

set(SIMPLEDAW_ASIO_SDK "" CACHE PATH "Optional directory containing iasiodrv.h")

execute_process(COMMAND git rev-parse HEAD WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
    OUTPUT_VARIABLE SIMPLEDAW_DIAGNOSTIC_BUILD OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
if(NOT SIMPLEDAW_DIAGNOSTIC_BUILD)
    set(SIMPLEDAW_DIAGNOSTIC_BUILD "unknown")
endif()
set(SIMPLEDAW_RELEASE_VERSION "${PROJECT_VERSION}")

juce_add_gui_app(SimpleDAW PRODUCT_NAME "SimpleDAW" VERSION "${PROJECT_VERSION}")
if(WIN32)
    set_target_properties(SimpleDAW PROPERTIES OUTPUT_NAME "SimpleDAW-v${SIMPLEDAW_RELEASE_VERSION}")
    # Regenerate JUCE's version resource when its input changes in an existing build.
    get_target_property(juce_sources SimpleDAW JUCE_GENERATED_SOURCES_DIRECTORY)
    get_target_property(juce_info SimpleDAW JUCE_INFO_FILE)
    add_custom_command(OUTPUT "${juce_sources}/SimpleDAW_resources.rc" APPEND DEPENDS "${juce_info}")

    string(CONFIGURE [=[
{
  "version": "@PROJECT_VERSION@",
  "windowTitle": "SimpleDAW v@SIMPLEDAW_RELEASE_VERSION@",
  "executable": "$<TARGET_FILE:SimpleDAW>",
  "artifactName": "SimpleDAW-v@SIMPLEDAW_RELEASE_VERSION@-Windows-x64"
}
]=] release_info @ONLY)
    file(GENERATE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/SimpleDAW-$<CONFIG>.json" CONTENT "${release_info}")
endif()
if(MSVC)
    option(SIMPLEDAW_MSVC_DYNAMIC_RUNTIME "Use the standard DLL-based MSVC runtime (/MD). Disable only for /MT diagnostics." ON)
    if(SIMPLEDAW_MSVC_DYNAMIC_RUNTIME)
        set_property(TARGET SimpleDAW PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>DLL")
    else()
        set_property(TARGET SimpleDAW PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    endif()
endif()
juce_add_binary_data(SimpleDawCabinetAssets HEADER_NAME CabinetAssets.h NAMESPACE CabinetAssets SOURCES
    assets/CabinetIR/captured/emerald_01.wav
    assets/CabinetIR/captured/brutal_01.wav
    assets/CabinetIR/captured/brutal_03.wav
    assets/CabinetIR/captured/emerald_04.wav
    assets/CabinetIR/captured/brutal_02.wav
    assets/CabinetIR/modelled_1x12_combo_cone.wav
    assets/CabinetIR/modelled_1x15_vintage.wav
    assets/CabinetIR/modelled_2x12_alnico_cone.wav
    assets/CabinetIR/modelled_4x10_horn.wav
    assets/CabinetIR/modelled_4x12_ceramic_cone.wav
    assets/CabinetIR/modelled_4x12_ceramic_edge.wav
    assets/CabinetIR/modelled_4x12_ceramic_room.wav
    assets/CabinetIR/modelled_8x10_cone.wav
    assets/CabinetIR/modelled_8x10_edge.wav
)
target_link_libraries(SimpleDAW PRIVATE SimpleDawCabinetAssets)
juce_generate_juce_header(SimpleDAW)
target_sources(SimpleDAW PRIVATE src/Main.cpp src/PianoRoll.h src/PianoRollTest.inc tests/EffectsFoundation.cpp)
target_compile_features(SimpleDAW PRIVATE cxx_std_20)
target_include_directories(SimpleDAW PRIVATE src)
target_compile_definitions(SimpleDAW PRIVATE
    SIMPLEDAW_DIAGNOSTIC_BUILD="${SIMPLEDAW_DIAGNOSTIC_BUILD}"
    SIMPLEDAW_RELEASE_VERSION="${SIMPLEDAW_RELEASE_VERSION}"
    JUCE_PLUGINHOST_VST3=1 JUCE_USE_CURL=0 JUCE_WEB_BROWSER=0
    JUCE_MODAL_LOOPS_PERMITTED=1 TRACKTION_ENABLE_TIMESTRETCH_SOUNDTOUCH=1)
if(MSVC)
    target_compile_options(SimpleDAW PRIVATE /utf-8)
endif()
target_link_libraries(SimpleDAW PRIVATE tracktion::tracktion_engine juce::juce_audio_utils)
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    set(SIMPLEDAW_SOUNDFONT_DEFAULT ON)
else()
    set(SIMPLEDAW_SOUNDFONT_DEFAULT OFF)
endif()
option(SIMPLEDAW_ENABLE_SOUNDFONT "Enable FluidSynth in the application" ${SIMPLEDAW_SOUNDFONT_DEFAULT})
if(SIMPLEDAW_ENABLE_SOUNDFONT)
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(FLUIDSYNTH REQUIRED IMPORTED_TARGET fluidsynth>=2.3)
    target_sources(SimpleDAW PRIVATE src/SoundFontRenderContext.cpp)
    target_compile_definitions(SimpleDAW PRIVATE SIMPLEDAW_ENABLE_SOUNDFONT=1)
    target_link_libraries(SimpleDAW PRIVATE PkgConfig::FLUIDSYNTH juce::juce_cryptography)
endif()

if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    option(SIMPLEDAW_LINUX_JACK "Enable the host JACK provider on Linux" ON)
    if(SIMPLEDAW_LINUX_JACK)
        find_path(SIMPLEDAW_JACK_INCLUDE_DIR jack/jack.h REQUIRED)
        target_include_directories(SimpleDAW PRIVATE "${SIMPLEDAW_JACK_INCLUDE_DIR}")
        target_compile_definitions(SimpleDAW PRIVATE JUCE_JACK=1)
    endif()
    target_link_libraries(SimpleDAW PRIVATE atomic)
endif()
if(SIMPLEDAW_ASIO_SDK)
    if(NOT WIN32 OR NOT EXISTS "${SIMPLEDAW_ASIO_SDK}/iasiodrv.h")
        message(FATAL_ERROR "ASIO requires Windows and a directory containing iasiodrv.h")
    endif()
    target_compile_definitions(SimpleDAW PRIVATE JUCE_ASIO=1)
    target_include_directories(SimpleDAW PRIVATE "${SIMPLEDAW_ASIO_SDK}")
endif()

add_custom_command(TARGET SimpleDAW POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${CMAKE_CURRENT_SOURCE_DIR}/assets/Drum Samples"
        "$<TARGET_FILE_DIR:SimpleDAW>/Drum Samples"
    VERBATIM)

# Keep the stand-alone WF3B renderer test opt-in while the Tracktion
# playback and export graph integration is under development.
option(SIMPLEDAW_TEST_SOUNDFONT "Build the headless WF3B FluidSynth renderer check" OFF)
include(CTest)
if(BUILD_TESTING)
    add_executable(SimpleDawVmiProtocolTest tests/VmiProtocol.cpp)
    target_include_directories(SimpleDawVmiProtocolTest PRIVATE src)
    target_compile_features(SimpleDawVmiProtocolTest PRIVATE cxx_std_20)
    add_test(NAME vmi_protocol COMMAND SimpleDawVmiProtocolTest)
    add_test(NAME vmi_application COMMAND SimpleDAW --vmi-application-test)
    if(SIMPLEDAW_TEST_SOUNDFONT)
        find_package(PkgConfig REQUIRED)
        if(NOT TARGET PkgConfig::FLUIDSYNTH)
            pkg_check_modules(FLUIDSYNTH REQUIRED IMPORTED_TARGET fluidsynth>=2.3)
        endif()
        add_executable(SimpleDawSoundFontRenderTest
            src/SoundFontRenderContext.cpp tests/SoundFontRenderContext.cpp)
        target_include_directories(SimpleDawSoundFontRenderTest PRIVATE src)
        target_compile_features(SimpleDawSoundFontRenderTest PRIVATE cxx_std_20)
        target_link_libraries(SimpleDawSoundFontRenderTest PRIVATE PkgConfig::FLUIDSYNTH)
        add_test(NAME soundfont_renderer COMMAND SimpleDawSoundFontRenderTest)
        set_tests_properties(soundfont_renderer PROPERTIES SKIP_RETURN_CODE 77)
    endif()
    add_executable(SimpleDawDrumVoicesTest tests/DrumVoices.cpp)
    target_include_directories(SimpleDawDrumVoicesTest PRIVATE src)
    target_compile_features(SimpleDawDrumVoicesTest PRIVATE cxx_std_20)
    if(SIMPLEDAW_ENABLE_SOUNDFONT)
        add_test(NAME soundfont_application COMMAND SimpleDAW --soundfont-test)
        set_tests_properties(soundfont_application PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 90
            ENVIRONMENT "SIMPLEDAW_TRACE_PATCH=1")
    endif()
    add_executable(SimpleDawTunerTest tests/ChromaticTuner.cpp)
    target_include_directories(SimpleDawTunerTest PRIVATE src)
    target_compile_features(SimpleDawTunerTest PRIVATE cxx_std_20)
    add_test(NAME tuner_pitch COMMAND SimpleDawTunerTest)
    add_test(NAME tuner_lifecycle COMMAND SimpleDAW --tuner-lifecycle-test)

    add_test(NAME drum_voices COMMAND SimpleDawDrumVoicesTest)
    add_test(NAME project_round_trip COMMAND SimpleDAW --smoke-test)
    add_test(NAME main_gui COMMAND SimpleDAW --gui-test)
    add_test(NAME gui_corrections COMMAND SimpleDAW --correction-test)
    add_test(NAME universal_actions COMMAND SimpleDAW --uat-test)
    add_test(NAME direct_editing COMMAND SimpleDAW --direct-editing-test)
    add_test(NAME effects_foundation COMMAND SimpleDAW --effects-foundation-test)
    add_test(NAME midi_import COMMAND SimpleDAW --midi-import-test)
    add_test(NAME midi_inspector COMMAND SimpleDAW --midi-inspector-test)
    add_test(NAME inspector_loop COMMAND SimpleDAW --inspector-loop-test)
    add_test(NAME inspector_clone COMMAND SimpleDAW --inspector-clone-test)
    add_test(NAME inspector_effects COMMAND SimpleDAW --inspector-effects-test)
    add_test(NAME audio_overlap COMMAND SimpleDAW --audio-overlap-test)
    add_test(NAME effects_editor COMMAND SimpleDAW --effects-editor-test)
    add_test(NAME external_plugin_state COMMAND SimpleDAW --external-plugin-state-test)
    add_test(NAME external_plugin_windows COMMAND SimpleDAW --external-plugin-windows-test)
    add_test(NAME batch2_effects COMMAND SimpleDAW --batch2-effects-test)
    add_test(NAME combined_effects COMMAND SimpleDAW --combined-effects-test)
    add_test(NAME wf5c_pilot COMMAND SimpleDAW --wf5c-pilot-test)
    add_test(NAME wf5c3_amplifiers COMMAND SimpleDAW --wf5c3-test)
    add_test(NAME wf5c5_modulation COMMAND SimpleDAW --wf5c5-test)
    add_test(NAME wf5c6b1_rat COMMAND SimpleDAW --wf5c6b1-test)
    add_test(NAME drum_grid COMMAND SimpleDAW --drum-grid-test)
    add_test(NAME diagnostic_recorder COMMAND SimpleDAW --diagnostic-recorder-test)
    add_test(NAME drum_master COMMAND SimpleDAW --drum-master-test)
    add_test(NAME device_setup COMMAND SimpleDAW --device-setup-test)
    add_test(NAME mx1_b1 COMMAND SimpleDAW --mx1-b1-test)
    add_test(NAME mx1_b2 COMMAND SimpleDAW --mx1-b2-test)
    add_test(NAME mx1_b3a COMMAND SimpleDAW --mx1-b3a-test)
    add_test(NAME mx1_b3b COMMAND SimpleDAW --mx1-b3b-test)
    add_test(NAME mx1_b4b COMMAND SimpleDAW --mx1-b4b-test)
    add_test(NAME ma1_b1 COMMAND SimpleDAW --ma1-b1-test)
    add_test(NAME ma1_b2 COMMAND SimpleDAW --ma1-b2-test)
    add_test(NAME ma1_b3 COMMAND SimpleDAW --ma1-b3-test)
    add_test(NAME ma1_b4 COMMAND SimpleDAW --ma1-b4-test)
    add_test(NAME mixer_b1 COMMAND SimpleDAW --mixer-b1-test)
    add_test(NAME mixer_b2 COMMAND SimpleDAW --mixer-b2-test)
    add_test(NAME mixer_b3 COMMAND SimpleDAW --mixer-b3-test)
    add_test(NAME piano_roll COMMAND SimpleDAW --piano-roll-test)
    set_tests_properties(project_round_trip main_gui gui_corrections universal_actions direct_editing
        effects_foundation effects_editor external_plugin_state external_plugin_windows midi_import midi_inspector inspector_loop inspector_clone
        inspector_effects audio_overlap device_setup diagnostic_recorder drum_master drum_grid piano_roll ma1_b1 ma1_b2 ma1_b3 ma1_b4
        mixer_b1 mixer_b2 mixer_b3 mx1_b1 mx1_b2 mx1_b3a mx1_b3b mx1_b4b
        vmi_application PROPERTIES TIMEOUT 60)
endif()
