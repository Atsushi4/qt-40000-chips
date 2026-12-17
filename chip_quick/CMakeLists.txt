# Copyright (C) 2022 The Qt Company Ltd.
# SPDX-License-Identifier: BSD-3-Clause

cmake_minimum_required(VERSION 3.16)
project(chip LANGUAGES CXX)

find_package(Qt6 REQUIRED COMPONENTS Core Gui Quick CanvasPainter)

qt_standard_project_setup(REQUIRES 6.12)

qt_add_executable(chip
    main.cpp
)

qt_add_qml_module(chip
    URI ChipExample
    SOURCES
        chipframe.h
        chipscene.cpp chipscene.h
        chipview.cpp chipview.h
        chipviewrenderer.cpp chipviewrenderer.h
        pdfprinter.cpp pdfprinter.h
    QML_FILES
        Main.qml
        TickedSlider.qml
        View.qml
)

set_target_properties(chip PROPERTIES
    WIN32_EXECUTABLE TRUE
    MACOSX_BUNDLE TRUE
)

target_link_libraries(chip PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Quick
    Qt6::CanvasPainter
)

# Resources:
set(images_resource_files
    "fileprint.png"
    "qt4logo.png"
    "rotateleft.png"
    "rotateright.png"
    "zoomin.png"
    "zoomout.png"
)

qt_add_resources(chip "images"
    PREFIX
        "/"
    FILES
        ${images_resource_files}
)

# Base conf (platform default style) + Windows override via file selector.
qt_add_resources(chip "controls_conf"
    PREFIX "/"
    FILES
        qtquickcontrols2.conf
        +windows/qtquickcontrols2.conf
)

# Benchmark and screenshot harness, compiled into the app only when asked for.
option(CHIP_BENCH "Build the benchmark harness into the app" OFF)
if(CHIP_BENCH)
    target_sources(chip PRIVATE bench/quickharness.cpp bench/harness.h)
endif()

install(TARGETS chip
    BUNDLE  DESTINATION .
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
)

qt_generate_deploy_qml_app_script(
    TARGET chip
    OUTPUT_SCRIPT deploy_script
    NO_UNSUPPORTED_PLATFORM_ERROR
)
install(SCRIPT ${deploy_script})
