#
# Copyright © 2026 Arm Ltd and Contributors. All rights reserved.
# SPDX-License-Identifier: Apache-2.0
#

# install include directories into their respective folders
install(DIRECTORY
        ${CMAKE_CURRENT_SOURCE_DIR}/include/
        DESTINATION ${TFSC_INSTALL_INCLUDEDIR})

install(DIRECTORY ${SPIRV_HEADERS_SOURCE_PATH}/spirv
        DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})

configure_package_config_file(
        ${CMAKE_CURRENT_SOURCE_DIR}/cmake/tosa_for_spirv_codegenConfig.cmake.in
        ${CMAKE_CURRENT_BINARY_DIR}/tosa_for_spirv_codegenConfig.cmake
        INSTALL_DESTINATION ${TFSC_CMAKE_PACKAGE_DIR})

write_basic_package_version_file(
        ${CMAKE_CURRENT_BINARY_DIR}/tosa_for_spirv_codegenConfigVersion.cmake
        VERSION ${TFSC_VERSION}
        COMPATIBILITY SameMajorVersion)

install(TARGETS tosa_for_spirv_codegen
        EXPORT tosa_for_spirv_codegenTargets
        ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
        LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
        RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
        INCLUDES DESTINATION ${TFSC_INSTALL_INCLUDEDIR} ${CMAKE_INSTALL_INCLUDEDIR})

install(EXPORT tosa_for_spirv_codegenTargets
        FILE tosa_for_spirv_codegenTargets.cmake
        NAMESPACE tosa_for_spirv_codegen::
        DESTINATION ${TFSC_CMAKE_PACKAGE_DIR})

install(FILES
        ${CMAKE_CURRENT_BINARY_DIR}/tosa_for_spirv_codegenConfig.cmake
        ${CMAKE_CURRENT_BINARY_DIR}/tosa_for_spirv_codegenConfigVersion.cmake
        DESTINATION ${TFSC_CMAKE_PACKAGE_DIR})