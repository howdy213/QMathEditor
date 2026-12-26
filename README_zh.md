中文  |  [English](README.md)

# QMathEditor

## 项目简介

QMathEditor 是一个使用 Qt 6 实现的数学公式编辑器。

本项目是对 [MathEditor](https://github.com/vunh76/MathEditor) 项目的 Qt 重构版本，保留原有公式编辑与渲染功能，并将符号字体和实体表内嵌到程序中。

## 重构改进点

1. 使用 Qt 6 Widgets 与 CMake 重写界面和公式排版渲染，支持 Windows 下的 MinGW 构建。

2. 将 Lucida Bright Math Symbol 字体（lmath1.ttf）和实体表（Entity.txt）内嵌为 Qt 资源，无需注册字体或复制外部文件。

3. 保持与原版一致的公式编辑、工具栏、剪贴板、MathML 转换、文件读写和 WMF 导出功能，并修复了原版中的若干显示与兼容性问题。

## 编译环境

Qt 6 (MinGW 64-bit), CMake, Ninja, MinGW-w64 g++

## 运行

1. 使用 Qt 6 MinGW 工具链配置并编译项目。

2. 直接运行生成的 QMathEditor.exe。

3. 程序已内嵌符号字体与实体表，无需额外注册字体或复制数据文件。

## 许可证

QMathEditor 采用 Apache License 2.0 许可证，详情参见 [LICENSE](LICENSE) 文件。

第三方许可证：

- Qt: [LGPLv3 许可证](licenses/LGPL-3.0.txt)、[GPLv3 许可证](licenses/GPL-3.0.txt)
