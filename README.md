English  |  [中文](README_zh.md)

# QMathEditor

## Project Introduction

QMathEditor is a mathematical formula editor implemented using Qt 6.

This project is a Qt refactored version of the [MathEditor](https://github.com/vunh76/MathEditor) project. It retains the original formula editing and rendering features and embeds the symbol font and entity table in the executable.

## Refactoring Improvements

1. Rewrote the user interface and formula layout and rendering with Qt 6 Widgets and CMake, supporting MinGW builds on Windows.

2. Embedded the Lucida Bright Math Symbol font (lmath1.ttf) and the entity table (Entity.txt) as Qt resources, so no font registration or external data files are required.

3. Preserved the original formula editing, toolbars, clipboard, MathML conversion, file I/O and WMF export features, and fixed several display and compatibility issues in the original version.

## Compilation Environment

Qt 6 (MinGW 64-bit), CMake, Ninja, MinGW-w64 g++

## Running the Project

1. Configure and build the project with the Qt 6 MinGW toolchain.
1. Run the generated QMathEditor.exe directly.
1. The symbol font and entity table are embedded in the program; no additional font registration or data files are required.

## License

QMathEditor is licensed under the Apache License 2.0. See the [LICENSE](LICENSE) file for details.

Third-party licenses:

- Qt: [LGPLv3 License](licenses/LGPL-3.0.txt), [GPLv3 License](licenses/GPL-3.0.txt)
