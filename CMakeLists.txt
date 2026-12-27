cmake_minimum_required(VERSION 3.20)
project(RDR_AnimalTracker LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_library(RDR_AnimalTracker SHARED
    src/main.cpp
    src/core/i18n.cpp
    src/core/theme.cpp
    src/core/rdr_natives.cpp
    src/core/draw_primitives.cpp
    src/tracker/animal_tracker.cpp
    src/overlay/tracker_overlay.cpp
)

target_include_directories(RDR_AnimalTracker PRIVATE src)

set_target_properties(RDR_AnimalTracker PROPERTIES
    OUTPUT_NAME "RDR.AnimalTracker"
    SUFFIX ".asi"
    PREFIX ""
)

target_compile_definitions(RDR_AnimalTracker PRIVATE
    UNICODE
    _UNICODE
    NOMINMAX
    WIN32_LEAN_AND_MEAN
)

if(MSVC)
    target_compile_options(RDR_AnimalTracker PRIVATE /W3 /O2 /MT)
    target_link_options(RDR_AnimalTracker PRIVATE /SUBSYSTEM:WINDOWS)
endif()

target_link_libraries(RDR_AnimalTracker PRIVATE
    user32
    gdi32
    gdiplus
    dwmapi
)

add_custom_command(TARGET RDR_AnimalTracker POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:RDR_AnimalTracker>/RDR.AnimalTracker/lang"
    COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:RDR_AnimalTracker>/RDR.AnimalTracker/themes"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_SOURCE_DIR}/config/RDR.AnimalTracker.ini"
        "$<TARGET_FILE_DIR:RDR_AnimalTracker>/RDR.AnimalTracker.ini"
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${CMAKE_SOURCE_DIR}/lang"
        "$<TARGET_FILE_DIR:RDR_AnimalTracker>/RDR.AnimalTracker/lang"
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${CMAKE_SOURCE_DIR}/themes"
        "$<TARGET_FILE_DIR:RDR_AnimalTracker>/RDR.AnimalTracker/themes"
)

add_executable(test_animal_tracker
    tests/test_animal_tracker.cpp
    src/core/i18n.cpp
    src/core/theme.cpp
)

target_include_directories(test_animal_tracker PRIVATE src)

target_compile_definitions(test_animal_tracker PRIVATE
    UNICODE
    _UNICODE
    NOMINMAX
    WIN32_LEAN_AND_MEAN
    PROJECT_SOURCE_DIR_W=L"${CMAKE_SOURCE_DIR}"
)

if(MSVC)
    target_compile_options(test_animal_tracker PRIVATE /W3 /O2 /MT)
endif()
