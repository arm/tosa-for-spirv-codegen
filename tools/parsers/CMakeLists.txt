#
# Copyright © 2023-2026 Arm Ltd and Contributors. All rights reserved.
# SPDX-License-Identifier: Apache-2.0
#

set(CMAKE_CXX_STANDARD 17)

add_library(tosaSerializationParser
            src/TosaSerializationParser.cpp)

set_target_properties(tosaSerializationParser PROPERTIES VERSION ${TFSC_LIB_VERSION} SOVERSION ${TFSC_MAJOR_VERSION})

set(TFSC_FLATBUFFERS_INCLUDE_PATH "")
set(_tfsc_flatbuffers_include_candidates
    "${FLATBUFFERS_INCLUDE_DIR}"
    "$ENV{flatbuffers_ROOT}/include"
    "${FLATBUFFERS_SOURCE_PATH}/include"
    "${SERIALIZATION_LIB_SOURCE_PATH}/third_party/flatbuffers/include")

foreach(_tfsc_flatbuffers_include_candidate IN LISTS _tfsc_flatbuffers_include_candidates)
    if(_tfsc_flatbuffers_include_candidate AND
       EXISTS "${_tfsc_flatbuffers_include_candidate}/flatbuffers")
        set(TFSC_FLATBUFFERS_INCLUDE_PATH "${_tfsc_flatbuffers_include_candidate}")
        break()
    endif()
endforeach()

if(TFSC_FLATBUFFERS_INCLUDE_PATH)
    message(STATUS "FlatBuffers headers located at: ${TFSC_FLATBUFFERS_INCLUDE_PATH}")
else()
    message(WARNING
            "FlatBuffers public headers not found. Looked in: "
            "${_tfsc_flatbuffers_include_candidates}")
endif()

target_include_directories(tosaSerializationParser
    PUBLIC
        $<BUILD_INTERFACE:${TOOLS_PATH}/parsers/include>
        $<BUILD_INTERFACE:${SERIALIZATION_LIB_GENERATED_INCLUDE_PATH}>
        $<BUILD_INTERFACE:${SERIALIZATION_LIB_SOURCE_PATH}/include>
        $<BUILD_INTERFACE:${TFSC_FLATBUFFERS_INCLUDE_PATH}>
        $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}/tosa_for_spirv_codegen/tools/parsers>
        $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
    PRIVATE
        ${CMAKE_SOURCE_DIR}/include
        ${TOOLS_PATH}/parsers/src
        ${SERIALIZATION_LIB_SOURCE_PATH}/third_party/half/include)

# Find and link the Flatbuffers library, which is needed for the TOSA Serialization Library.
set(FLATBUFFERS_LIBRARY_NAMES flatbuffers libflatbuffers.a)
set(FLATBUFFERS_PATH "${SERIALIZATION_LIB_BUILD_PATH}/third_party/flatbuffers")

find_library(FLATBUFFERS_LIBRARY_PATH
             NAMES ${FLATBUFFERS_LIBRARY_NAMES}
             HINTS ${SERIALIZATION_LIB_BUILD_PATH}/_deps/flatbuffers-build
             NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)

if(FLATBUFFERS_LIBRARY_PATH)
    message(STATUS "Flatbuffers library located at: ${FLATBUFFERS_LIBRARY_PATH}")
    get_filename_component(FLATBUFFERS_LIBRARY_NAME "${FLATBUFFERS_LIBRARY_PATH}" NAME)
    if(MSVC)
        target_link_libraries(tosaSerializationParser PUBLIC
                $<BUILD_INTERFACE:${FLATBUFFERS_LIBRARY_PATH}>
                $<INSTALL_INTERFACE:$<INSTALL_PREFIX>/${CMAKE_INSTALL_LIBDIR}/${FLATBUFFERS_LIBRARY_NAME}>)
    else()
        target_link_libraries(tosaSerializationParser PUBLIC
                $<BUILD_INTERFACE:-Wl,--whole-archive>
                $<BUILD_INTERFACE:${FLATBUFFERS_LIBRARY_PATH}>
                $<BUILD_INTERFACE:-Wl,--no-whole-archive>
                $<INSTALL_INTERFACE:-Wl,--whole-archive>
                $<INSTALL_INTERFACE:$<INSTALL_PREFIX>/${CMAKE_INSTALL_LIBDIR}/${FLATBUFFERS_LIBRARY_NAME}>
                $<INSTALL_INTERFACE:-Wl,--no-whole-archive>)
    endif()
    install(FILES ${FLATBUFFERS_LIBRARY_PATH}
            DESTINATION ${CMAKE_INSTALL_LIBDIR})
