#!/usr/bin/env bash

#
# Copyright © 2023-2026 Arm Ltd and Contributors. All rights reserved.
# SPDX-License-Identifier: Apache-2.0
#

source "$(dirname "$0")/scripts_common.sh"

TOSA_SPEC_DIR=$EXTERNAL_DIR/tosa_specification

rm -rf $TOSA_SPEC_DIR

# Pinned SHA for branch
TOSA_SPEC_REVISION="v1.1.0" #SHA 47dfebb6fbaf8dfad093eee7a438e00dba907ef2

echo "+++ Cloning Tosa Specification"
git clone https://github.com/arm/tosa-specification.git $TOSA_SPEC_DIR
AssertZeroExitCode "Cloning Tosa Specification repository failed"

git -C $TOSA_SPEC_DIR checkout $TOSA_SPEC_REVISION
AssertZeroExitCode "Checking out Tosa Specification revision $TOSA_SPEC_REVISION failed"
