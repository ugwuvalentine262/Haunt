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
# with a non-zero code or does not produce both output files. A second run with
# "schema_file": null checks that the optional schema file is really skipped.
#
# The input file must contain the MANDATORY "goal_id" (an unsigned 64-bit
# integer). This script therefore also checks that
#   * the goal_id ends up in the schema file, even at the largest uint64 value
#     (18446744073709551615), which proves it is not rounded through a double,
#   * a missing, negative, fractional or too-large goal_id makes Haunt fail
#     (exit code 1) instead of silently generating data.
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
# goal_id is deliberately the largest uint64 value: 2^64 - 1. A double cannot
# hold it exactly, so this also proves the exact 64-bit reading works.
set(max_goal_id 18446744073709551615)

file(WRITE "${WORKDIR}/input.json" "{
  \"goal_id\": ${max_goal_id},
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

# RESULT_VARIABLE holds a number if Haunt ran, or a text message (for example
# "permission denied") if the system could not start it at all.
if(NOT exit_code EQUAL 0)
    if(exit_code MATCHES "^[0-9]+$")
        message(FATAL_ERROR "haunt exited with code ${exit_code}")
    endif()
    message(FATAL_ERROR
        "haunt could not be started (${exit_code}).\n"
        "If the build folder is on a drive or folder that does not allow "
        "running programs (for example Android shared storage in Termux, "
        "or a noexec mount), build somewhere else, e.g. "
        "make BUILD_DIR=$ENV{HOME}/haunt-build")
endif()

foreach(name samples.json schema.json)
    if(NOT EXISTS "${WORKDIR}/${name}")
        message(FATAL_ERROR "expected output file was not written: ${name}")
    endif()
endforeach()

# The schema must contain the goal_id exactly as given, next to x, y and args.
# string(FIND) returns -1 when the text is not found.
file(READ "${WORKDIR}/schema.json" schema_text)
foreach(field x y args)
    string(FIND "${schema_text}" "\"${field}\":" found)
    if(found EQUAL -1)
        message(FATAL_ERROR "schema file has no \"${field}\" field")
    endif()
endforeach()
string(FIND "${schema_text}" "\"goal_id\": ${max_goal_id}" found)
if(found EQUAL -1)
    message(FATAL_ERROR
        "schema file does not contain \"goal_id\": ${max_goal_id} (exact, unrounded)")
endif()

# ---- Second run: schema_file set to null -> the schema must be skipped -------
# "schema_file" is optional. With null (or a missing field) Haunt must still
# succeed, write the samples, and NOT write a schema file.
set(skip_dir "${WORKDIR}/no-schema")
file(MAKE_DIRECTORY "${skip_dir}")
file(WRITE "${skip_dir}/input.json" "{
  \"goal_id\": 7,
  \"decay_rate\": 0.5,
  \"num_samples\": 100,
  \"samples_file\": \"${skip_dir}/samples.json\",
  \"schema_file\": null
}
")
execute_process(
    COMMAND "${HAUNT}" "${skip_dir}/input.json"
    RESULT_VARIABLE exit_code
    OUTPUT_QUIET
    ERROR_QUIET)
if(NOT exit_code EQUAL 0)
    message(FATAL_ERROR "haunt failed with schema_file null (${exit_code})")
endif()
if(NOT EXISTS "${skip_dir}/samples.json")
    message(FATAL_ERROR "samples file was not written when the schema is skipped")
endif()
if(EXISTS "${skip_dir}/schema.json")
    message(FATAL_ERROR "a schema file was written although schema_file is null")
endif()

# ---- Third part: an invalid goal_id must be rejected ---------------------------
# Each case is a goal_id line (or nothing at all) that Haunt must refuse with
# exit code 1. "missing" means the goal_id field is left out completely.
set(bad_dir "${WORKDIR}/bad-goal-id")
file(MAKE_DIRECTORY "${bad_dir}")
# The bracket argument [=["7"]=] is CMake's way of writing the text "7" (with
# the quotes) without any escaping: a string value instead of a number.
foreach(bad_value missing -7 7.5 7e0 [=["7"]=] null 18446744073709551616)
    if(bad_value STREQUAL "missing")
        set(goal_line "")
    else()
        set(goal_line "\"goal_id\": ${bad_value},")
    endif()
    file(WRITE "${bad_dir}/input.json" "{
  ${goal_line}
  \"decay_rate\": 0.5,
  \"num_samples\": 10,
  \"samples_file\": \"${bad_dir}/samples.json\"
}
")
    execute_process(
        COMMAND "${HAUNT}" "${bad_dir}/input.json"
        RESULT_VARIABLE exit_code
        OUTPUT_QUIET
        ERROR_QUIET)
    if(NOT exit_code EQUAL 1)
        message(FATAL_ERROR
            "haunt accepted the invalid goal_id '${bad_value}' (exit code ${exit_code}, expected 1)")
    endif()
endforeach()

message(STATUS "smoke test passed: dataset and schema (with goal_id) generated; schema skipped with null; bad goal_id rejected")
