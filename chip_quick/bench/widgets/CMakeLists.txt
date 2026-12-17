# Copyright (C) 2022 The Qt Company Ltd.
# SPDX-License-Identifier: BSD-3-Clause

# The unchanged Widgets original (../../../chip_widgets) with the harness
# driver in place of its main.cpp, for benchmarks and screenshots.

cmake_minimum_required(VERSION 3.16)
project(chip_widgets_harness LANGUAGES CXX)

find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets)

qt_standard_project_setup()

set(original ${CMAKE_CURRENT_SOURCE_DIR}/../../../chip_widgets)

qt_add_executable(chip_widgets_harness
    ${original}/chip.cpp ${original}/chip.h
    ${original}/mainwindow.cpp ${original}/mainwindow.h
    ${original}/view.cpp ${original}/view.h
    widgetsharness.cpp
    ../harness.h
)
target_include_directories(chip_widgets_harness PRIVATE ${original})

set_target_properties(chip_widgets_harness PROPERTIES
    WIN32_EXECUTABLE TRUE
)

target_link_libraries(chip_widgets_harness PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Widgets
)

qt_add_resources(chip_widgets_harness "images"
    PREFIX
        "/"
    BASE
        ${original}
    FILES
        ${original}/fileprint.png
        ${original}/qt4logo.png
        ${original}/rotateleft.png
        ${original}/rotateright.png
        ${original}/zoomin.png
        ${original}/zoomout.png
)
