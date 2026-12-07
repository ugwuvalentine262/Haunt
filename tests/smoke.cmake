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
#
# It also checks the "x" groups of the schema (see "THE X GROUPS" in haunt.cpp):
#   * there are exactly 75 groups (25 sets of squares times 3 states),
#   * every group is non-empty, sorted ascending, free of repeats and inside
#     [0, 26]; group names are unique and none equals a key of "y",
#   * on a generated dataset of 2000 samples (at least 1000 are required),
#     every group overlaps SOME sample and misses SOME other sample. A group
#     that overlaps every sample can never route a sample to the right, so the
#     learner finds no valid split. That was the bug of the old whole-square
#     groups ("row_1", "not_row_1", ...), and this check stops it returning.
#     A built-in self-test proves that the check really catches such a group.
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

# ---- The "x" groups of the schema --------------------------------------------
# The file is read as text and picked apart with regular expressions, because
# string(JSON) needs CMake 3.19 and this project supports CMake 3.17.
#
# Square brackets are first replaced by < and >. CMake treats [ and ] specially
# inside lists, and the matches below are kept in lists, so brackets would
# confuse it. The schema looks like this (one group per line):
#     "x": {
#         "row_1_empty": [0, 3, 6],
#         ...
#     },
#     "y": {
#         "square_1": [0, 1, 2],
#         ...
#     },
#     "args": [[...]]
string(REPLACE "[" "<" schema_flat "${schema_text}")
string(REPLACE "]" ">" schema_flat "${schema_flat}")

# Cut out the text of the "x" object and of the "y" object.
string(FIND "${schema_flat}" "\"x\": {" x_begin)
string(FIND "${schema_flat}" "\"y\": {" y_begin)
string(FIND "${schema_flat}" "\"args\":" args_begin)
if(x_begin EQUAL -1 OR y_begin EQUAL -1 OR args_begin EQUAL -1
   OR NOT x_begin LESS y_begin OR NOT y_begin LESS args_begin)
    message(FATAL_ERROR "schema file does not have \"x\", \"y\" and \"args\" in this order")
endif()
math(EXPR x_length "${y_begin} - ${x_begin}")
math(EXPR y_length "${args_begin} - ${y_begin}")
string(SUBSTRING "${schema_flat}" ${x_begin} ${x_length} x_text)
string(SUBSTRING "${schema_flat}" ${y_begin} ${y_length} y_text)

# One entry looks like   "row_1_empty": <0, 3, 6>   (after the replacement).
set(entry_regex "\"[A-Za-z0-9_]+\": <[0-9, ]*>")
string(REGEX MATCHALL "${entry_regex}" x_entries "${x_text}")
string(REGEX MATCHALL "${entry_regex}" y_entries "${y_text}")

# The names of the y entries (square_1 .. square_9).
set(y_names "")
foreach(entry IN LISTS y_entries)
    string(REGEX REPLACE "^\"([A-Za-z0-9_]+)\": <.*$" "\\1" y_name "${entry}")
    list(APPEND y_names "${y_name}")
endforeach()
list(LENGTH y_names y_count)
if(NOT y_count EQUAL 9)
    message(FATAL_ERROR "expected 9 entries in \"y\", found ${y_count}")
endif()

# Check 1: exactly 75 groups (24 line + 24 "not"/combined + 27 square groups).
list(LENGTH x_entries x_count)
if(NOT x_count EQUAL 75)
    message(FATAL_ERROR "expected 75 groups in \"x\", found ${x_count}")
endif()

# Check 2: for every group, the indices are non-empty, strictly ascending
# (which means sorted AND without repeats) and inside [0, 26]; the name does
# not collide with a "y" key. The indices of each group are remembered in the
# variable group_indices_<name> for the overlap check further down.
set(x_names "")
foreach(entry IN LISTS x_entries)
    string(REGEX REPLACE "^\"([A-Za-z0-9_]+)\": <.*$" "\\1" group_name "${entry}")
    string(REGEX REPLACE "^.*: <([0-9, ]*)>$" "\\1" group_text "${entry}")
    string(REPLACE ", " ";" group_indices "${group_text}")

    list(APPEND x_names "${group_name}")
    set(group_indices_${group_name} "${group_indices}")

    list(FIND y_names "${group_name}" y_clash)
    if(NOT y_clash EQUAL -1)
        message(FATAL_ERROR "x group '${group_name}' has the same name as a y key")
    endif()

    list(LENGTH group_indices index_count)
    if(index_count EQUAL 0)
        message(FATAL_ERROR "x group '${group_name}' is empty")
    endif()
    set(previous -1)
    foreach(index IN LISTS group_indices)
        if(index LESS 0 OR index GREATER 26)
            message(FATAL_ERROR "x group '${group_name}': index ${index} is outside [0, 26]")
        endif()
        # "not greater than the previous index" catches both a repeat (equal)
        # and a wrong order (smaller).
        if(NOT index GREATER previous)
            message(FATAL_ERROR
                "x group '${group_name}' is not sorted ascending without repeats "
                "(${index} follows ${previous})")
        endif()
        set(previous ${index})
    endforeach()
