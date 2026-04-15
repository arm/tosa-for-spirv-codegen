//
// Copyright © 2023-2026 Arm Ltd and Contributors. All rights reserved.
// SPDX-License-Identifier: Apache-2.0
//

#pragma once

#include <string>

#include <tosa_serialization_handler.h>

namespace tfsc::generator
{

int RunGenerator(int argc, char** argv);

void LoadGraph(tosa::TosaSerializationHandler& handler,
               const std::string& tosaFile,
               const std::string& jsonFile,
               const std::string& schemaFile);

} // namespace tfsc::generator
