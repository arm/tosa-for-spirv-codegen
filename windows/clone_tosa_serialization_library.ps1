#
# Copyright © 2025 Arm Ltd and Contributors. All rights reserved.
# SPDX-License-Identifier: Apache-2.0
#

param(
  [Parameter(Mandatory)][string]$ExternalDir,
  [Parameter(Mandatory)][string]$Username
)

$TosaToolsDir = Join-Path $ExternalDir "tosa-tools"
New-Item -ItemType Directory -Force -Path $TosaToolsDir | Out-Null
git clone "https://gitlab.arm.com/tosa/tosa-tools" $TosaToolsDir
Push-Location $TosaToolsDir/serialization
git checkout 5cb61332666c6d1ee56ef4c227b20e91a9c3cc0c
git submodule update --init --recursive
Pop-Location




