//
// Copyright © 2026 Arm Ltd and Contributors. All rights reserved.
// SPDX-License-Identifier: Apache-2.0
//

#include "InstructionOrderingPolicy.hpp"
#include <Module.hpp>
#include <gtest/gtest.h>

namespace tfsc::spirv
{

// Custom ordering policy: reverse-order OpConstant by literal value.
// CompareCustom returns negative/zero/positive (tri-state) for proper bidirectional ordering.
struct ReverseConstantOrderingPolicy : CustomInstructionOrderingPolicy<ReverseConstantOrderingPolicy>
{
    constexpr int CompareCustom(const Instruction& lhs, const Instruction& rhs) const noexcept
    {
        if (lhs.m_Opcode == spv::Op::OpConstant && rhs.m_Opcode == spv::Op::OpConstant)
        {
            const auto lhsVal = lhs.m_Operands.size() > 2 ? lhs.m_Operands[2].m_LiteralWord : 0u;
            const auto rhsVal = rhs.m_Operands.size() > 2 ? rhs.m_Operands[2].m_LiteralWord : 0u;
            if (lhsVal != rhsVal)
            {
                return lhsVal > rhsVal ? -1 : 1; // reverse ordering
            }
        }
        return 0;
    }
};

// Custom placement override: move OpTypeInt to a user-defined segment (raw uint8_t value).
struct CustomPlacementPolicy : CustomInstructionOrderingPolicy<CustomPlacementPolicy>
{
    static constexpr InstructionPlacement GetPlacement(spv::Op opcode) noexcept
    {
        if (opcode == spv::Op::OpTypeInt)
        {
            return {uint8_t{250}, 0}; // arbitrary late segment
        }
        return tfsc::spirv::GetPlacement(opcode);
    }
};

TEST(CustomOrderingPolicyTests, CompileTimeSegmentOrdering)
{
    Module module;

    module.EmplaceInstructionNonUnique(spv::Op::OpTypeInt, {Operand{32u}, Operand{0u}, RESID});
    module.EmplaceInstructionNonUnique(spv::Op::OpExtension, {Operand{"SPV_EXT_replicated_composites"}});

    auto it = module.GetSpirvGraph().begin();
    ASSERT_NE(it, module.GetSpirvGraph().end());
    EXPECT_EQ(it->m_Opcode, spv::Op::OpExtension);
    ++it;
    ASSERT_NE(it, module.GetSpirvGraph().end());
    EXPECT_EQ(it->m_Opcode, spv::Op::OpTypeInt);
}

TEST(CustomOrderingPolicyTests, CustomOrderingWithinSegment)
{
    Module module(ReverseConstantOrderingPolicy{});

    module.EmplaceInstructionNonUnique(spv::Op::OpConstant,
                                       {Operand{RESID.m_LiteralWord, RES_ID}, Operand{1u}, Operand{2u}});
    module.EmplaceInstructionNonUnique(spv::Op::OpConstant,
                                       {Operand{RESID.m_LiteralWord, RES_ID}, Operand{1u}, Operand{9u}});

    auto it = module.GetSpirvGraph().begin();
    ASSERT_NE(it, module.GetSpirvGraph().end());
    EXPECT_EQ(it->m_Opcode, spv::Op::OpConstant);
    EXPECT_EQ(it->m_Operands[2].m_LiteralWord, 9u);
    ++it;
    ASSERT_NE(it, module.GetSpirvGraph().end());
    EXPECT_EQ(it->m_Opcode, spv::Op::OpConstant);
    EXPECT_EQ(it->m_Operands[2].m_LiteralWord, 2u);
}

TEST(CustomOrderingPolicyTests, CustomPlacementOverrides)
{
    Module module(CustomPlacementPolicy{});

    module.EmplaceInstructionNonUnique(spv::Op::OpTypeInt, {Operand{32u}, Operand{0u}, RESID});
    module.EmplaceInstructionNonUnique(spv::Op::OpExtension, {Operand{"SPV_EXT_replicated_composites"}});

    auto it = module.GetSpirvGraph().begin();
    ASSERT_NE(it, module.GetSpirvGraph().end());
    EXPECT_EQ(it->m_Opcode, spv::Op::OpExtension);
    ++it;
    ASSERT_NE(it, module.GetSpirvGraph().end());
    EXPECT_EQ(it->m_Opcode, spv::Op::OpTypeInt);
}

} // namespace tfsc::spirv
