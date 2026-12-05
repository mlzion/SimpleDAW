cmake_minimum_required(VERSION 3.20)
project(WF5C4 LANGUAGES CXX C)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
option(WF5C4_FAST "Enable official A2 optimized path" ON)
foreach(required NAM_ROOT JUCE_ROOT)
    if(NOT IS_DIRECTORY "${${required}}")
        message(FATAL_ERROR "Set ${required} to the pinned source directory")
    endif()
endforeach()
file(GLOB nam_sources "${NAM_ROOT}/NAM/*.cpp" "${NAM_ROOT}/NAM/*.c" "${NAM_ROOT}/NAM/*/*.cpp")
set(juce_modules "${JUCE_ROOT}/modules")
add_executable(wf5c4 benchmark.cpp ${nam_sources}
    "${juce_modules}/juce_core/juce_core.cpp"
    "${juce_modules}/juce_core/juce_core_CompilationTime.cpp"
    "${juce_modules}/juce_audio_basics/juce_audio_basics.cpp"
    "${juce_modules}/juce_audio_formats/juce_audio_formats.cpp"
    "${juce_modules}/juce_dsp/juce_dsp.cpp")
target_include_directories(wf5c4 PRIVATE "../../src")
target_include_directories(wf5c4 SYSTEM PRIVATE "${NAM_ROOT}" "${NAM_ROOT}/Dependencies/eigen"
    "${NAM_ROOT}/Dependencies/nlohmann" "${juce_modules}")
target_compile_definitions(wf5c4 PRIVATE NAM_SAMPLE_FLOAT EIGEN_MPL2_ONLY JUCE_GLOBAL_MODULE_SETTINGS_INCLUDED=1
    JUCE_USE_CURL=0 JUCE_WEB_BROWSER=0 JUCE_USE_FLAC=0 JUCE_USE_OGGVORBIS=0)
if(WF5C4_FAST)
    target_compile_definitions(wf5c4 PRIVATE NAM_ENABLE_A2_FAST)
endif()
# GCC requires a qualified alias in the pinned upstream sample-rate wrapper.
set(wrapper "${NAM_ROOT}/Dependencies/AudioDSPTools/dsp/ResamplingContainer")
file(READ "${wrapper}/ResamplingContainer.h" header)
string(REPLACE "using LanczosResampler = LanczosResampler<" "using LanczosResampler = dsp::LanczosResampler<" header "${header}")
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/ResamplingContainer.h" "${header}")
target_include_directories(wf5c4 PRIVATE "${CMAKE_CURRENT_BINARY_DIR}" "${wrapper}")
find_package(Threads REQUIRED)
target_link_libraries(wf5c4 PRIVATE Threads::Threads ${CMAKE_DL_LIBS})
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    target_link_libraries(wf5c4 PRIVATE rt)
endif()
