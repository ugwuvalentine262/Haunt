# =============================================================================
# build.cmake - ONE command that configures AND builds Haunt, on any platform
# =============================================================================
#
# Needs nothing but CMake (no make, no shell), so it works the same in
# Windows PowerShell / Command Prompt, macOS and Linux terminals:
#
#   cmake -P build.cmake
#
# Optional settings are passed with -D BEFORE -P:
#
#   cmake -DBUILD_TYPE=Debug -P build.cmake
#   cmake -DBUILD_DIR=out    -P build.cmake
#   cmake -DGENERATOR=Ninja  -P build.cmake
#
# The finished program is  <BUILD_DIR>/bin/haunt  (haunt.exe on Windows).
# =============================================================================

cmake_minimum_required(VERSION 3.17)

# ---- Settings (defaults) -----------------------------------------------------
if(NOT BUILD_DIR)
    set(BUILD_DIR build)
endif()
if(NOT BUILD_TYPE)
    set(BUILD_TYPE Release)
endif()

# This script's own folder is the project folder (where CMakeLists.txt is).
get_filename_component(SOURCE_DIR "${CMAKE_CURRENT_LIST_FILE}" DIRECTORY)

# Optionally choose a generator (e.g. Ninja); otherwise CMake picks its default.
set(generator_args "")
if(GENERATOR)
    set(generator_args -G "${GENERATOR}")
endif()

# ---- Step 1: configure -------------------------------------------------------
# ${CMAKE_COMMAND} is the path of the cmake executable running this script, so
# no PATH lookup is needed. The exit code of each step is checked and the
# script stops with an error message if a step fails.
message(STATUS "[haunt] Configuring (${BUILD_TYPE}) in ${BUILD_DIR}")
execute_process(
    COMMAND "${CMAKE_COMMAND}" -S "${SOURCE_DIR}" -B "${BUILD_DIR}"
            -DCMAKE_BUILD_TYPE=${BUILD_TYPE} ${generator_args}
    RESULT_VARIABLE result)
if(NOT result EQUAL 0)
    message(FATAL_ERROR "[haunt] configure step failed")
endif()

# ---- Step 2: build -----------------------------------------------------------
# --config selects the build type for multi-config generators (Visual Studio,
# Xcode); single-config generators (Makefiles, Ninja) simply ignore it.
message(STATUS "[haunt] Building")
execute_process(
    COMMAND "${CMAKE_COMMAND}" --build "${BUILD_DIR}" --config ${BUILD_TYPE} --parallel
    RESULT_VARIABLE result)
if(NOT result EQUAL 0)
    message(FATAL_ERROR "[haunt] build step failed")
endif()

message(STATUS "[haunt] Done. Run it with:  ${BUILD_DIR}/bin/haunt input.json")
