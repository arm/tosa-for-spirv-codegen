#!/usr/bin/env bash

#
# Copyright © 2024-2026 Arm Ltd and Contributors. All rights reserved.
# SPDX-License-Identifier: Apache-2.0
#

USERNAME=$1

source "$(dirname "$0")/scripts_common.sh"

ARGPARSE_DIR=$EXTERNAL_DIR/argparse

rm -rf $ARGPARSE_DIR

# Pinned SHA of argparse v3.1
ARGPARSE_REVISION="68fd0277eea5412aff9b91c0b70efc698359dae0"

echo "+++ Cloning Argparse"
mkdir -p $ARGPARSE_DIR
git clone https://github.com/p-ranav/argparse.git $ARGPARSE_DIR
AssertZeroExitCode "Cloning Argparse failed"


git -C $ARGPARSE_DIR checkout $ARGPARSE_REVISION
AssertZeroExitCode "Checking out Argparse revision $ARGPARSE_REVISION failed"
