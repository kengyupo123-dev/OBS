cmake_minimum_required(VERSION 3.24...3.30)

project(obs-camera-switcher VERSION 1.0.0 LANGUAGES C CXX)

option(BUILD_OBS_PLUGIN "Build the OBS Studio native plugin (.dll)" ON)
option(BUILD_TESTS "Build standalone C++17 state machine unit tests (no OBS/Qt required)" ON)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# ---------------------------------------------------------------------------
# Main OBS Studio Plugin Target
# ---------------------------------------------------------------------------
if(BUILD_OBS_PLUGIN)
    find_package(libobs REQUIRED)
    find_package(obs-frontend-api REQUIRED)
    find_package(Qt6 REQUIRED COMPONENTS Widgets Core Gui)

    add_library(${CMAKE_PROJECT_NAME} MODULE)

    set_target_properties(${CMAKE_PROJECT_NAME} PROPERTIES
        AUTOMOC ON
        AUTOUIC ON
        AUTORCC ON
        PREFIX ""
        CXX_STANDARD 17
        CXX_STANDARD_REQUIRED ON
        CXX_EXTENSIONS OFF
    )

    target_sources(${CMAKE_PROJECT_NAME} PRIVATE
        src/plugin-main.cpp
        src/plugin-support.c
        src/plugin-support.h
        src/switcher-types.hpp
        src/switcher-state-machine.hpp
        src/switcher-state-machine.cpp
        src/switcher-controller.hpp
        src/switcher-controller.cpp
        src/obs-preview-widget.hpp
        src/obs-preview-widget.cpp
        src/switcher-dock.hpp
        src/switcher-dock.cpp
        src/settings-dialog.hpp
        src/settings-dialog.cpp
    )

    target_include_directories(${CMAKE_PROJECT_NAME} PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
    )

    target_compile_definitions(${CMAKE_PROJECT_NAME} PRIVATE
        PLUGIN_NAME="${CMAKE_PROJECT_NAME}"
        PLUGIN_VERSION="${CMAKE_PROJECT_VERSION}"
        UNICODE
        _UNICODE
    )

    target_link_libraries(${CMAKE_PROJECT_NAME} PRIVATE
        OBS::libobs
        OBS::obs-frontend-api
        Qt6::Widgets
        Qt6::Core
        Qt6::Gui
    )

    if(MSVC)
        target_compile_options(${CMAKE_PROJECT_NAME} PRIVATE
            /W4
            /permissive-
            /Zc:__cplusplus
            /utf-8
        )
    else()
        target_compile_options(${CMAKE_PROJECT_NAME} PRIVATE
            -Wall
            -Wextra
            -Wno-unused-parameter
        )
    endif()

    # Copy locale/data files alongside the build output for local testing
    add_custom_command(TARGET ${CMAKE_PROJECT_NAME} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_directory
            "${CMAKE_CURRENT_SOURCE_DIR}/data"
            "$<TARGET_FILE_DIR:${CMAKE_PROJECT_NAME}>/data"
        COMMENT "Copying plugin data/locale files to output directory"
    )

    # Install layout matching OBS Studio 30+/31+ on Windows
    if(WIN32)
        install(TARGETS ${CMAKE_PROJECT_NAME}
            LIBRARY DESTINATION "obs-plugins/64bit"
            RUNTIME DESTINATION "obs-plugins/64bit"
        )
        install(DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/data/"
            DESTINATION "data/obs-plugins/${CMAKE_PROJECT_NAME}"
        )
    endif()
endif()

# ---------------------------------------------------------------------------
# Standalone Unit Tests Target (ZERO OBS / Qt dependencies)
# ---------------------------------------------------------------------------
if(BUILD_TESTS)
    include(CTest)
    enable_testing()

    add_executable(switcher-unit-tests
        src/switcher-state-machine.cpp
        tests/test_switcher_state_machine.cpp
    )

    target_include_directories(switcher-unit-tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
    )

    target_compile_features(switcher-unit-tests PRIVATE cxx_std_17)

    if(MSVC)
        target_compile_options(switcher-unit-tests PRIVATE
            /W4
            /permissive-
            /Zc:__cplusplus
            /utf-8
        )
    else()
        target_compile_options(switcher-unit-tests PRIVATE
            -Wall
            -Wextra
        )
    endif()

    add_test(NAME SwitcherStateMachineTests COMMAND switcher-unit-tests)
endif()
