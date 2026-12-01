cmake_minimum_required(VERSION 3.16)
project(rv32sim VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release)
endif()

add_compile_options(-Wall -Wextra)

# Ядро симулятора: всё, кроме main, чтобы его можно было тестировать.
add_library(rv32core
  src/BranchPredictor.cpp
  src/Memory.cpp
  src/RegisterFile.cpp
  src/Alu.cpp
  src/Cpu.cpp
  src/Dump.cpp
  src/Decoder.cpp
  src/Disasm.cpp
  src/Execution.cpp
  src/Loader.cpp
  src/Options.cpp
  src/Pipeline.cpp
)
target_include_directories(rv32core PUBLIC src)

add_executable(rv32sim src/main.cpp)
target_link_libraries(rv32sim PRIVATE rv32core)

# Тесты
include(CTest)
if(BUILD_TESTING)
  find_package(GTest QUIET)
  if(NOT GTest_FOUND)
    include(FetchContent)
    FetchContent_Declare(googletest
      URL https://github.com/google/googletest/archive/refs/tags/v1.15.2.zip)
    FetchContent_MakeAvailable(googletest)
  endif()

  add_executable(rv32tests
    tests/test_memory.cpp
    tests/test_register_file.cpp
    tests/test_alu.cpp
    tests/test_cpu.cpp
    tests/test_dump.cpp
    tests/test_encode.cpp
    tests/test_decoder.cpp
    tests/test_disasm.cpp
    tests/test_loader.cpp
    tests/test_options.cpp
    tests/test_pipeline.cpp
  )
  target_link_libraries(rv32tests PRIVATE rv32core GTest::gtest_main)

  include(GoogleTest)
  gtest_discover_tests(rv32tests)
endif()
