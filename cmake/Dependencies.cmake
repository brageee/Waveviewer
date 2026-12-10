# Third-party dependencies.
#
# Strategy: prefer an installed package (apt / pacman / brew); if it is not
# found, fetch a pinned release with FetchContent and build it as part of the
# project. FFTW has no fallback: building it from source is slow and every
# package manager ships it (libfftw3-dev, mingw-w64-ucrt-x86_64-fftw, fftw).

include(FetchContent)

option(WAVEVIEWER_FETCH_DEPS "Download glfw / liquid-dsp if not installed" ON)

# Everything in this project is linked statically. Declaring the cache option
# here also stops liquid-dsp's option(BUILD_SHARED_LIBS ... ON) from flipping
# our own libraries (glad, ...) to DLLs.
option(BUILD_SHARED_LIBS "Build shared libraries" OFF)

# On Windows prefer static archives (.a) over DLL import libraries so the
# resulting waveviewer.exe runs without shipping glfw/fftw DLLs alongside it.
if(WIN32)
    option(WAVEVIEWER_STATIC_DEPS "Prefer static glfw/fftw libraries" ON)
else()
    option(WAVEVIEWER_STATIC_DEPS "Prefer static glfw/fftw libraries" OFF)
endif()
if(WAVEVIEWER_STATIC_DEPS)
    set(_wv_saved_suffixes ${CMAKE_FIND_LIBRARY_SUFFIXES})
    set(CMAKE_FIND_LIBRARY_SUFFIXES .a .lib)
endif()

# ---------------------------------------------------------------------------
# OpenGL
# ---------------------------------------------------------------------------
find_package(OpenGL REQUIRED)

# ---------------------------------------------------------------------------
# GLFW
# ---------------------------------------------------------------------------
if(WAVEVIEWER_STATIC_DEPS)
    # The glfw3 CMake package of most distributions points at the shared
    # library, so look for the static archive directly.
    find_library(GLFW3_STATIC_LIBRARY NAMES glfw3)
    find_path(GLFW3_INCLUDE_DIR GLFW/glfw3.h)
    if(GLFW3_STATIC_LIBRARY AND GLFW3_INCLUDE_DIR)
        add_library(glfw STATIC IMPORTED)
        set_target_properties(glfw PROPERTIES
            IMPORTED_LOCATION             "${GLFW3_STATIC_LIBRARY}"
            INTERFACE_INCLUDE_DIRECTORIES "${GLFW3_INCLUDE_DIR}")
        if(WIN32)
            set_property(TARGET glfw PROPERTY INTERFACE_LINK_LIBRARIES gdi32)
        endif()
        message(STATUS "Using static glfw3: ${GLFW3_STATIC_LIBRARY}")
    endif()
else()
    find_package(glfw3 3.3 QUIET)
endif()
if(NOT TARGET glfw)
    if(NOT WAVEVIEWER_FETCH_DEPS)
        message(FATAL_ERROR "glfw3 not found and WAVEVIEWER_FETCH_DEPS=OFF")
    endif()
    message(STATUS "glfw3 not found, fetching glfw 3.5.1")
    set(GLFW_BUILD_DOCS     OFF CACHE BOOL "" FORCE)
    set(GLFW_BUILD_TESTS    OFF CACHE BOOL "" FORCE)
    set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
    set(GLFW_INSTALL        OFF CACHE BOOL "" FORCE)
    FetchContent_Declare(glfw
        GIT_REPOSITORY https://github.com/glfw/glfw.git
        GIT_TAG        3.5.1
        GIT_SHALLOW    TRUE)
    FetchContent_MakeAvailable(glfw)
elseif(glfw3_VERSION)
    message(STATUS "Using installed glfw3 ${glfw3_VERSION}")
endif()

# ---------------------------------------------------------------------------
# FFTW (single precision)
# ---------------------------------------------------------------------------
find_package(FFTW REQUIRED)
if(NOT TARGET FFTW::fftw3f)
    add_library(FFTW::fftw3f UNKNOWN IMPORTED)
    set_target_properties(FFTW::fftw3f PROPERTIES
        IMPORTED_LOCATION             "${FFTW_LIBRARIES}"
        INTERFACE_INCLUDE_DIRECTORIES "${FFTW_INCLUDES}")
endif()

# ---------------------------------------------------------------------------
# liquid-dsp
# ---------------------------------------------------------------------------
find_package(LIQUID QUIET)
if(LIQUID_FOUND)
    message(STATUS "Using installed liquid-dsp: ${LIQUID_LIBRARIES}")
    add_library(liquid::liquid UNKNOWN IMPORTED)
    set_target_properties(liquid::liquid PROPERTIES
        IMPORTED_LOCATION             "${LIQUID_LIBRARIES}"
        INTERFACE_INCLUDE_DIRECTORIES "${LIQUID_INCLUDES}")
else()
    if(NOT WAVEVIEWER_FETCH_DEPS)
        message(FATAL_ERROR "liquid-dsp not found and WAVEVIEWER_FETCH_DEPS=OFF")
    endif()
    message(STATUS "liquid-dsp not found, fetching liquid-dsp v1.8.4")
    # Build liquid as a static library inside our tree; skip its extras.
    set(BUILD_EXAMPLES    OFF CACHE BOOL "" FORCE)
    set(BUILD_AUTOTESTS   OFF CACHE BOOL "" FORCE)
    set(BUILD_BENCHMARKS  OFF CACHE BOOL "" FORCE)
    set(BUILD_SANDBOX     OFF CACHE BOOL "" FORCE)
    set(BUILD_DOC         OFF CACHE BOOL "" FORCE)
    set(ENABLE_TIMESTAMPS OFF CACHE BOOL "" FORCE)
    set(ENABLE_COLOR      OFF CACHE BOOL "" FORCE)
    # liquid's SIMD detection compiles for the *host* CPU (e.g. -mavx2), which
    # makes the binary non-portable. Only allow it when native arch is wanted.
    set(ENABLE_SIMD ${WAVEVIEWER_NATIVE_ARCH} CACHE BOOL "" FORCE)
    set(BUILD_STATIC_LIBS ON CACHE BOOL "" FORCE)
    find_package(Git REQUIRED)
    FetchContent_Declare(liquid
        GIT_REPOSITORY https://github.com/jgaeddert/liquid-dsp.git
        GIT_TAG        v1.8.4
        GIT_SHALLOW    TRUE
        # Windows (MinGW) portability: getrusage() and strsep() replacements
        PATCH_COMMAND  ${CMAKE_COMMAND}
            -DGIT_EXECUTABLE=${GIT_EXECUTABLE}
            -DPATCH=${CMAKE_CURRENT_LIST_DIR}/patches/liquid-dsp-1.8.4-windows.patch
            -P ${CMAKE_CURRENT_LIST_DIR}/patches/ApplyPatch.cmake
        EXCLUDE_FROM_ALL)
    FetchContent_MakeAvailable(liquid)
    if(NOT TARGET liquid::liquid)
        add_library(liquid::liquid ALIAS liquid-static)
    endif()
endif()

if(WAVEVIEWER_STATIC_DEPS)
    set(CMAKE_FIND_LIBRARY_SUFFIXES ${_wv_saved_suffixes})
endif()
