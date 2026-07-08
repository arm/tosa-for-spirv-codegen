//
// Copyright © 2026 Arm Ltd and Contributors. All rights reserved.
// SPDX-License-Identifier: Apache-2.0
//

#include "Operand.hpp"
#include "Tensor.hpp"
#include "TosaForSpirvCodegen.hpp"

#include <AssemblyUtils.hpp>
#include <Graph.hpp>
#include <Module.hpp>
#include <ModuleComparator.hpp>
#include <gtest/gtest.h>
#include <memory>
#include <spirv/SPIRVDefinitions.hpp>
#include <spirv/unified1/spirv.hpp>
#include <string>
#include <vector>
namespace
{
static const std::string CustomOpModel =
    R"(               OpCapability Shader
               OpCapability TensorsARM
               OpCapability GraphARM
               OpCapability VulkanMemoryModel
               OpCapability ReplicatedCompositesEXT
               OpExtension "SPV_ARM_graph"
               OpExtension "SPV_ARM_tensors"
               OpExtension "SPV_EXT_replicated_composites"
          %2 = OpExtInstImport "Arm.ExperimentalMLOperations.1"
          %1 = OpExtInstImport "TOSA.001000.1"
               OpMemoryModel Logical Vulkan
         %38 = OpString "SelfAttentionOp"
               OpDecorate %15 Binding 0
               OpDecorate %15 DescriptorSet 0
               OpDecorate %17 DescriptorSet 0
               OpDecorate %17 Binding 1
               OpDecorate %20 DescriptorSet 0
               OpDecorate %20 Binding 2
               OpDecorate %40 DescriptorSet 0
               OpDecorate %40 Binding 3
       %bool = OpTypeBool
       %uint = OpTypeInt 32 0
      %float = OpTypeFloat 32
     %uint_4 = OpConstant %uint 4
%_arr_uint_uint_4 = OpTypeArray %uint %uint_4
     %uint_1 = OpConstant %uint 1
%_arr_uint_uint_1 = OpTypeArray %uint %uint_1
     %uint_2 = OpConstant %uint 2
%_arr_uint_uint_2 = OpTypeArray %uint %uint_2
     %uint_8 = OpConstant %uint 8
    %uint_16 = OpConstant %uint 16
    %uint_64 = OpConstant %uint 64
         %12 = OpConstantComposite %_arr_uint_uint_4 %uint_1 %uint_8 %uint_16 %uint_64
         %13 = OpTypeTensorARM %float %uint_4 %12
%_ptr_UniformConstant_13 = OpTypePointer UniformConstant %13
       %true = OpConstantTrue %bool
     %uint_0 = OpConstant %uint 0
    %float_1 = OpConstant %float 1
         %23 = OpConstantComposite %_arr_uint_uint_1 %uint_1
         %35 = OpTypeTensorARM %float %uint_1 %23
         %37 = OpConstantComposite %35 %float_1
         %27 = OpTypeTensorARM %bool %uint_1 %23
         %34 = OpConstantComposite %27 %true
         %30 = OpConstantComposite %_arr_uint_uint_2 %uint_16 %uint_16
         %24 = OpTypeTensorARM %uint %uint_1 %23
         %25 = OpConstantNull %24
         %28 = OpConstantNull %27
         %15 = OpVariable %_ptr_UniformConstant_13 UniformConstant
         %17 = OpVariable %_ptr_UniformConstant_13 UniformConstant
         %20 = OpVariable %_ptr_UniformConstant_13 UniformConstant
         %40 = OpVariable %_ptr_UniformConstant_13 UniformConstant
         %31 = OpTypeTensorARM %bool %uint_2 %30
         %33 = OpConstantCompositeReplicateEXT %31 %true
         %41 = OpTypeGraphARM 3 %13 %13 %13 %13
               OpGraphEntryPointARM %42 "main" %15 %17 %20 %40
         %42 = OpGraphARM %41
         %16 = OpGraphInputARM %13 %uint_0
         %18 = OpGraphInputARM %13 %uint_1
         %21 = OpGraphInputARM %13 %uint_2
         %39 = OpExtInst %13 %2 CALL 0 %38 %16 %18 %21 %25 %28 %33 %34 %37
               OpGraphSetOutputARM %39 %uint_0
               OpGraphEndARM
)";
} // namespace
namespace tfsc::spirv
{
using namespace tfsc::tosa;

ResId AddCustomOp(spirv::Module& module, Operand armImportInst, Tensor resultTensor, const std::vector<ResId>& inputs)
{
    std::vector<Operand> operands;
    operands.reserve(5 + inputs.size());

    const std::string name = "SelfAttentionOp";
    Operand opName = module.EmplaceInstruction(spv::Op::OpString, {RESID, Operand{name}});

    Operand resultTypeOp = CreateTensor(resultTensor, module);
    operands.push_back(resultTypeOp);

    operands.push_back(RESID);

    operands.push_back(armImportInst);

    operands.push_back(Operand{0u});

    operands.push_back(Operand{0u});
    operands.push_back(opName);

    for (const auto& in : inputs)
    {
        operands.push_back(Operand{in});
    }

    return module.EmplaceInstruction(spv::Op::OpExtInst, {operands}).m_InstructionPtr;
}

TEST(GraphTests, CustomOP)
{
    auto module = CreateModule();

    const std::string armStr = "Arm.ExperimentalMLOperations.1";
    Operand armImportInst = module->EmplaceInstruction(spv::Op::OpExtInstImport, {RESID, Operand{armStr}});

    auto AddCustomOpFac = [&module, &armImportInst](Tensor resultTensor, const std::vector<ResId>& inputRes) {
        return AddCustomOp(*module.get(), armImportInst, resultTensor, inputRes);
    };

    Graph graph(module, "main");

    auto B = 1U;
    auto H = 8U;
    auto L = 16U;
    auto E = 64U;
    auto S = 16U;
    auto Ev = 64U;

    Tensor inputTensorQ(DataType::float32_t, {B, H, L, E});
    Tensor inputTensorK(DataType::float32_t, {B, H, S, E});
    Tensor inputTensorV(DataType::float32_t, {B, H, S, Ev});
    // (B, H, L, E)
    ResId q = graph.AddInput(inputTensorQ, 0);
    // (B, H, S, E)
    ResId k = graph.AddInput(inputTensorK, 1);
    // (B, H, S, Ev)
    ResId v = graph.AddInput(inputTensorV, 2);
    ResId causal_mask_type = graph.AddTensorConstant(Attribute{0});
    ResId enable_attn_mask = graph.AddTensorConstant(Attribute{false});
    // Shape [L,S]
    std::vector<uint8_t> attnMaskData(L * S, 1U);
    ResId attn_mask = graph.AddTensorConstant(Attribute(attnMaskData, DataType::bool_t, {L, S}));
    ResId enable_scale = graph.AddTensorConstant(Attribute{true});
    // Scale does not look optional in docs above
    ResId scale = graph.AddTensorConstant(Attribute{std::vector<float>{1.0f}, DataType::float32_t});
    // enable_attn_mask and causal_mask_type=1 cannot be true at the same time.

    Tensor outputTensor(DataType::float32_t, {1, 8, 16, 64});

    ResId customOp =
        AddCustomOpFac(outputTensor, {q, k, v, causal_mask_type, enable_attn_mask, attn_mask, enable_scale, scale});

    graph.AddOutput(customOp, 3);

    graph.FinalizeGraph();

    auto binary = tfsc::WriteToBinary(module);

    const auto roundTrippedModule = testutils::LoadSPIRVDisassembly(testutils::DisassembleSPIRV(binary, true));
    const auto diff = testutils::CompareModules(roundTrippedModule, CustomOpModel);
    EXPECT_TRUE(diff.empty()) << diff;
}

} // namespace tfsc::spirv
