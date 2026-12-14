#
# Copyright © 2025-2026 Arm Ltd and Contributors. All rights reserved.
# SPDX-License-Identifier: Apache-2.0
#

set(CMAKE_CXX_STANDARD 17)

set(TOOL_SOURCE src/main.cpp)
set(TOSA_REGEN_SOURCE
    src/RegenTool.cpp
    src/TosaOperator.cpp
    src/TosaRegen.cpp
    src/SpirvParser.cpp)

add_library(tosaregen STATIC ${TOSA_REGEN_SOURCE})
target_include_directories(tosaregen PRIVATE ${TOOLS_PATH}/tosa-regen/include)
target_include_directories(tosaregen PRIVATE ${PROJECT_SOURCE_DIR}/include ${PROJECT_SOURCE_DIR}/include/tosa ${PROJECT_SOURCE_DIR}/include/spirv)
target_include_directories(tosaregen PRIVATE ${TOOLS_PATH}/model-comparison/include)
target_include_directories(tosaregen PRIVATE ${SPIRV_HEADERS_SOURCE_PATH}/include)
target_include_directories(tosaregen PRIVATE ${SPIRV_HEADERS_SOURCE_PATH})
target_include_directories(tosaregen PRIVATE ${PROJECT_SOURCE_DIR}/src)

# Executable tool
add_executable(tosa-regen ${TOOL_SOURCE})
target_include_directories(tosa-regen PRIVATE ${TOOLS_PATH}/tosa-regen/include)
target_include_directories(tosa-regen PRIVATE ${PROJECT_SOURCE_DIR}/include ${PROJECT_SOURCE_DIR}/include/tosa ${PROJECT_SOURCE_DIR}/include/spirv)
target_include_directories(tosa-regen PRIVATE ${TOOLS_PATH}/utils/include)
target_include_directories(tosa-regen PRIVATE ${PROJECT_SOURCE_DIR}/src)
target_include_directories(tosa-regen PRIVATE ${SPIRV_HEADERS_SOURCE_PATH}/include)
target_include_directories(tosa-regen PRIVATE ${SPIRV_HEADERS_SOURCE_PATH})

# Find and link the Flatbuffers library, which is needed for the TOSA Serialization Library.
set(FLATBUFFERS_LIBRARY_NAMES flatbuffers libflatbuffers.a)
set(FLATBUFFERS_PATH "${SERIALIZATION_LIB_BUILD_PATH}/third_party/flatbuffers")

find_library(FLATBUFFERS_LIBRARY_PATH
             NAMES ${FLATBUFFERS_LIBRARY_NAMES}
             HINTS ${SERIALIZATION_LIB_BUILD_PATH}/_deps/flatbuffers-build
             NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)

if(FLATBUFFERS_LIBRARY_PATH)
    message(STATUS "Flatbuffers library located at: ${FLATBUFFERS_LIBRARY_PATH}")
    if(MSVC)
        target_link_libraries(tosaregen PRIVATE ${FLATBUFFERS_LIBRARY_PATH})
    else()
        target_link_libraries(tosaregen PRIVATE
                -Wl,--whole-archive ${FLATBUFFERS_LIBRARY_PATH} -Wl,--no-whole-archive)
    endif()
else()
    message(WARNING "Flatbuffers library not found.")
endif()


target_include_directories(tosaregen SYSTEM PRIVATE ${FLATBUFFERS_SOURCE_PATH}/include)
target_include_directories(tosa-regen SYSTEM PRIVATE ${FLATBUFFERS_SOURCE_PATH}/include)

# Find TOSA Serialization Library
set(TOSA_SERIALIZATION_LIBRARY_NAMES tosa_serialization_lib libtosa_serialization_lib.a)
set(TOSA_SERIALIZATION_PATH "${SERIALIZATION_LIB_BUILD_PATH}")

find_library(TOSA_SERIALIZATION_LIBRARY_PATH
             NAMES ${TOSA_SERIALIZATION_LIBRARY_NAMES}
             HINTS ${TOSA_SERIALIZATION_PATH}
             NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)

if(TOSA_SERIALIZATION_LIBRARY_PATH)
    message(STATUS "TOSA Serialization Library located at: ${TOSA_SERIALIZATION_LIBRARY_PATH}")
    target_link_libraries(tosaregen PRIVATE ${TOSA_SERIALIZATION_LIBRARY_PATH})
else()
    message(WARNING "TOSA Serialization Library (${TOSA_SERIALIZATION_LIBRARY_PATH}) not found.")
endif()

# Include headers for dependencies and sub dependencies of the TOSA Serialization Library
target_include_directories(tosaregen SYSTEM PRIVATE ${SERIALIZATION_LIB_GENERATED_INCLUDE_PATH})
target_include_directories(tosaregen SYSTEM PRIVATE ${SERIALIZATION_LIB_SOURCE_PATH}/include)
target_include_directories(tosaregen SYSTEM PRIVATE ${SERIALIZATION_LIB_SOURCE_PATH}/third_party/half/include)
target_include_directories(tosa-regen SYSTEM PRIVATE ${SERIALIZATION_LIB_GENERATED_INCLUDE_PATH})
target_include_directories(tosa-regen SYSTEM PRIVATE ${SERIALIZATION_LIB_SOURCE_PATH}/include)
target_include_directories(tosa-regen SYSTEM PRIVATE ${SERIALIZATION_LIB_SOURCE_PATH}/third_party/half/include)


# Link libraries
target_link_libraries(tosaregen PRIVATE tosa_for_spirv_codegen)
target_link_libraries(tosaregen PRIVATE utils)

target_link_libraries(tosa-regen PRIVATE tosa_for_spirv_codegen)
target_link_libraries(tosa-regen PRIVATE utils)
target_link_libraries(tosa-regen PRIVATE tosaregen)
target_link_libraries(tosa-regen PRIVATE module_comparator)
target_include_directories(tosa-regen PRIVATE ${TOOLS_PATH}/model-comparison/include)

install(TARGETS tosa-regen
        RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
