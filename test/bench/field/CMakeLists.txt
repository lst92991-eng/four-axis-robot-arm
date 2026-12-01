# Windows 台架沿用课堂主工程，并链接 USB-CAN 和 ADB 接入。
cmake_minimum_required(VERSION 3.20)
project(scara_usb_bench LANGUAGES CXX)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
set(SCARA_BUILD_BENCH ON CACHE BOOL "" FORCE)
set(SCARA_WITH_RKNN OFF CACHE BOOL "" FORCE)
set(BUILD_TESTING ON CACHE BOOL "" FORCE)
include(CTest)
add_subdirectory(../../.. scara-core)
