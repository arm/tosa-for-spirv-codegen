#!/usr/bin/env bash

#
# Copyright © 2023-2026 Arm Ltd and Contributors. All rights reserved.
# SPDX-License-Identifier: Apache-2.0
#

USERNAME=$1

source "$(dirname "$0")/scripts_common.sh"

SPIRV_HEADERS_DIR=$EXTERNAL_DIR/SPIRV-Headers

rm -rf $SPIRV_HEADERS_DIR

SPIRV_HEADERS_REVISION="575b6512579ebde466ed3dfc04e413439d14d95d"

echo "+++ Cloning SPIRV-Headers"
mkdir -p $EXTERNAL_DIR
git clone https://github.com/KhronosGroup/SPIRV-Headers.git $SPIRV_HEADERS_DIR
AssertZeroExitCode "Cloning SPIRV-Headers repository failed"

git -C $SPIRV_HEADERS_DIR checkout $SPIRV_HEADERS_REVISION
AssertZeroExitCode "Checking out SPIRV-Headers revision $SPIRV_HEADERS_REVISION failed"
