#!/usr/bin/env bash

#
# Copyright © 2024-2026 Arm Ltd and Contributors. All rights reserved.
# SPDX-License-Identifier: Apache-2.0
#

USERNAME=$1

source "$(dirname "$0")/scripts_common.sh"

JSON_DIR=$EXTERNAL_DIR/json

rm -rf $JSON_DIR

# Pinned SHA for main-with-ARM-patches branch
JSON_REVISION="tags/v3.11.3"

echo "+++ Cloning JSON"
mkdir -p $JSON_DIR
git clone https://github.com/nlohmann/json.git $JSON_DIR
AssertZeroExitCode "Cloning JSON repository failed"

git -C $JSON_DIR checkout $JSON_REVISION
AssertZeroExitCode "Checking out JSON revision $JSON_REVISION failed"
