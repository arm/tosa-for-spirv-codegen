#!/usr/bin/env bash

#
# Copyright © 2023-2026 Arm Ltd and Contributors. All rights reserved.
# SPDX-License-Identifier: Apache-2.0
#

source "$(dirname "$0")/scripts_common.sh"

TOSA_TOOLS_DIR=$EXTERNAL_DIR/tosa-tools

rm -rf $TOSA_TOOLS_DIR

TOSA_SERIALIZATION_LIB_REVISION="cff9c73b74a2750d89ffea1fb0bd342d238772d6" # fix(cts): Mark SHAPE ops as part of TosaExtShape extension

echo "+++ Cloning TOSA Serialization Library"
git clone "https://gitlab.arm.com/tosa/tosa-tools.git" $TOSA_TOOLS_DIR
AssertZeroExitCode "Cloning TOSA Serialization Library repository failed"

git -C $TOSA_TOOLS_DIR checkout $TOSA_SERIALIZATION_LIB_REVISION
AssertZeroExitCode "Checking out TOSA Serialization Library revision $TOSA_SERIALIZATION_LIB_REVISION failed"

# Initialise Flatbuffers dependency
git -C $TOSA_TOOLS_DIR submodule update --init --recursive
AssertZeroExitCode "Initializing TOSA Serialization Library submodules failed"
