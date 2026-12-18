#
# Copyright © 2025-2026 Arm Ltd and Contributors. All rights reserved.
# SPDX-License-Identifier: Apache-2.0
#

set(SPV_TOOLS_TGT "")
set(_SPV_HINTS
        "$ENV{SpirvToolsInstall}/lib"
        "${SPIRV_TOOLS_BUILD_PATH}"
        "${SPIRV_TOOLS_BUILD_PATH}/source")

# Prefer an explicitly-provided or in-tree SPIRV-Tools build. This avoids
# accidentally picking host libraries during cross-compiles.
find_library(SPV_TOOLS_LIB
        NAMES libSPIRV-Tools.a SPIRV-Tools SPIRV-Tools-static
        HINTS ${_SPV_HINTS}
        NO_DEFAULT_PATH
        NO_CMAKE_FIND_ROOT_PATH)
if(SPV_TOOLS_LIB)
    set(SPV_TOOLS_TGT "${SPV_TOOLS_LIB}")
endif()

if(NOT SPV_TOOLS_TGT AND NOT CMAKE_CROSSCOMPILING)
    find_package(SPIRV-Tools CONFIG QUIET)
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

    if(NOT SPV_TOOLS_TGT)
        find_library(SPV_TOOLS_LIB
                NAMES libSPIRV-Tools.a SPIRV-Tools SPIRV-Tools-static
                HINTS "$ENV{SpirvToolsInstall}/lib" "${CMAKE_PREFIX_PATH}/lib" "${CMAKE_INSTALL_PREFIX}/lib")
        if(SPV_TOOLS_LIB)
            set(SPV_TOOLS_TGT "${SPV_TOOLS_LIB}")
        endif()
    endif()
endif()

if(SPV_TOOLS_TGT)
    message(STATUS "SPIRV-Tools library located at: ${SPV_TOOLS_TGT}")
else()
    message(WARNING "SPIRV-Tools library not found. Targets using AssemblyUtils may fail to link.")
endif()

set(BUILD_SHARED_LIBS OFF)

set(UTILS_SOURCE
    src/AssemblyUtils.cpp
    src/ValidationUtils.cpp
    src/OpTestUtils.cpp
    src/OpGenerator.cpp
    src/EnumMaps.cpp
    src/StringUtils.cpp)
add_library(utils ${UTILS_SOURCE})

target_include_directories(utils PRIVATE ${SPIRV_TOOLS_SOURCE_PATH}/include)
target_include_directories(utils PUBLIC include)
target_include_directories(utils PUBLIC src)
target_include_directories(utils PRIVATE ${TFSC_ROOT}/include)
target_include_directories(utils PRIVATE ${TFSC_ROOT}/include/spirv)
target_include_directories(utils PRIVATE ${TFSC_ROOT}/include/tosa)
target_include_directories(utils PRIVATE ${TFSC_ROOT}/src)
target_include_directories(utils PUBLIC ${SPIRV_HEADERS_SOURCE_PATH}/include)
target_include_directories(utils PUBLIC ${SPIRV_HEADERS_SOURCE_PATH})
target_include_directories(utils SYSTEM PUBLIC ${GOOGLETEST_PATH}/googletest/include)

target_link_libraries(utils PUBLIC
                      tosa_for_spirv_codegen
                      ${SPV_TOOLS_TGT})

# Find TOSA Serialization Library
set(TOSA_SERIALIZATION_LIBRARY_NAMES tosa_serialization_lib libtosa_serialization_lib.a)
set(TOSA_SERIALIZATION_PATH "${SERIALIZATION_LIB_BUILD_PATH}")

find_library(TOSA_SERIALIZATION_LIBRARY_PATH
             NAMES ${TOSA_SERIALIZATION_LIBRARY_NAMES}
             HINTS ${TOSA_SERIALIZATION_PATH}
             NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)

if(NOT TOSA_SERIALIZATION_LIBRARY_PATH)
    message(WARNING "TOSA Serialization Library not found.")
else()
    message(STATUS "TOSA Serialization Library located at: ${TOSA_SERIALIZATION_LIBRARY_PATH}")
    target_link_libraries(utils PUBLIC ${TOSA_SERIALIZATION_LIBRARY_PATH})
endif()


set(FLATBUFFERS_LIBRARY_NAMES flatbuffers libflatbuffers.a)
set(FLATBUFFERS_PATH "${SERIALIZATION_LIB_BUILD_PATH}/third_party/flatbuffers")

find_library(FLATBUFFERS_LIBRARY_PATH
        NAMES ${FLATBUFFERS_LIBRARY_NAMES}
        HINTS ${SERIALIZATION_LIB_BUILD_PATH}/third_party/flatbuffers/
        NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)

if(NOT FLATBUFFERS_LIBRARY_PATH)
    message(WARNING "Flatbuffers library not found.")
else()
    message(STATUS "Flatbuffers library located at: ${FLATBUFFERS_LIBRARY_PATH}")
    if(MSVC)
        target_link_libraries(utils PUBLIC ${FLATBUFFERS_LIBRARY_PATH})
    else()
        target_link_libraries(utils PUBLIC
                -Wl,--whole-archive ${FLATBUFFERS_LIBRARY_PATH} -Wl,--no-whole-archive)
    endif()
endif()
