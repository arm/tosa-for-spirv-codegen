#
# Copyright © 2023-2026 Arm Ltd and Contributors. All rights reserved.
# SPDX-License-Identifier: Apache-2.0
#

find_package(SPIRV-Tools CONFIG QUIET)

set(SPV_TOOLS_TGT "")
if(SPIRV-Tools_FOUND)
  foreach(c IN ITEMS
          SPIRV-Tools::SPIRV-Tools
          SPIRV-Tools::SPIRV-Tools-static
          SPIRV-Tools
          SPIRV-Tools-static)
    if(TARGET ${c})
      set(SPV_TOOLS_TGT ${c})
      break()
    endif()
  endforeach()
endif()

# Fallback: if no imported target was exported, try a raw library search
if(NOT SPV_TOOLS_TGT)
  set(_SPV_HINTS
          "$ENV{SpirvToolsInstall}/lib"
          "${CMAKE_PREFIX_PATH}/lib"
          "${CMAKE_INSTALL_PREFIX}/lib"
          "${SPIRV_TOOLS_BUILD_PATH}"
          "${SPIRV_TOOLS_BUILD_PATH}/source")
  find_library(SPV_TOOLS_LIB NAMES SPIRV-Tools SPIRV-Tools-static HINTS ${_SPV_HINTS})
  if(SPV_TOOLS_LIB)
    # CMake accepts full paths in target_link_libraries so we can use it directly
    set(SPV_TOOLS_TGT "${SPV_TOOLS_LIB}")
  endif()
endif()

enable_testing()

