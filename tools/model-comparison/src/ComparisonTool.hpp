//
// Copyright © 2025-2026 Arm Ltd and Contributors. All rights reserved.
// SPDX-License-Identifier: Apache-2.0
//

#pragma once

#include <Module.hpp>

#include <memory>
#include <string>

namespace tfsc::SPIRVComparison
{

std::shared_ptr<spirv::Module> ParseSpirvFile(const std::string& spirvFile);
int RunComparisonTool(int argc, char** argv);

} // namespace tfsc::SPIRVComparison
