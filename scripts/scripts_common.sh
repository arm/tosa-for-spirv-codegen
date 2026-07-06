#!/usr/bin/env bash

#
# Copyright © 2023-2026 Arm Ltd and Contributors. All rights reserved.
# SPDX-License-Identifier: Apache-2.0
#

# Get the location of this script
SCRIPT_DIR=$( cd -- "$( dirname -- "${BASH_SOURCE[0]}" )" &> /dev/null && pwd )
EXTERNAL_DIR=$SCRIPT_DIR/../external

function AssertZeroExitCode {
  EXITCODE=$?
  if [ $EXITCODE -ne 0 ]; then
    echo $1
    exit 1
  fi
}

function GetBuildJobs {
  local jobs="${TFSC_BUILD_JOBS:-$(nproc)}"
  if ! [[ "$jobs" =~ ^[1-9][0-9]*$ ]]; then
    echo "TFSC_BUILD_JOBS must be a positive integer." >&2
    exit 1
  fi
  printf '%s\n' "$jobs"
}
