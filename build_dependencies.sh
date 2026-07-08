#!/usr/bin/env bash
#
# Copyright © 2023-2026 Arm Ltd and Contributors. All rights reserved.
# SPDX-License-Identifier: Apache-2.0
#

usage() {
  echo "Usage: $CMD [-t (type) <Debug or Release>
                     -c (cmake path) <Path to cmake executable>
                     -H (host cmake path) <Path to host cmake executable>
                     -C (cmake arg) <Additional CMake argument for target dependency builds>
                     -j (jobs) <Parallel build jobs>
                     -a (build for Android)"
  exit 1
}

# Set default options
BUILD_TYPE="Release"
CMAKE_PATH="cmake" # use system cmake by default
BUILD_JOBS="$(nproc)"
HOST_CMAKE_PATH=""
TARGET_CMAKE_ARGS=()
IS_ANDROID=false

while getopts "ht:c:H:C:j:a" opt; do
  case "$opt" in
    h|\?) usage;;
    t) BUILD_TYPE="$OPTARG";;
    c) CMAKE_PATH="$OPTARG";;
    H) HOST_CMAKE_PATH="$OPTARG";;
    C) TARGET_CMAKE_ARGS+=("$OPTARG");;
    j) BUILD_JOBS="$OPTARG";;
    a) IS_ANDROID=true ;;
  esac
done
shift $((OPTIND - 1))

if ! [[ "$BUILD_JOBS" =~ ^[1-9][0-9]*$ ]]; then
  echo "BUILD_JOBS must be a positive integer."
  exit 1
fi

export TFSC_BUILD_JOBS="$BUILD_JOBS"

if [ -z "$HOST_CMAKE_PATH" ]; then
  HOST_CMAKE_PATH="$CMAKE_PATH"
fi

# If building for android
if [ "$IS_ANDROID" = true ]; then
  if [ -z "$ANDROID_ABI" ]; then
    echo "ANDROID_ABI not set, defaulting to arm64-v8a."
    export ANDROID_ABI=arm64-v8a
  else
    echo "Using ANDROID_ABI=$ANDROID_ABI"
  fi

  if [ -z "$NDK_DIR" ]; then
    echo "NDK_DIR is not set. Please set it for Android builds."
    exit 1
  elif [ ! -d "$NDK_DIR" ]; then
    echo "NDK_DIR must point to a valid directory. NDK_DIR currently points to $NDK_DIR"
    exit 1
  fi

  if [ -z "$ANDROID_API" ]; then
    export ANDROID_API=21
    echo "ANDROID_API is was not set, defaulting to version 21."
  fi
  TARGET="ANDROID"
else
  TARGET="NATIVE"
fi


function BuildSpirvTools {
  scripts/build_spirv_tools.sh "$BUILD_TYPE" "$CMAKE_PATH" "$TARGET" "${TARGET_CMAKE_ARGS[@]}" || exit 1
}

function BuildTOSASerializationLibrary {
  scripts/build_tosa_serialization_library.sh "$CMAKE_PATH" "$TARGET" "${TARGET_CMAKE_ARGS[@]}" || exit 1
}

function BuildVgfEncoder {
  TFSC_HOST_CMAKE_PATH="$HOST_CMAKE_PATH" scripts/build_vgf_encoder.sh "$BUILD_TYPE" "$CMAKE_PATH" "$TARGET" "${TARGET_CMAKE_ARGS[@]}" || exit 1
}

# Function to clean previously built third party libraries to avoid cross compiling issues
function CleanPreviouslyBuiltDependencies {
    export EXTERNAL_DIR="$(pwd)/external"
    rm -rf ${EXTERNAL_DIR}/serialization_lib/build
    rm -rf ${EXTERNAL_DIR}/vgf_encoder/build
}

echo "*** Building tfsc dependencies."

CleanPreviouslyBuiltDependencies
BuildSpirvTools
BuildTOSASerializationLibrary
BuildVgfEncoder

echo "*** All dependencies built successfully."