file(GLOB_RECURSE TEST_SRCS_CORE CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/src/test/*.cpp)
file(GLOB_RECURSE TEST_SRCS_OPERATOR CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/src/test/operatorTests/*.cpp)
file(GLOB_RECURSE UTILS CONFIGURE_DEPENDS ${TOOLS_PATH}/utils/src/test/*.cpp)
file(GLOB_RECURSE COMPARISON CONFIGURE_DEPENDS ${TOOLS_PATH}/model-comparison/src/test/*.cpp)
list(REMOVE_ITEM COMPARISON ${TOOLS_PATH}/model-comparison/src/test/ModelParsersTest.cpp)

set(UNITTEST_SRCS ${TEST_SRCS_CORE} ${TEST_SRCS_OPERATOR} ${UTILS} ${COMPARISON})

if (BUILD_TOSA_SERIALIZATION_PARSER)
  file(GLOB_RECURSE TEST_SRCS_TOSA_PARSER ${TOOLS_PATH}/parsers/test/*.cpp)
  list(APPEND UNITTEST_SRCS ${TEST_SRCS_TOSA_PARSER})
endif()

if (BUILD_TOSA_FOR_SPIRV_CODEGEN_GENERATOR AND NOT ANDROID)
  file(GLOB_RECURSE TEST_SRCS_SPIRV_GEN ${TOOLS_PATH}/generator/test/*.cpp)
  list(APPEND UNITTEST_SRCS ${TEST_SRCS_SPIRV_GEN})
  list(APPEND UNITTEST_SRCS ${TOOLS_PATH}/generator/GeneratorTool.cpp)
endif()

if (BUILD_TOSA_REGEN)
    file(GLOB_RECURSE TOSA_REGEN CONFIGURE_DEPENDS ${TOOLS_PATH}/tosa-regen/src/test/*.cpp)
    list(APPEND UNITTEST_SRCS ${TOSA_REGEN})
endif()

if (BUILD_MODEL_COMPARISON_TOOL AND BUILD_TOSA_SERIALIZATION_PARSER AND BUILD_VGF_WRITER)
    list(APPEND UNITTEST_SRCS ${TOOLS_PATH}/model-comparison/src/test/ModelParsersTest.cpp)
    list(APPEND UNITTEST_SRCS ${TOOLS_PATH}/model-comparison/src/ModelParsers.cpp)
    list(APPEND UNITTEST_SRCS ${TOOLS_PATH}/model-comparison/src/ComparisonTool.cpp)
endif()

add_executable(tosa_for_spirv_tests ${UNITTEST_SRCS})

target_include_directories(tosa_for_spirv_tests PRIVATE
  ${CMAKE_SOURCE_DIR}/include
  ${CMAKE_SOURCE_DIR}/src
  ${SPIRV_TOOLS_SOURCE_PATH}/include
  ${ARGPARSE_SOURCE_PATH}/include/argparse
  ${TOOLS_PATH}/generator
  ${TOOLS_PATH}/utils/include
  ${TOOLS_PATH}/utils/src
  ${TOOLS_PATH}/model-comparison/src)

set(INSTALL_GTEST OFF CACHE BOOL "Disable GoogleTest install rules for vendored builds." FORCE)
add_subdirectory(${GOOGLETEST_PATH} ${CMAKE_BINARY_DIR}/third_party/googletest)

if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU" OR CMAKE_CXX_COMPILER_ID MATCHES "Clang")
  foreach(_gtest_target IN ITEMS gtest gtest_main gmock gmock_main)
    if(TARGET ${_gtest_target})
      target_compile_options(${_gtest_target} PRIVATE -w)
    endif()
  endforeach()
endif()

target_link_libraries(tosa_for_spirv_tests PRIVATE
  tosa_for_spirv_codegen
  module_comparator
  utils
  GTest::gtest_main)

find_library(SPIRV_TOOLS_LIBRARY_PATH
             NAMES libSPIRV-Tools.a
             HINTS ${SPIRV_TOOLS_BUILD_PATH}/source
             NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)

if (SPIRV_TOOLS_LIBRARY_PATH)
  target_link_libraries(tosa_for_spirv_tests PRIVATE ${SPIRV_TOOLS_LIBRARY_PATH})
else()
  message(WARNING "SPIRV‑Tools not found")
endif()

if (BUILD_TOSA_SERIALIZATION_PARSER)
  target_include_directories(tosa_for_spirv_tests PRIVATE
    ${TOOLS_PATH}/parsers/include
    ${TOOLS_PATH}/parsers/src
    ${TOOLS_PATH}/model-comparison/include)

  target_include_directories(tosa_for_spirv_tests SYSTEM PRIVATE
    ${SERIALIZATION_LIB_GENERATED_INCLUDE_PATH}
    ${SERIALIZATION_LIB_SOURCE_PATH}/include
    ${SERIALIZATION_LIB_SOURCE_PATH}/third_party/half/include
    ${FLATBUFFERS_SOURCE_PATH}/include)

  find_library(TOSA_SERIALIZATION_LIBRARY_PATH
               NAMES libtosa_serialization_lib.a
               HINTS ${SERIALIZATION_LIB_BUILD_PATH}
               NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)

  if (TOSA_SERIALIZATION_LIBRARY_PATH)
    target_link_libraries(tosa_for_spirv_tests PRIVATE
                          ${TOSA_SERIALIZATION_LIBRARY_PATH} tosaSerializationParser)
  else()
    message(WARNING "TOSA serialization library not found.")
  endif()
endif()

if (BUILD_TOSA_FOR_SPIRV_CODEGEN_GENERATOR)
  target_include_directories(tosa_for_spirv_tests PRIVATE
    ${TOOLS_PATH}/vgfwriter/include
    ${VGF_ENCODER_PATH}/include
    ${NLOHMANN_PATH}/single_include
    ${VGF_ENCODER_PATH}/vgf_dump/include)
  set(VGF_DUMP_LIBRARY_NAMES static_vgf_dump libstatic_vgf_dump.a)
  set(VGF_UTILS_LIBRARY_NAMES vgf-utils vgf_utils libvgf-utils.a)
  set(VGF_ENCODER_LIBRARY_NAMES vgf libvgf.a)
  set(VGF_ENCODER_BUILD_PATH "${VGF_ENCODER_PATH}/build")

  find_library(VGF_DUMP_LIBRARY_PATH
               NAMES ${VGF_DUMP_LIBRARY_NAMES}
               HINTS
                  ${VGF_ENCODER_BUILD_PATH}/vgf_dump
                  ${VGF_ENCODER_BUILD_PATH}/vgf_dump/Release
                  ${VGF_ENCODER_BUILD_PATH}/vgf_dump/RelWithDebInfo
                  ${VGF_ENCODER_BUILD_PATH}/vgf_dump/Debug
                  ${VGF_ENCODER_BUILD_PATH}/vgf_dump/MinSizeRel
                  ${VGF_ENCODER_BUILD_PATH}
               NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)

  find_library(VGF_UTILS_LIBRARY_PATH
          NAMES ${VGF_UTILS_LIBRARY_NAMES}
          HINTS
          ${VGF_ENCODER_BUILD_PATH}/utils
          ${VGF_ENCODER_BUILD_PATH}/utils/Release
          ${VGF_ENCODER_BUILD_PATH}/utils/RelWithDebInfo
          ${VGF_ENCODER_BUILD_PATH}/utils/Debug
          ${VGF_ENCODER_BUILD_PATH}/utils/MinSizeRel
          ${VGF_ENCODER_BUILD_PATH}
          NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)

  find_library(VGF_ENCODER_LIBRARY_PATH
          NAMES ${VGF_ENCODER_LIBRARY_NAMES}
          HINTS
          ${VGF_ENCODER_BUILD_PATH}/src
          ${VGF_ENCODER_BUILD_PATH}/src/Release
          ${VGF_ENCODER_BUILD_PATH}/src/RelWithDebInfo
          ${VGF_ENCODER_BUILD_PATH}/src/Debug
          ${VGF_ENCODER_BUILD_PATH}/src/MinSizeRel
          ${VGF_ENCODER_BUILD_PATH}
          NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)

  if (VGF_DUMP_LIBRARY_PATH)
    message(STATUS "VGF dump library located at: ${VGF_DUMP_LIBRARY_PATH}")
    target_link_libraries(tosa_for_spirv_tests PRIVATE
            ${VGF_DUMP_LIBRARY_PATH})
  else()
    message(STATUS "VGF dump library not found")
  endif()

  if (VGF_UTILS_LIBRARY_PATH)
    message(STATUS "VGF utils library located at: ${VGF_UTILS_LIBRARY_PATH}")
    target_link_libraries(tosa_for_spirv_tests PRIVATE
            ${VGF_UTILS_LIBRARY_PATH})
  else()
    message(WARNING "VGF utils library not found")
  endif()

  if (VGF_ENCODER_LIBRARY_PATH)
    message(STATUS "VGF library located at: ${VGF_ENCODER_LIBRARY_PATH}")
  else()
    message(WARNING "VGF library not found")
  endif()

  target_link_libraries(tosa_for_spirv_tests PRIVATE
          ${VGF_DUMP_LIBRARY_PATH}
          ${VGF_UTILS_LIBRARY_PATH}
          ${VGF_ENCODER_LIBRARY_PATH}
          vgfWriter)
elseif (BUILD_MODEL_COMPARISON_TOOL AND BUILD_TOSA_SERIALIZATION_PARSER AND BUILD_VGF_WRITER)
  target_include_directories(tosa_for_spirv_tests PRIVATE
    ${TOOLS_PATH}/vgfwriter/include
    ${VGF_ENCODER_PATH}/include)
  target_link_libraries(tosa_for_spirv_tests PRIVATE vgfWriter)
endif()

if (BUILD_TOSA_REGEN)
    target_include_directories(tosa_for_spirv_tests PRIVATE ${TOOLS_PATH}/tosa-regen/include)
    target_link_libraries(tosa_for_spirv_tests PRIVATE tosaregen)
endif()

if(SPV_TOOLS_TGT)
  target_link_libraries(tosa_for_spirv_tests PRIVATE ${SPV_TOOLS_TGT})
endif()

# Don't run unit tests automatically if it is an Android build.
# If building for Android on a different machine (e.g. x86-64), running unit tests can fail.
if (NOT ANDROID)
  include(GoogleTest)
  gtest_discover_tests(tosa_for_spirv_tests)
  add_test(NAME PublicApiSmoke
           COMMAND ${CMAKE_COMMAND}
                   -D TFSC_SOURCE_DIR=${CMAKE_SOURCE_DIR}
                   -D TFSC_BINARY_DIR=${CMAKE_BINARY_DIR}
                   -D TFSC_SMOKE_DIR=${CMAKE_BINARY_DIR}/public_api_smoke
                   -D TFSC_CXX_COMPILER=${CMAKE_CXX_COMPILER}
                   -D TFSC_SPIRV_HEADERS_SOURCE_PATH=${SPIRV_HEADERS_SOURCE_PATH}
                   -D TFSC_BUILD_CONFIG=$<CONFIG>
                   -P ${CMAKE_SOURCE_DIR}/cmake/public_api_smoke.cmake)
else()
  message(STATUS "Skipping gtest_discover_tests for Android cross‑build")
endif()
