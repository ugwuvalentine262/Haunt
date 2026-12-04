# =============================================================================
# CMakeLists.txt - build description for Haunt
# =============================================================================
#
# Haunt is a single-file C++17 program (haunt.cpp) that generates tic-tac-toe
# self-play training data for PhantomX. It has no third-party dependencies:
# only the C++ standard library is needed.
#
# It works the same on Windows (MSVC, MinGW), macOS and Linux. Easiest ways
# to build, all equivalent:
#
#   cmake -P build.cmake      # one command, needs only CMake (any platform)
#   make                      # one command, if GNU make is available
#
# or by hand:
#
#   cmake -S . -B build -DCMAKE_BUILD_TYPE=Release   # configure
#   cmake --build build --config Release             # compile
#
# `-S .` is the source directory (where this file lives) and `-B build` is the
# directory where all generated files go, so the source tree stays clean
# ("out-of-source build").
# =============================================================================

# Oldest CMake that understands everything used below (`cmake -E rm`, used by
# the Makefile, needs 3.17). 3.17 (2020) is old enough to be available almost
# everywhere and supports CXX_STANDARD 17.
cmake_minimum_required(VERSION 3.17)

# Name, version and language of the project. Declaring only CXX means CMake
# will not go looking for a C compiler that we do not need.
project(Haunt
    VERSION 1.0.0
    DESCRIPTION "Tic-tac-toe self-play data generator for PhantomX"
    LANGUAGES CXX)

# ---- Language standard -------------------------------------------------------
# haunt.cpp is written for C++17. REQUIRED makes configuration fail with a
# clear message if the compiler is too old, instead of silently falling back
# to an older standard. EXTENSIONS OFF asks for -std=c++17 rather than the
# GNU dialect (-std=gnu++17), which keeps the code portable across compilers.
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# ---- Default build type ------------------------------------------------------
# A "build type" selects a bundle of compiler flags. Haunt can play millions
# of games, so speed matters: if the user did not pick a build type, use
# Release (optimised, -O3 -DNDEBUG). Multi-config generators (Visual Studio,
# Xcode) choose the type at build time instead, so they are skipped here.
get_property(HAUNT_IS_MULTI_CONFIG GLOBAL PROPERTY GENERATOR_IS_MULTI_CONFIG)
if(NOT HAUNT_IS_MULTI_CONFIG AND NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release CACHE STRING
        "Build type (Debug, Release, RelWithDebInfo, MinSizeRel)" FORCE)
endif()

# ---- The executable ----------------------------------------------------------
# Build an executable called "haunt" from the single source file.
add_executable(haunt haunt.cpp)

# ---- Where the program ends up -----------------------------------------------
# Always put the finished program in <build dir>/bin, on every platform.
# Visual Studio and Xcode normally add a per-configuration subfolder
# (build/Release/...), which makes the location depend on the compiler. Writing
# the path inside $<1:...> (a generator expression that is always "true") stops
# CMake from adding that subfolder, so the result is always build/bin/haunt
# (build/bin/haunt.exe on Windows).
set_target_properties(haunt PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "$<1:${CMAKE_BINARY_DIR}/bin>")

# ---- Warnings ----------------------------------------------------------------
# Turn on helpful compiler warnings, as recommended in the header of haunt.cpp.
# The compiler ID tells us which flag spelling to use:
#   * MSVC (Visual Studio) uses /W4 style flags.
#   * GCC and Clang use -Wall -Wextra.
# PRIVATE means the flags apply only to this target, not to anything that
# might link against it.
if(CMAKE_CXX_COMPILER_ID STREQUAL "MSVC")
    target_compile_options(haunt PRIVATE /W4)
else()
    target_compile_options(haunt PRIVATE -Wall -Wextra)
endif()

# ---- Tests (optional) --------------------------------------------------------
# `ctest` (or `make check`) runs a quick end-to-end smoke test written as a
# CMake script, so it needs no shell and works on every platform.
enable_testing()
add_test(NAME smoke
    COMMAND "${CMAKE_COMMAND}"
            -DHAUNT=$<TARGET_FILE:haunt>
            -DWORKDIR=${CMAKE_BINARY_DIR}/smoke
            -P "${CMAKE_SOURCE_DIR}/tests/smoke.cmake")

# ---- Installation (optional) -------------------------------------------------
# `cmake --install build` (or `make install`) copies the program into
# <prefix>/bin. Use --prefix <dir> to choose another location than the default
# (/usr/local on Linux and macOS, Program Files on Windows).
install(TARGETS haunt RUNTIME DESTINATION bin)
