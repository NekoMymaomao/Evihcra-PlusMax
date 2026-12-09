cmake_minimum_required(VERSION 3.20)
file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/VERSION" PLUSMAX_VERSION LIMIT_COUNT 1)
project(EvihcraPlusMax VERSION ${PLUSMAX_VERSION} LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
include(CTest)

configure_file(cmake/version.hpp.in generated/plusmax/version.hpp @ONLY)
set(PLUSMAX_REPOSITORY "https://github.com/NekoMymaomao/Evihcra-PlusMax")
string(TIMESTAMP PLUSMAX_BUILD_DATE "%Y-%m-%d" UTC)
configure_file(cmake/build_info.hpp.in generated/plusmax/build_info.hpp @ONLY)

if(MSVC)
  add_compile_options(/utf-8 /W4 $<$<COMPILE_LANGUAGE:CXX>:/EHsc>)
else()
  add_compile_options(-Wall -Wextra -Wpedantic)
endif()

find_package(ZLIB REQUIRED)

# 核心静态库：只含 DEFLATE 膨胀与 ZIP 读写，无第三方加密/多格式依赖。
add_library(plusmax_core STATIC src/core/archive.cpp)
if(NOT WIN32)
  target_compile_definitions(plusmax_core PRIVATE _FILE_OFFSET_BITS=64)
endif()
target_include_directories(plusmax_core PUBLIC include "${CMAKE_CURRENT_BINARY_DIR}/generated")
target_link_libraries(plusmax_core PUBLIC ZLIB::ZLIB)

# CLI 库与可执行入口（与原仓库 src/cli 分层一致）。
add_library(plusmax_cli STATIC src/cli/main.cpp)
target_link_libraries(plusmax_cli PUBLIC plusmax_core)
add_executable(plusmax src/cli/entry.cpp)
target_link_libraries(plusmax PRIVATE plusmax_cli)
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
  target_link_options(plusmax PRIVATE $<$<CONFIG:Release>:-s>)
endif()

# Android JNI 动态库（纯 C++ 核心 + zlib，静态链接 C++ 运行库）。
if(ANDROID)
  add_library(plusmax_android SHARED src/android/jni.cpp)
  target_link_libraries(plusmax_android PRIVATE plusmax_core)
endif()

# 测试：基础一致性套件（与原仓库 ctest 风格一致）。
if(BUILD_TESTING)
  find_package(Python3 QUIET COMPONENTS Interpreter)
  if(Python3_Interpreter_FOUND)
    add_test(NAME basic COMMAND "${Python3_EXECUTABLE}"
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/smoke.py" --exe $<TARGET_FILE:plusmax>)
  endif()
endif()
