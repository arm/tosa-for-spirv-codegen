//
// Copyright © 2025-2026 Arm Ltd and Contributors. All rights reserved.
// SPDX-License-Identifier: Apache-2.0
//

#pragma once
#include <string>

namespace spirvmodels
{
static const std::string SPIRV_BASELINE_HEADER = "               OpCapability Shader\n"
                                                 "               OpCapability VulkanMemoryModel\n"
                                                 "          %1 = OpExtInstImport \"TOSA.001000.1\"\n"
                                                 "               OpMemoryModel Logical Vulkan\n";

static const std::string SPIRV_HEADER = "               OpCapability Shader\n"
                                        "               OpCapability Float16\n"
                                        "               OpCapability Int64\n"
                                        "               OpCapability Int16\n"
                                        "               OpCapability Int8\n"
                                        "               OpCapability TensorsARM\n"
                                        "               OpCapability GraphARM\n"
                                        "               OpCapability Float8EXT\n"
                                        "               OpCapability BFloat16TypeKHR\n"
                                        "               OpCapability VulkanMemoryModel\n"
                                        "               OpCapability ReplicatedCompositesEXT\n"
                                        "               OpExtension \"SPV_ARM_graph\"\n"
                                        "               OpExtension \"SPV_ARM_tensors\"\n"
                                        "               OpExtension \"SPV_EXT_float8\"\n"
                                        "               OpExtension \"SPV_EXT_replicated_composites\"\n"
                                        "               OpExtension \"SPV_KHR_bfloat16\"\n"
                                        "          %1 = OpExtInstImport \"TOSA.001000.1\"\n"
                                        "               OpMemoryModel Logical Vulkan\n";
} // namespace spirvmodels
