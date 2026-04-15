//
// Copyright © 2026 Arm Ltd and Contributors. All rights reserved.
// SPDX-License-Identifier: Apache-2.0
//

#include <Module.hpp>
#include <gtest/gtest.h>
#include <spirv/InstructionOrderingPolicy.hpp>
#include <spirv/unified1/spirv.hpp11>

#include <algorithm>
#include <memory>

namespace tfsc::spirv
{

// Example ordering policy overriding placement for function body ops.
struct ExampleModuleOrderingPolicy : CustomInstructionOrderingPolicy<ExampleModuleOrderingPolicy>
{
    static constexpr InstructionPlacement GetPlacement(spv::Op opcode) noexcept
    {
        switch (opcode)
        {
            case spv::Op::OpFunction: return {ModuleSegment::Operators, 0};
            case spv::Op::OpLabel: return {ModuleSegment::Operators, 1};
            case spv::Op::OpReturn: return {ModuleSegment::Operators, 2};
            case spv::Op::OpFunctionEnd: return {ModuleSegment::Operators, 3};
            default: return tfsc::spirv::GetPlacement(opcode);
        }
    }
};

TEST(ExampleOrderingPolicyModule, BuildsMinimalFragmentModule)
{
    auto module = std::make_shared<Module>(ExampleModuleOrderingPolicy{});

    module->EmplaceInstructionNonUnique(spv::Op::OpCapability,
                                        {Operand{static_cast<uint32_t>(spv::Capability::CapabilityShader)}});
    module->EmplaceInstructionNonUnique(spv::Op::OpMemoryModel,
                                        {Operand{static_cast<uint32_t>(spv::AddressingModel::AddressingModelLogical)},
                                         Operand{static_cast<uint32_t>(spv::MemoryModel::MemoryModelGLSL450)}});

    const auto voidType = module->EmplaceInstructionNonUnique(spv::Op::OpTypeVoid, {RESID});
    const auto funcType = module->EmplaceInstructionNonUnique(spv::Op::OpTypeFunction, {RESID, voidType});

    const auto func = module->EmplaceInstructionNonUnique(
        spv::Op::OpFunction,
        {voidType, RESID, Operand{static_cast<uint32_t>(spv::FunctionControlMask::FunctionControlMaskNone)}, funcType});

    module->EmplaceInstructionNonUnique(
        spv::Op::OpEntryPoint,
        {Operand{static_cast<uint32_t>(spv::ExecutionModel::ExecutionModelFragment)}, func, Operand{"main"}});
    module->EmplaceInstructionNonUnique(
        spv::Op::OpExecutionMode,
        {func, Operand{static_cast<uint32_t>(spv::ExecutionMode::ExecutionModeOriginUpperLeft)}});

    module->EmplaceInstructionNonUnique(spv::Op::OpLabel, {RESID});
    module->EmplaceInstructionNonUnique(spv::Op::OpReturn, {});
    module->EmplaceInstructionNonUnique(spv::Op::OpFunctionEnd, {});

    std::vector<spv::Op> ops;
    for (const auto& inst : module->GetSpirvGraph())
    {
        ops.push_back(inst.m_Opcode);
    }

    auto index_of = [&](spv::Op opcode) { return std::find(ops.begin(), ops.end(), opcode) - ops.begin(); };

    EXPECT_LT(index_of(spv::Op::OpCapability), index_of(spv::Op::OpMemoryModel));
    EXPECT_LT(index_of(spv::Op::OpMemoryModel), index_of(spv::Op::OpEntryPoint));
    EXPECT_LT(index_of(spv::Op::OpEntryPoint), index_of(spv::Op::OpTypeVoid));
    EXPECT_LT(index_of(spv::Op::OpTypeVoid), index_of(spv::Op::OpFunction));
    EXPECT_LT(index_of(spv::Op::OpFunction), index_of(spv::Op::OpLabel));
    EXPECT_LT(index_of(spv::Op::OpLabel), index_of(spv::Op::OpReturn));
    EXPECT_LT(index_of(spv::Op::OpReturn), index_of(spv::Op::OpFunctionEnd));

    // Note: WriteToBinary is specialised for TOSA graph modules.  It handles
    // non-TOSA instructions with a result ID (OpFunction, OpLabel, etc.) via a
    // generic fallback, but does not emit instructions without a result ID
    // (OpReturn, OpFunctionEnd, OpEntryPoint, OpExecutionMode) unless they are
    // one of the explicitly handled TOSA opcodes.  A full non-TOSA module would
    // require a custom serialiser; this test validates that the ordering policy
    // produces the correct instruction ordering in the module's graph.
}

} // namespace tfsc::spirv
