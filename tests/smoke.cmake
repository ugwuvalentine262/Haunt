# =============================================================================
# tests/smoke.cmake - cross-platform smoke test for Haunt
# =============================================================================
#
# Written in CMake's own scripting language so it runs identically on Windows,
# macOS and Linux (no shell, no `cat`, no `mktemp`). It is started by CTest
# (see add_test in CMakeLists.txt) as:
#
#   cmake -DHAUNT=<path to haunt> -DWORKDIR=<scratch dir> -P tests/smoke.cmake
#
# It writes a small input file, runs Haunt on it, and fails if Haunt exits
# with a non-zero code or does not produce both output files.
# =============================================================================

cmake_minimum_required(VERSION 3.17)

if(NOT HAUNT OR NOT WORKDIR)
    message(FATAL_ERROR "Pass -DHAUNT=<exe> and -DWORKDIR=<dir>")
endif()

# Start from a clean scratch directory so old output cannot hide a failure.
file(REMOVE_RECURSE "${WORKDIR}")
file(MAKE_DIRECTORY "${WORKDIR}")

# CMake always uses forward slashes in paths (even on Windows), which are also
# valid inside JSON strings, so the paths can be written as they are.
file(WRITE "${WORKDIR}/input.json" "{
  \"decay_rate\": 0.5,
  \"num_samples\": 100,
  \"samples_file\": \"${WORKDIR}/samples.json\",
  \"schema_file\": \"${WORKDIR}/schema.json\"
}
")

# Run Haunt. Its (long) console output is not needed here.
execute_process(
    COMMAND "${HAUNT}" "${WORKDIR}/input.json"
    RESULT_VARIABLE exit_code
    OUTPUT_QUIET
    ERROR_QUIET)

if(NOT exit_code EQUAL 0)
    message(FATAL_ERROR "haunt exited with code ${exit_code}")
endif()

foreach(name samples.json schema.json)
    if(NOT EXISTS "${WORKDIR}/${name}")
        message(FATAL_ERROR "expected output file was not written: ${name}")
    endif()
endforeach()

message(STATUS "smoke test passed: dataset and schema generated")
