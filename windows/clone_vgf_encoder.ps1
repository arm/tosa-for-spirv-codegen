#
# Copyright © 2025-2026 Arm Ltd and Contributors. All rights reserved.
# SPDX-License-Identifier: Apache-2.0
#

param(
  [Parameter(Mandatory)][string]$ExternalDir,
  [Parameter(Mandatory)][string]$Username
)

$VgfEncoderDir = Join-Path $ExternalDir "vgf_encoder"
New-Item -ItemType Directory -Force -Path $VgfEncoderDir | Out-Null
git clone https://github.com/arm/ai-ml-sdk-vgf-library.git $VgfEncoderDir
Push-Location $VgfEncoderDir
git checkout f5814b5977aa7b708a956cf02bfca28969defe16
Pop-Location


