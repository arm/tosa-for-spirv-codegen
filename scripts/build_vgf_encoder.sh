#!/usr/bin/env bash
#
# Copyright © 2024-2026 Arm Ltd and Contributors. All rights reserved.
# SPDX-License-Identifier: Apache-2.0
#

source "$(dirname "$0")/scripts_common.sh"

BUILD_TYPE=$1
CMAKE_PATH=$2
TARGET=$3
shift 3
BUILD_JOBS="$(GetBuildJobs)"
TARGET_CMAKE_ARGS=("$@")
HOST_CMAKE_PATH=${TFSC_HOST_CMAKE_PATH:-$CMAKE_PATH}

VGF_ENCODER_DIR=$EXTERNAL_DIR/vgf_encoder
BUILD_DIR=$VGF_ENCODER_DIR/build

rm -rf "$BUILD_DIR"
mkdir -p "$BUILD_DIR"
pushd "$BUILD_DIR" > /dev/null

# Make sure we are getting an x86-64 build of flatc
FLATC_PATH="$EXTERNAL_DIR/flatbuffers/build/flatc"
FLATC_NATIVE_BUILD_DIR="$EXTERNAL_DIR/flatbuffers/build"

# Build host flatbuffers so VGF can run flatc while cross-compiling target libs.
rm -rf "$FLATC_NATIVE_BUILD_DIR"
mkdir -p "$FLATC_NATIVE_BUILD_DIR"
pushd "$FLATC_NATIVE_BUILD_DIR" > /dev/null

HOST_CMAKE_ENV=()
if [ -n "${TFSC_HOST_C_COMPILER:-}" ]; then
  HOST_CMAKE_ENV+=(CC="$TFSC_HOST_C_COMPILER")
fi
if [ -n "${TFSC_HOST_CXX_COMPILER:-}" ]; then
  HOST_CMAKE_ENV+=(CXX="$TFSC_HOST_CXX_COMPILER")
fi

env "${HOST_CMAKE_ENV[@]}" "$HOST_CMAKE_PATH" \
  -DFLATBUFFERS_BUILD_TESTS=OFF \
  -DFLATBUFFERS_BUILD_FLATHASH=OFF \
  -DFLATBUFFERS_BUILD_FLATC=ON \
  -S .. -B . || {
    echo "Failed to configure host flatbuffers build."
    exit 1
  }

env "${HOST_CMAKE_ENV[@]}" "$HOST_CMAKE_PATH" --build . --target flatc -j"$BUILD_JOBS" || {
  echo "Failed to build host flatbuffers (flatc)."
  exit 1
}
popd > /dev/null

CMARGS="-DCMAKE_BUILD_TYPE=$BUILD_TYPE \
        -DARGPARSE_PATH=$EXTERNAL_DIR/argparse \
        -DJSON_PATH=$EXTERNAL_DIR/json \
        -DFLATBUFFERS_PATH=$EXTERNAL_DIR/flatbuffers \
        -DML_SDK_VGF_LIB_BUILD_TESTS=0 \
        -DML_SDK_VGF_LIB_BUILD_TOOLS=1 \
        -DFLATC_PATH=$FLATC_PATH"

if [ "$TARGET" = "ANDROID" ]; then
    CMARGS="$CMARGS \
            -DCMAKE_SYSTEM_NAME=Android \
            -DCMAKE_TOOLCHAIN_FILE=$NDK_DIR/build/cmake/android.toolchain.cmake \
            -DCMAKE_ANDROID_NDK=$NDK_DIR \
            -DANDROID_ABI=$ANDROID_ABI \
            -DANDROID_PLATFORM=android-$ANDROID_API \
            -DFLATC_PATH=$FLATC_PATH"
fi

CXXFLAGS="-fPIC" "$CMAKE_PATH" $CMARGS "${TARGET_CMAKE_ARGS[@]}" -S .. -B .
AssertZeroExitCode "CMake for VGF encoder failed"

"$CMAKE_PATH" --build . -j"$BUILD_JOBS"
AssertZeroExitCode "Build of VGF encoder failed"
