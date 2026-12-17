# Writes the header reckoner_check reads its build from, run with cmake -P at every build. The file
# is written only when its text changes, so a build that changed nothing rebuilds nothing.
#
# Inputs: SOURCE_DIR (the repository), OUTPUT, COMPILER, BUILD_TYPE and SYSTEM.

find_program(WHIST_GIT git)

set(commit "unknown")

if(WHIST_GIT)
    # GIT_OPTIONAL_LOCKS=0 keeps `git status` from taking the index lock under a build that may be
    # running next to another git command.
    set(git ${CMAKE_COMMAND} -E env GIT_OPTIONAL_LOCKS=0 ${WHIST_GIT} -C ${SOURCE_DIR})

    execute_process(
        COMMAND ${git} rev-parse --short=12 HEAD
        OUTPUT_VARIABLE head
        OUTPUT_STRIP_TRAILING_WHITESPACE
        RESULT_VARIABLE headResult
        ERROR_QUIET)

    if(headResult EQUAL 0 AND NOT head STREQUAL "")
        set(commit ${head})

        execute_process(
            COMMAND ${git} status --porcelain --untracked-files=no
            OUTPUT_VARIABLE changes
            OUTPUT_STRIP_TRAILING_WHITESPACE
            RESULT_VARIABLE statusResult
            ERROR_QUIET)

        if(NOT statusResult EQUAL 0)
            set(commit "unknown")
        elseif(NOT changes STREQUAL "")
            set(commit "${commit}-dirty")
        endif()
    endif()
endif()

if(BUILD_TYPE STREQUAL "")
    set(BUILD_TYPE "none")
endif()

set(text "// Written by BuildInfo.cmake at build time.\n#pragma once\n")
string(APPEND text "#define WHIST_CHECK_COMMIT \"${commit}\"\n")
string(APPEND text "#define WHIST_CHECK_COMPILER \"${COMPILER}\"\n")
string(APPEND text "#define WHIST_CHECK_BUILD_TYPE \"${BUILD_TYPE}\"\n")
string(APPEND text "#define WHIST_CHECK_OS \"${SYSTEM}\"\n")

set(current "")

if(EXISTS "${OUTPUT}")
    file(READ "${OUTPUT}" current)
endif()

if(NOT current STREQUAL text)
    get_filename_component(directory "${OUTPUT}" DIRECTORY)
    file(MAKE_DIRECTORY "${directory}")
    file(WRITE "${OUTPUT}" "${text}")
endif()
