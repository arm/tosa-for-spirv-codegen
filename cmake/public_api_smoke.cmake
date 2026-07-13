#
# Copyright © 2026 Arm Ltd and Contributors. All rights reserved.
# SPDX-License-Identifier: Apache-2.0
#

if(NOT DEFINED TFSC_SOURCE_DIR OR NOT DEFINED TFSC_BINARY_DIR OR NOT DEFINED TFSC_SMOKE_DIR)
    message(FATAL_ERROR "TFSC_SOURCE_DIR, TFSC_BINARY_DIR and TFSC_SMOKE_DIR must be set")
endif()

if(NOT DEFINED TFSC_CXX_COMPILER OR TFSC_CXX_COMPILER STREQUAL "")
    message(FATAL_ERROR "TFSC_CXX_COMPILER must be set")
endif()

if(NOT DEFINED TFSC_SPIRV_HEADERS_SOURCE_PATH OR TFSC_SPIRV_HEADERS_SOURCE_PATH STREQUAL "")
    message(FATAL_ERROR "TFSC_SPIRV_HEADERS_SOURCE_PATH must be set")
endif()

file(REMOVE_RECURSE "${TFSC_SMOKE_DIR}")
file(MAKE_DIRECTORY "${TFSC_SMOKE_DIR}")

set(header_check_dir "${TFSC_SMOKE_DIR}/header-check")
file(MAKE_DIRECTORY "${header_check_dir}")

file(GLOB_RECURSE public_headers "${TFSC_SOURCE_DIR}/include/*.hpp")
list(REMOVE_ITEM public_headers "${TFSC_SOURCE_DIR}/include/tosa/GraphOperatorHelpers.hpp")
list(SORT public_headers)

foreach(header IN LISTS public_headers)
    file(RELATIVE_PATH include_path "${TFSC_SOURCE_DIR}/include" "${header}")
    string(MAKE_C_IDENTIFIER "${include_path}" header_id)
    set(source_path "${header_check_dir}/${header_id}.cpp")
    if(CMAKE_HOST_WIN32)
        set(object_path "${header_check_dir}/${header_id}.obj")
        set(header_check_command
            "${TFSC_CXX_COMPILER}"
            /std:c++17
            "/I${TFSC_SOURCE_DIR}/include"
            "/I${TFSC_SPIRV_HEADERS_SOURCE_PATH}"
            /TP
            /c "${source_path}"
            "/Fo${object_path}")
    else()
        set(object_path "${header_check_dir}/${header_id}.o")
        set(header_check_command
            "${TFSC_CXX_COMPILER}"
            -std=c++17
            "-I${TFSC_SOURCE_DIR}/include"
            "-I${TFSC_SPIRV_HEADERS_SOURCE_PATH}"
            -x c++
            -c "${source_path}"
            -o "${object_path}")
    endif()

    file(WRITE "${source_path}" "#include <${include_path}>\nint main() { return 0; }\n")
    execute_process(
        COMMAND ${header_check_command}
        RESULT_VARIABLE header_result
        OUTPUT_VARIABLE header_output
        ERROR_VARIABLE header_error)

    if(NOT header_result EQUAL 0)
        message(FATAL_ERROR
            "Public header self-containment check failed for ${include_path}\n"
            "${header_output}\n${header_error}")
    endif()
endforeach()

set(install_prefix "${TFSC_SMOKE_DIR}/install")
set(install_command "${CMAKE_COMMAND}" --install "${TFSC_BINARY_DIR}" --prefix "${install_prefix}")
if(DEFINED TFSC_BUILD_CONFIG AND NOT TFSC_BUILD_CONFIG STREQUAL "")
    list(APPEND install_command --config "${TFSC_BUILD_CONFIG}")
endif()

execute_process(
    COMMAND ${install_command}
    RESULT_VARIABLE install_result
    OUTPUT_VARIABLE install_output
    ERROR_VARIABLE install_error)

if(NOT install_result EQUAL 0)
    message(FATAL_ERROR
        "Install smoke setup failed\n"
        "${install_output}\n${install_error}")
endif()

set(consumer_source_dir "${TFSC_SMOKE_DIR}/consumer")
set(consumer_binary_dir "${TFSC_SMOKE_DIR}/consumer-build")
file(MAKE_DIRECTORY "${consumer_source_dir}")

file(WRITE "${consumer_source_dir}/CMakeLists.txt" [=[
cmake_minimum_required(VERSION 3.15)
project(tfsc_public_api_smoke CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(tosa_for_spirv_codegen CONFIG REQUIRED)

add_executable(tfsc_public_api_smoke main.cpp)
target_link_libraries(tfsc_public_api_smoke PRIVATE tosa_for_spirv_codegen::tosa_for_spirv_codegen)
]=])

file(WRITE "${consumer_source_dir}/main.cpp" [=[
#include <TosaForSpirvCodegen.hpp>
#include <spirv/SPIRVDefinitions.hpp>
#include <tosa/Graph.hpp>
#include <tosa/Tensor.hpp>

int main()
{
    auto module = tfsc::CreateModule();
    tfsc::tosa::Graph graph{module, "install-smoke"};
    const auto type = tfsc::spirv::CreateDataType(tfsc::tosa::DataType::int32_t, *module);
    return graph.GetName().empty() || !type.m_InstructionPtr ? 1 : 0;
}
]=])

execute_process(
    COMMAND "${CMAKE_COMMAND}"
            -S "${consumer_source_dir}"
            -B "${consumer_binary_dir}"
            "-DCMAKE_PREFIX_PATH=${install_prefix}"
    RESULT_VARIABLE configure_result
    OUTPUT_VARIABLE configure_output
    ERROR_VARIABLE configure_error)

if(NOT configure_result EQUAL 0)
    message(FATAL_ERROR
        "Installed-package consumer configure failed\n"
        "${configure_output}\n${configure_error}")
endif()

set(consumer_build_command "${CMAKE_COMMAND}" --build "${consumer_binary_dir}")
if(DEFINED TFSC_BUILD_CONFIG AND NOT TFSC_BUILD_CONFIG STREQUAL "")
    list(APPEND consumer_build_command --config "${TFSC_BUILD_CONFIG}")
endif()

execute_process(
    COMMAND ${consumer_build_command}
    RESULT_VARIABLE build_result
    OUTPUT_VARIABLE build_output
    ERROR_VARIABLE build_error)

if(NOT build_result EQUAL 0)
    message(FATAL_ERROR
        "Installed-package consumer build failed\n"
        "${build_output}\n${build_error}")
endif()
