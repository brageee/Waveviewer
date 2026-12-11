cmake_minimum_required(VERSION 3.21)
project(waveviewer VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

option(WAVEVIEWER_NATIVE_ARCH  "Optimize for the build machine (-march=native)" OFF)
option(WAVEVIEWER_BUILD_TESTS  "Build unit tests" ON)
option(WAVEVIEWER_BUILD_GUI    "Build the GUI application" ON)

list(APPEND CMAKE_MODULE_PATH ${CMAKE_SOURCE_DIR}/cmake/Modules)
include(cmake/Dependencies.cmake)

# Common compile settings for our own code
add_library(waveviewer_options INTERFACE)
target_compile_definitions(waveviewer_options INTERFACE _USE_MATH_DEFINES)
if(MSVC)
    target_compile_options(waveviewer_options INTERFACE /W3 /permissive-)
else()
    target_compile_options(waveviewer_options INTERFACE -Wall)
    if(WAVEVIEWER_NATIVE_ARCH)
        target_compile_options(waveviewer_options INTERFACE -march=native)
    endif()
endif()

###############################################################################
# Core: signal processing, no GUI dependencies (unit-tested)
###############################################################################
add_library(waveviewer_core STATIC
    processing/Filter.cpp
    processing/Transformations.cpp
    processing/Windowing.cpp
    processing/InputSource.cpp
    processing/FileHeader.cpp
    processing/AbstractSampleSource.cpp
    processing/SampleSource.cpp
    processing/SampleProc.cpp
    processing/RealDetect.cpp
    processing/ImagDetect.cpp
    processing/AMDetect.cpp
    processing/FMDetect.cpp
    processing/PhaseDetect.cpp
    processing/FreqShift.cpp
    processing/Resampler.cpp
    processing/FilterProc.cpp
    processing/DDC.cpp
    processing/OFDMDemod.cpp
    processing/Utils.cpp
    processing/TakeSkip.cpp
)
target_include_directories(waveviewer_core PUBLIC processing)
target_link_libraries(waveviewer_core
    PUBLIC  liquid::liquid FFTW::fftw3f
    PRIVATE waveviewer_options)
target_compile_definitions(waveviewer_core PUBLIC _USE_MATH_DEFINES)

# App logic without ImGui (settings, dialog text parsing; unit-tested)
add_library(waveviewer_appcore STATIC gui/AppCore.cpp)
target_include_directories(waveviewer_appcore PUBLIC gui)
target_link_libraries(waveviewer_appcore PUBLIC waveviewer_core PRIVATE waveviewer_options)

###############################################################################
# GUI
###############################################################################
if(WAVEVIEWER_BUILD_GUI)
    add_subdirectory(glad)

    # Dear ImGui -------------------------------------------------------------
    add_library(imgui STATIC
        imgui/imgui.cpp
        imgui/imgui_draw.cpp
        imgui/imgui_tables.cpp
        imgui/imgui_widgets.cpp
        imgui/backends/imgui_impl_glfw.cpp
        imgui/backends/imgui_impl_opengl3.cpp
        imgui/misc/cpp/imgui_stdlib.cpp
    )
    target_include_directories(imgui PUBLIC imgui imgui/backends imgui/misc/cpp)
    # Catch uses of APIs imgui has deprecated, so the next upgrade is not a surprise
    target_compile_definitions(imgui PUBLIC IMGUI_DISABLE_OBSOLETE_FUNCTIONS)
    target_link_libraries(imgui PUBLIC glfw OpenGL::GL)
    if(WIN32)
        target_link_libraries(imgui PUBLIC imm32)
    else()
        target_link_libraries(imgui PUBLIC ${CMAKE_DL_LIBS})
    endif()

    # ImPlot -----------------------------------------------------------------
    add_library(implot STATIC implot/implot.cpp implot/implot_items.cpp)
    target_include_directories(implot PUBLIC implot)
    target_link_libraries(implot PUBLIC imgui)

    # imgui-filebrowser (header only) ---------------------------------------
    add_library(imgui_filebrowser INTERFACE)
    target_include_directories(imgui_filebrowser INTERFACE imgui-filebrowser)

    # Application ------------------------------------------------------------
    add_executable(waveviewer
        main.cpp
        gui/MainGui.cpp
        gui/PopupsAndModals.cpp
        gui/TimeDomain.cpp
        gui/PowerSpectrum.cpp
        gui/Spectrogram.cpp
        gui/Scatterplot.cpp
        gui/Helpers.cpp
        gui/Overview.cpp
        gui/Fonts/FontAwesome5.cpp
        gui/Fonts/FontAwesome5Brands.cpp
        gui/Fonts/RobotoBold.cpp
        gui/Fonts/RobotoItalic.cpp
        gui/Fonts/RobotoMonoBold.cpp
        gui/Fonts/RobotoMonoItalic.cpp
        gui/Fonts/RobotoMonoRegular.cpp
        gui/Fonts/RobotoRegular.cpp
    )
    target_include_directories(waveviewer PRIVATE gui)
    target_compile_definitions(waveviewer PRIVATE WAVEVIEWER_VERSION="${PROJECT_VERSION}")
    target_link_libraries(waveviewer PRIVATE
        waveviewer_core waveviewer_appcore implot imgui_filebrowser glad waveviewer_options)

    if(MINGW)
        # Self-contained exe: no libstdc++/libgcc/winpthread DLLs needed.
        target_link_options(waveviewer PRIVATE -static-libgcc -static-libstdc++ -static)
    endif()

    # Window icon embedded in the executable (no runtime path to resolve).
    set(WV_ICON_HEADER ${CMAKE_CURRENT_BINARY_DIR}/generated/AppIcon.h)
    add_custom_command(OUTPUT ${WV_ICON_HEADER}
        COMMAND ${CMAKE_COMMAND} -DINPUT=${CMAKE_SOURCE_DIR}/gui/Images/scatter.png
                -DOUTPUT=${WV_ICON_HEADER} -DNAME=kAppIconPng
                -P ${CMAKE_SOURCE_DIR}/cmake/EmbedFile.cmake
        DEPENDS ${CMAKE_SOURCE_DIR}/gui/Images/scatter.png ${CMAKE_SOURCE_DIR}/cmake/EmbedFile.cmake
        COMMENT "Embedding window icon")
    target_sources(waveviewer PRIVATE ${WV_ICON_HEADER})
    target_include_directories(waveviewer PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/generated)
endif()

###############################################################################
# Tests
###############################################################################
if(WAVEVIEWER_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
