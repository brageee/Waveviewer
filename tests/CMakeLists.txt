include(FetchContent)
FetchContent_Declare(doctest
    GIT_REPOSITORY https://github.com/doctest/doctest.git
    GIT_TAG        v2.5.3
    GIT_SHALLOW    TRUE)
FetchContent_MakeAvailable(doctest)

file(GLOB WAVEVIEWER_TEST_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/test_*.cpp)

add_executable(waveviewer_tests test_main.cpp ${WAVEVIEWER_TEST_SOURCES})
target_link_libraries(waveviewer_tests PRIVATE waveviewer_core waveviewer_appcore doctest::doctest waveviewer_options)
target_include_directories(waveviewer_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
if(MINGW)
    target_link_options(waveviewer_tests PRIVATE -static-libgcc -static-libstdc++ -static)
endif()

include(${doctest_SOURCE_DIR}/scripts/cmake/doctest.cmake)
doctest_discover_tests(waveviewer_tests)