endforeach()

# Check 3: the group names are unique.
set(unique_names ${x_names})
list(REMOVE_DUPLICATES unique_names)
list(LENGTH unique_names unique_count)
if(NOT unique_count EQUAL x_count)
    message(FATAL_ERROR "the names of the x groups are not unique")
endif()

# ---- A bigger dataset: does every group split the samples? --------------------
# The learner sends a sample LEFT when it shares at least one index with a
# group, and RIGHT otherwise. A group is only useful if both happen. This part
# generates 2000 samples (the check needs at least 1000, so that rare states
# have the chance to appear) and verifies, for every group, that some sample
# overlaps it and some sample does not.
set(coverage_dir "${WORKDIR}/coverage")
file(MAKE_DIRECTORY "${coverage_dir}")
file(WRITE "${coverage_dir}/input.json" "{
  \"goal_id\": 7,
  \"decay_rate\": 0.5,
  \"num_samples\": 2000,
  \"samples_file\": \"${coverage_dir}/samples.json\",
  \"schema_file\": null
}
")
execute_process(
    COMMAND "${HAUNT}" "${coverage_dir}/input.json"
    RESULT_VARIABLE exit_code
    OUTPUT_QUIET
    ERROR_QUIET)
if(NOT exit_code EQUAL 0)
    message(FATAL_ERROR "haunt failed while generating the coverage dataset (${exit_code})")
endif()

# Every sample ends with its index list, written as   [2, 4, 6, ..., 24]]
# (after the bracket replacement: <2, 4, 6, ..., 24>>). The certainty and the
# "square_K" label contain other characters, so they never match.
file(READ "${coverage_dir}/samples.json" samples_text)
string(REPLACE "[" "<" samples_flat "${samples_text}")
string(REPLACE "]" ">" samples_flat "${samples_flat}")
string(REGEX MATCHALL "<[0-9, ]+>>" sample_blobs "${samples_flat}")
list(LENGTH sample_blobs sample_count)
if(sample_count LESS 1000)
    message(FATAL_ERROR "coverage check needs at least 1000 samples, found ${sample_count}")
endif()

# Turn every sample into a key such as ",2,4,6,9,14,16,18,21,24," so that
# "does the sample contain index 14?" becomes a plain text search for ",14,"
# (the commas around it stop 1 from matching inside 14).
set(sample_keys "")
foreach(blob IN LISTS sample_blobs)
    string(REGEX REPLACE "[<>]" "" blob_text "${blob}")
    string(REPLACE ", " ";" blob_indices "${blob_text}")
    list(LENGTH blob_indices blob_length)
    if(NOT blob_length EQUAL 9)
        message(FATAL_ERROR "a sample lists ${blob_length} indices instead of 9: ${blob_text}")
    endif()
    string(REPLACE " " "" blob_key "${blob_text}")
    list(APPEND sample_keys ",${blob_key},")
endforeach()

# Sets <out_hit> to TRUE if at least one sample shares an index with the group,
# and <out_miss> to TRUE if at least one sample shares none. "indices" is the
# group's index list (pass it in quotes so it stays ONE argument). The samples
# come from sample_keys above (a function can read the variables of the script
# that calls it). The loop stops as soon as both answers are known.
function(group_coverage indices out_hit out_miss)
    set(hit FALSE)
    set(miss FALSE)
    foreach(key IN LISTS sample_keys)
        set(overlaps FALSE)
        foreach(index IN LISTS indices)
            string(FIND "${key}" ",${index}," position)
            if(NOT position EQUAL -1)
                set(overlaps TRUE)
                break()
            endif()
        endforeach()
        if(overlaps)
            set(hit TRUE)
        else()
            set(miss TRUE)
        endif()
        if(hit AND miss)
            break()
        endif()
    endforeach()
    set(${out_hit} ${hit} PARENT_SCOPE)
    set(${out_miss} ${miss} PARENT_SCOPE)
endfunction()

# Self-test of the check: a group holding all three states of square 1 (the
# kind of group the old schema had) overlaps EVERY sample, so the check must
# see "no sample misses it". If it does not, the check itself is broken.
group_coverage("0;1;2" degenerate_hit degenerate_miss)
if(NOT degenerate_hit OR degenerate_miss)
    message(FATAL_ERROR
        "the coverage check is broken: the whole-square group [0, 1, 2] must overlap "
        "every sample")
endif()

# The real check, for each of the 75 groups.
foreach(group_name IN LISTS x_names)
    group_coverage("${group_indices_${group_name}}" group_hit group_miss)
    if(NOT group_hit)
        message(FATAL_ERROR
            "no sample overlaps x group '${group_name}' (${sample_count} samples): "
            "it would send every sample to the right")
    endif()
    if(NOT group_miss)
        message(FATAL_ERROR
            "every sample overlaps x group '${group_name}' (${sample_count} samples): "
            "it would send every sample to the left, so the learner finds no valid split")
    endif()
endforeach()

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

message(STATUS "smoke test passed: dataset and schema (with goal_id) generated; 75 valid x groups, each splitting ${sample_count} samples; schema skipped with null; bad goal_id rejected")
