#
# Copyright © 2025 Arm Ltd and Contributors. All rights reserved.
# SPDX-License-Identifier: Apache-2.0
#

param(
  [Parameter(Mandatory)][string]$ExternalDir,
  [Parameter(Mandatory)][string]$Username
)

$SpirvHeadersDir = (Join-Path $ExternalDir "SPIRV-Headers").Replace('\','/')
New-Item -ItemType Directory -Force -Path $SpirvHeadersDir | Out-Null
git clone https://github.com/KhronosGroup/SPIRV-Headers.git $SpirvHeadersDir
Push-Location $SpirvHeadersDir
git checkout 575b6512579ebde466ed3dfc04e413439d14d95d
Pop-Location


