cmake_minimum_required(VERSION 3.22)
project(SimpleDAW VERSION 0.37.0 LANGUAGES C CXX)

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
include(cmake/RestoreTracktionOverlap.cmake)
include(cmake/TracktionLiveMidi.cmake)
include(cmake/JuceDeviceSelector.cmake)
include(cmake/JucePunchUndo.cmake)
include(cmake/TracktionClipLock.cmake)
include(cmake/TracktionVmi.cmake)
include(cmake/TracktionHybridMidi.cmake)
include(cmake/TracktionSoundFont.cmake)
include(cmake/TracktionEffectMeter.cmake)
include(cmake/TracktionDrumMaster.cmake)
include(cmake/TracktionLinuxAudio.cmake)
include(cmake/TracktionProjectMedia.cmake)
include(cmake/TracktionVst3State.cmake)
include(cmake/TracktionMetronome.cmake)
include(cmake/TracktionTransportStart.cmake)
include(cmake/TracktionAudioPunch.cmake)
include(cmake/TracktionMidiPunch.cmake)
include(cmake/Batch2Effects.cmake)

set(SIMPLEDAW_ASIO_SDK "" CACHE PATH "Optional directory containing iasiodrv.h")

set(revisions_file "${CMAKE_CURRENT_SOURCE_DIR}/../SOURCE-REVISIONS.txt")
if(WIN32 AND NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/.git" AND EXISTS "${revisions_file}")
    # The extracted archive can be nested inside a different Git checkout.
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${revisions_file}")
    file(STRINGS "${revisions_file}" app_revision REGEX "^SimpleDAW @ ")
    string(REGEX REPLACE "^SimpleDAW @ " "" SIMPLEDAW_DIAGNOSTIC_BUILD "${app_revision}")
    string(LENGTH "${SIMPLEDAW_DIAGNOSTIC_BUILD}" revision_length)
    if(NOT revision_length EQUAL 40 OR NOT SIMPLEDAW_DIAGNOSTIC_BUILD MATCHES "^[0-9a-f]+$")
        message(FATAL_ERROR "Expected one full SimpleDAW commit SHA in SOURCE-REVISIONS.txt")
    endif()
else()
    execute_process(COMMAND git rev-parse HEAD WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
        OUTPUT_VARIABLE SIMPLEDAW_DIAGNOSTIC_BUILD OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
    if(NOT SIMPLEDAW_DIAGNOSTIC_BUILD)
        set(SIMPLEDAW_DIAGNOSTIC_BUILD "unknown")
    endif()
endif()
set(SIMPLEDAW_RELEASE_VERSION "${PROJECT_VERSION}")

juce_add_gui_app(SimpleDAW PRODUCT_NAME "SimpleDAW" VERSION "${PROJECT_VERSION}")
if(WIN32)
    target_sources(SimpleDAW PRIVATE src/WindowsTelemetry.cpp)
    target_link_libraries(SimpleDAW PRIVATE psapi)
    set_target_properties(SimpleDAW PROPERTIES OUTPUT_NAME "SimpleDAW-v${SIMPLEDAW_RELEASE_VERSION}")
    # Regenerate JUCE's version resource when its input changes in an existing build.
    get_target_property(juce_sources SimpleDAW JUCE_GENERATED_SOURCES_DIRECTORY)
    get_target_property(juce_info SimpleDAW JUCE_INFO_FILE)
    add_custom_command(OUTPUT "${juce_sources}/SimpleDAW_resources.rc" APPEND DEPENDS "${juce_info}")

    string(CONFIGURE [=[
{
  "version": "@PROJECT_VERSION@",
  "sourceSha": "@SIMPLEDAW_DIAGNOSTIC_BUILD@",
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
target_sources(SimpleDAW PRIVATE src/Main.cpp src/PianoRoll.h tests/EffectsFoundation.cpp)
target_compile_features(SimpleDAW PRIVATE cxx_std_20)
target_include_directories(SimpleDAW PRIVATE src)
target_compile_definitions(SimpleDAW PRIVATE
    SIMPLEDAW_DIAGNOSTIC_BUILD="${SIMPLEDAW_DIAGNOSTIC_BUILD}"
    SIMPLEDAW_RELEASE_VERSION="${SIMPLEDAW_RELEASE_VERSION}"
    JUCE_PLUGINHOST_VST3=1 JUCE_USE_CURL=0 JUCE_WEB_BROWSER=0
    JUCE_MODAL_LOOPS_PERMITTED=1 TRACKTION_ENABLE_TIMESTRETCH_SOUNDTOUCH=1)
if(MSVC)
    # RAT's math_approx headers use the Microsoft CRT's optional M_PI and M_PI_2.
    target_compile_definitions(SimpleDAW PRIVATE _USE_MATH_DEFINES)
    target_compile_options(SimpleDAW PRIVATE /utf-8)
endif()
target_link_libraries(SimpleDAW PRIVATE tracktion::tracktion_engine juce::juce_audio_utils)
set(SIMPLEDAW_FLUIDSYNTH_ROOT "" CACHE PATH "Private MSVC FluidSynth installation")
if(CMAKE_SYSTEM_NAME STREQUAL "Linux" OR (MSVC AND SIMPLEDAW_FLUIDSYNTH_ROOT))
    set(SIMPLEDAW_SOUNDFONT_DEFAULT ON)
else()
    set(SIMPLEDAW_SOUNDFONT_DEFAULT OFF)
endif()
option(SIMPLEDAW_ENABLE_SOUNDFONT "Enable FluidSynth in the application" ${SIMPLEDAW_SOUNDFONT_DEFAULT})
option(SIMPLEDAW_TEST_SOUNDFONT "Build the standalone FluidSynth renderer check" OFF)

function(simpledaw_link_fluidsynth target)
    if(MSVC)
        if(NOT IS_ABSOLUTE "${SIMPLEDAW_FLUIDSYNTH_ROOT}")
            message(FATAL_ERROR "Set SIMPLEDAW_FLUIDSYNTH_ROOT to the private Windows install prefix")
        endif()
        set(FluidSynth_DIR "${SIMPLEDAW_FLUIDSYNTH_ROOT}/lib/cmake/fluidsynth")
        find_package(FluidSynth 2.4.4 EXACT CONFIG REQUIRED PATHS "${FluidSynth_DIR}" NO_DEFAULT_PATH)
        if(NOT FLUIDSYNTH_IS_SHARED)
            message(FATAL_ERROR "Windows SoundFont support requires a replaceable FluidSynth DLL")
        endif()
        target_link_libraries(${target} PRIVATE FluidSynth::libfluidsynth)
        file(GLOB runtime_dlls CONFIGURE_DEPENDS "${SIMPLEDAW_FLUIDSYNTH_ROOT}/bin/*.dll")
        add_custom_command(TARGET ${target} POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different ${runtime_dlls} "$<TARGET_FILE_DIR:${target}>"
            VERBATIM)
    else()
        if(NOT TARGET PkgConfig::FLUIDSYNTH)
            find_package(PkgConfig REQUIRED)
            pkg_check_modules(FLUIDSYNTH REQUIRED IMPORTED_TARGET fluidsynth>=2.3)
        endif()
        target_link_libraries(${target} PRIVATE PkgConfig::FLUIDSYNTH)
    endif()
endfunction()

if(SIMPLEDAW_ENABLE_SOUNDFONT)
    simpledaw_link_fluidsynth(SimpleDAW)
    target_sources(SimpleDAW PRIVATE src/SoundFontRenderContext.cpp)
    target_compile_definitions(SimpleDAW PRIVATE SIMPLEDAW_ENABLE_SOUNDFONT=1)
    target_link_libraries(SimpleDAW PRIVATE juce::juce_cryptography)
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

if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND EXISTS "/opt/simpledaw/lame/bin/lame")
    add_custom_command(TARGET SimpleDAW POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different /opt/simpledaw/lame/bin/lame "$<TARGET_FILE_DIR:SimpleDAW>/lame"
        VERBATIM)
endif()
set(SIMPLEDAW_LAME_EXECUTABLE "" CACHE FILEPATH "Pinned LAME executable to bundle beside SimpleDAW")
if(WIN32 AND SIMPLEDAW_LAME_EXECUTABLE)
    if(NOT EXISTS "${SIMPLEDAW_LAME_EXECUTABLE}")
        message(FATAL_ERROR "SIMPLEDAW_LAME_EXECUTABLE does not exist")
    endif()
    add_custom_command(TARGET SimpleDAW POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "${SIMPLEDAW_LAME_EXECUTABLE}" "$<TARGET_FILE_DIR:SimpleDAW>/lame.exe"
        VERBATIM)
endif()

add_custom_command(TARGET SimpleDAW POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${CMAKE_CURRENT_SOURCE_DIR}/assets/Drum Samples"
        "$<TARGET_FILE_DIR:SimpleDAW>/Drum Samples"
    VERBATIM)

include(CTest)
if(BUILD_TESTING)
    add_executable(SimpleDawVmiProtocolTest tests/VmiProtocol.cpp)
    target_include_directories(SimpleDawVmiProtocolTest PRIVATE src)
    target_compile_features(SimpleDawVmiProtocolTest PRIVATE cxx_std_20)
    add_test(NAME vmi_protocol COMMAND SimpleDawVmiProtocolTest)
    if(SIMPLEDAW_TEST_SOUNDFONT)
        add_executable(SimpleDawSoundFontRenderTest
            src/SoundFontRenderContext.cpp tests/SoundFontRenderContext.cpp)
        target_include_directories(SimpleDawSoundFontRenderTest PRIVATE src)
        target_compile_features(SimpleDawSoundFontRenderTest PRIVATE cxx_std_20)
        simpledaw_link_fluidsynth(SimpleDawSoundFontRenderTest)
        add_test(NAME soundfont_renderer COMMAND SimpleDawSoundFontRenderTest)
        if(NOT MSVC)
            set_tests_properties(soundfont_renderer PROPERTIES SKIP_RETURN_CODE 77)
        endif()
    endif()
    add_executable(SimpleDawDrumVoicesTest tests/DrumVoices.cpp)
    target_include_directories(SimpleDawDrumVoicesTest PRIVATE src)
    target_compile_features(SimpleDawDrumVoicesTest PRIVATE cxx_std_20)
    if(SIMPLEDAW_ENABLE_SOUNDFONT)
        add_test(NAME soundfont_application COMMAND SimpleDAW --soundfont-test)
        set_tests_properties(soundfont_application PROPERTIES TIMEOUT 90)
        if(NOT MSVC)
            set_tests_properties(soundfont_application PROPERTIES SKIP_RETURN_CODE 77)
        endif()
    endif()
    add_executable(SimpleDawTunerTest tests/ChromaticTuner.cpp)
    target_include_directories(SimpleDawTunerTest PRIVATE src)
    target_compile_features(SimpleDawTunerTest PRIVATE cxx_std_20)
    add_test(NAME tuner_pitch COMMAND SimpleDawTunerTest)
    add_test(NAME drum_voices COMMAND SimpleDawDrumVoicesTest)

    add_test(NAME project_integrity COMMAND SimpleDAW --project-integrity-test)
    add_test(NAME clip_integrity COMMAND SimpleDAW --clip-integrity-test)
    add_test(NAME midi_data COMMAND SimpleDAW --midi-data-test)
    add_test(NAME recording_integrity COMMAND SimpleDAW --recording-integrity-test)
    add_test(NAME edit_history COMMAND SimpleDAW --edit-history-test)
    add_test(NAME mixer_history COMMAND SimpleDAW --mixer-history-test)
    add_test(NAME hosted_transport COMMAND SimpleDAW --hosted-transport-test)
    add_test(NAME routing COMMAND SimpleDAW --routing-test)
    add_test(NAME routing_export COMMAND SimpleDAW --routing-export-test)
    add_test(NAME automation COMMAND SimpleDAW --automation-test)
    add_test(NAME plugin_state COMMAND SimpleDAW --plugin-state-test)
    add_test(NAME effect_state COMMAND SimpleDAW --effect-state-test)
    add_test(NAME effects_dsp COMMAND SimpleDAW --effects-dsp-test)
    add_test(NAME amplifiers COMMAND SimpleDAW --amplifiers-test)
    add_test(NAME modulation_drive COMMAND SimpleDAW --modulation-drive-test)
    add_test(NAME drums COMMAND SimpleDAW --drums-test)
    add_test(NAME diagnostic_recorder COMMAND SimpleDAW --diagnostic-recorder-test)
    add_test(NAME vmi_application COMMAND SimpleDAW --vmi-application-test)
    # Bound every test, including standalone executables and DSP tests.
    set_tests_properties(vmi_protocol tuner_pitch drum_voices effects_dsp amplifiers modulation_drive
        PROPERTIES TIMEOUT 90)
    if(SIMPLEDAW_TEST_SOUNDFONT)
        set_tests_properties(soundfont_renderer PROPERTIES TIMEOUT 90)
    endif()
    set_tests_properties(project_integrity clip_integrity midi_data recording_integrity
        edit_history mixer_history hosted_transport routing routing_export automation
        plugin_state effect_state drums diagnostic_recorder vmi_application PROPERTIES TIMEOUT 60)
endif()
