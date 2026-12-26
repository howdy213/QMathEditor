cmake_minimum_required(VERSION 3.21)
project(QMathEditor VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt6 REQUIRED COMPONENTS Widgets)

qt_add_executable(QMathEditor WIN32
    src/main.cpp
    src/EditorDialog.cpp
    src/EditorDialog.h
    src/AboutDialog.cpp
    src/AboutDialog.h
    src/MathEditWidget.cpp
    src/MathEditWidget.h
    src/Cursor.h
    src/Parser.cpp
    src/Parser.h
    src/Box.cpp
    src/Box.h
    src/Entity.h
    src/Palette.cpp
    src/Palette.h
    src/Render.h
    resources.qrc
)

target_include_directories(QMathEditor PRIVATE src)
target_link_libraries(QMathEditor PRIVATE Qt6::Widgets)
if(WIN32)
    target_link_libraries(QMathEditor PRIVATE gdi32)
endif()
