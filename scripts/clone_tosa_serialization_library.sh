#!/usr/bin/env bash

#
# Copyright © 2023-2026 Arm Ltd and Contributors. All rights reserved.
# SPDX-License-Identifier: Apache-2.0
#

source "$(dirname "$0")/scripts_common.sh"

TOSA_TOOLS_DIR=$EXTERNAL_DIR/tosa-tools

rm -rf $TOSA_TOOLS_DIR

TOSA_SERIALIZATION_LIB_REVISION="5cb61332666c6d1ee56ef4c227b20e91a9c3cc0c" # Released with TOSA Software v2026.05.0

echo "+++ Cloning TOSA Serialization Library"
git clone "https://gitlab.arm.com/tosa/tosa-tools.git" $TOSA_TOOLS_DIR
AssertZeroExitCode "Cloning TOSA Serialization Library repository failed"

git -C $TOSA_TOOLS_DIR checkout $TOSA_SERIALIZATION_LIB_REVISION
AssertZeroExitCode "Checking out TOSA Serialization Library revision $TOSA_SERIALIZATION_LIB_REVISION failed"

# Initialise Flatbuffers dependency, which is currently v2.0.6
git -C $TOSA_TOOLS_DIR submodule update --init --recursive
AssertZeroExitCode "Initializing TOSA Serialization Library submodules failed"