else()
    message(WARNING "Flatbuffers library not found.")
endif()

# Find TOSA Serialization Library
set(TOSA_SERIALIZATION_LIBRARY_NAMES tosa_serialization_lib libtosa_serialization_lib.a)
set(TOSA_SERIALIZATION_PATH "${SERIALIZATION_LIB_BUILD_PATH}")

find_library(TOSA_SERIALIZATION_LIBRARY_PATH
             NAMES ${TOSA_SERIALIZATION_LIBRARY_NAMES}
             HINTS ${TOSA_SERIALIZATION_PATH}
             NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)

if(TOSA_SERIALIZATION_LIBRARY_PATH)
    message(STATUS "TOSA Serialization Library located at: ${TOSA_SERIALIZATION_LIBRARY_PATH}")
    get_filename_component(TOSA_SERIALIZATION_LIBRARY_NAME "${TOSA_SERIALIZATION_LIBRARY_PATH}" NAME)
    target_link_libraries(tosaSerializationParser PUBLIC
            $<BUILD_INTERFACE:${TOSA_SERIALIZATION_LIBRARY_PATH}>
            $<INSTALL_INTERFACE:$<INSTALL_PREFIX>/${CMAKE_INSTALL_LIBDIR}/${TOSA_SERIALIZATION_LIBRARY_NAME}>)
    install(FILES ${TOSA_SERIALIZATION_LIBRARY_PATH}
            DESTINATION ${CMAKE_INSTALL_LIBDIR})
else()
    message(WARNING "TOSA Serialization Library (${TOSA_SERIALIZATION_LIBRARY_PATH}) not found.")
endif()

# Keep SPIR-V tool headers out of the installed public interface.
target_include_directories(tosa_for_spirv_codegen PRIVATE ${SPIRV_TOOLS_SOURCE_PATH}/include)
target_link_libraries(tosaSerializationParser PUBLIC tosa_for_spirv_codegen)

# Gather the headers to be installed
file(GLOB PUBLIC_HEADERS_PARSER ${TOOLS_PATH}/parsers/include/*.hpp)

# Set the public headers
set_target_properties(tosaSerializationParser
        PROPERTIES
        PUBLIC_HEADER "${PUBLIC_HEADERS_PARSER}")

install(DIRECTORY ${SERIALIZATION_LIB_SOURCE_PATH}/include/
        DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})

if(EXISTS "${SERIALIZATION_LIB_GENERATED_INCLUDE_PATH}")
    install(DIRECTORY ${SERIALIZATION_LIB_GENERATED_INCLUDE_PATH}/
            DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
endif()

if(TFSC_FLATBUFFERS_INCLUDE_PATH)
    file(GLOB_RECURSE FLATBUFFERS_PUBLIC_HEADERS
            RELATIVE "${TFSC_FLATBUFFERS_INCLUDE_PATH}"
            "${TFSC_FLATBUFFERS_INCLUDE_PATH}/flatbuffers/*")

    foreach(flatbuffers_header IN LISTS FLATBUFFERS_PUBLIC_HEADERS)
        if(IS_DIRECTORY "${TFSC_FLATBUFFERS_INCLUDE_PATH}/${flatbuffers_header}")
            continue()
        endif()

        get_filename_component(flatbuffers_header_dir "${flatbuffers_header}" DIRECTORY)
        install(FILES "${TFSC_FLATBUFFERS_INCLUDE_PATH}/${flatbuffers_header}"
                DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}/${flatbuffers_header_dir}")
    endforeach()
endif()

# Install the libraries and headers
install(TARGETS tosaSerializationParser
        EXPORT tosa_for_spirv_codegenTargets
        ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
        LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
        INCLUDES DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/tosa_for_spirv_codegen/tools/parsers ${CMAKE_INSTALL_INCLUDEDIR}
        PUBLIC_HEADER DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/tosa_for_spirv_codegen/tools/parsers)
