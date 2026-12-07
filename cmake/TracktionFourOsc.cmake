# Extend the pinned Four Oscillator instrument through a small source patch.
find_package(Git REQUIRED)
set(four_osc_patch "${CMAKE_CURRENT_LIST_DIR}/TracktionFourOsc.patch")
execute_process(
    COMMAND "${GIT_EXECUTABLE}" apply --reverse --check "${four_osc_patch}"
    WORKING_DIRECTORY "${tracktion_SOURCE_DIR}"
    RESULT_VARIABLE four_osc_already_applied OUTPUT_QUIET ERROR_QUIET)
if(NOT four_osc_already_applied EQUAL 0)
    execute_process(
        COMMAND "${GIT_EXECUTABLE}" apply "${four_osc_patch}"
        WORKING_DIRECTORY "${tracktion_SOURCE_DIR}"
        RESULT_VARIABLE four_osc_result)
    if(NOT four_osc_result EQUAL 0)
        message(FATAL_ERROR "Could not apply the 4OSC patch. Configure with fresh pinned Tracktion sources.")
    endif()
endif()
configure_file("${CMAKE_CURRENT_LIST_DIR}/../src/FourOscModulation.h"
    "${tracktion_SOURCE_DIR}/modules/tracktion_engine/plugins/effects/SimpleDawFourOscModulation.h" COPYONLY)
