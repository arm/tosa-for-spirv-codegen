//
// Copyright © 2025-2026 Arm Ltd and Contributors. All rights reserved.
// SPDX-License-Identifier: Apache-2.0
//

#include <InstructionOrderingPolicy.hpp>
#include <Module.hpp>
#include <gtest/gtest.h>

namespace tfsc::spirv
{

TEST(TOSA_FOR_SPIRV_CODEGEN, Instruction)
{
    // Test that we can create an Instruction object and test its methods.
    Operand operand1(static_cast<uint32_t>(spv::Capability::CapabilityVulkanMemoryModel));
    Operand operand2(static_cast<uint32_t>(spv::Capability::CapabilityShader));
    std::vector<Operand> operands{operand1, operand2};

    Instruction instruction1(spv::Op::OpCapability, operands);
    EXPECT_EQ(instruction1.GetOpCode(), spv::Op::OpCapability);
    EXPECT_EQ(instruction1.m_Operands.size(), 2);
    EXPECT_EQ(instruction1.m_WordCount, 3);
}

// Test Instruction Constructor
TEST(InstructionTests, Constructor)
{
    Instruction instruction{spv::Op::OpTypeInt, {Operand{1}, Operand{"Test"}}};

    EXPECT_EQ(instruction.GetOpCode(), spv::Op::OpTypeInt);
    EXPECT_EQ(instruction.m_Operands.size(), 2);
    EXPECT_EQ(instruction.m_WordCount, 1 + Operand(1).WordSize() + Operand("Test").WordSize());
}

// Test Comparator - Different Opcodes
TEST(InstructionTests, CompareDifferentOpcodes)
{
    Instruction inst1{spv::Op::OpTypeInt, {Operand{0u}}};
    Instruction inst2{spv::Op::OpTypeFloat, {Operand{0u}}};

    DefaultInstructionOrderingPolicy orderingPolicy;
    EXPECT_TRUE(orderingPolicy(inst1, inst2));
    EXPECT_FALSE(orderingPolicy(inst2, inst1));
}

// Test ordering policy - same opcode, different operand sizes
TEST(InstructionTests, CompareDifferentOperandSizes)
{
    Instruction inst1{spv::Op::OpTypeInt, {Operand{1}}};
    Instruction inst2{spv::Op::OpTypeInt, {Operand{1}, Operand{2}}};

    DefaultInstructionOrderingPolicy orderingPolicy;

    // Smaller operand count should be first
    EXPECT_TRUE(orderingPolicy(inst1, inst2));
    EXPECT_FALSE(orderingPolicy(inst2, inst1));
}

// Test ordering policy - operand comparison with ResID
TEST(InstructionTests, CompareOperandsWithResID)
{
    Instruction inst1{spv::Op::OpTypeInt, {Operand{1}, Operand{2, RES_ID}}};
    Instruction inst2{spv::Op::OpTypeInt, {Operand{1}, Operand{3, RES_ID}}};

    DefaultInstructionOrderingPolicy orderingPolicy;
    EXPECT_FALSE(orderingPolicy(inst1, inst2));
}

// Test ordering policy - instruction pointer comparison
TEST(InstructionTests, CompareInstructionPointers)
{
    Instruction instruction1{spv::Op::OpTypeInt, {Operand{0u}}};
    Instruction instruction2{spv::Op::OpTypeInt, {Operand{1}}};

    Operand instrOp1(&instruction1);
    Operand instrOp2(&instruction2);

    Instruction inst1{spv::Op::OpTypeInt, {instrOp1}};
    Instruction inst2{spv::Op::OpTypeInt, {instrOp2}};

    DefaultInstructionOrderingPolicy orderingPolicy;
    EXPECT_EQ(orderingPolicy(inst1, inst2), instrOp1.m_InstructionPtr < instrOp2.m_InstructionPtr);
}

// Test ordering policy - equal instructions
TEST(InstructionTests, CompareEqualInstructions)
{
    Instruction inst1{spv::Op::OpTypeInt, {Operand{1}, Operand{2}}};
    Instruction inst2{spv::Op::OpTypeInt, {Operand{1}, Operand{2}}};

    DefaultInstructionOrderingPolicy orderingPolicy;
    EXPECT_FALSE(orderingPolicy(inst1, inst2));
    EXPECT_FALSE(orderingPolicy(inst2, inst1));
}

// Test EmplaceInstruction - Different Instructions
TEST(ModuleTests, EmplaceUniqueInstruction)
{
    Module module;
    Operand op1 = module.EmplaceInstruction(spv::Op::OpTypeInt, {Operand{1}});
    Operand op2 = module.EmplaceInstruction(spv::Op::OpTypeFloat, {Operand{1}});

    EXPECT_NE(op1.m_InstructionPtr, nullptr);
    EXPECT_NE(op2.m_InstructionPtr, nullptr);
    EXPECT_NE(op1, op2);
}

// Test EmplaceInstruction - Handles Duplicate Instructions
TEST(ModuleTests, EmplaceDuplicateInstruction)
{
    Module module;
    Operand op1 = module.EmplaceInstruction(spv::Op::OpTypeInt, {Operand{1}});
    Operand op2 = module.EmplaceInstruction(spv::Op::OpTypeInt, {Operand{1}});

    EXPECT_NE(op1.m_InstructionPtr, nullptr);
    EXPECT_EQ(op1, op2);
}

/// Module Tests
// Test EmplaceInstruction - OpVariable Case
TEST(ModuleTests, EmplaceOpVariable)
{
    Module module;

    Operand op1 = module.EmplaceInstruction(spv::OpVariable, {Operand{1u}});
    Operand op2 = module.EmplaceInstruction(spv::OpVariable, {Operand{1u}});

    EXPECT_NE(op1.m_InstructionPtr, nullptr);
    EXPECT_NE(op2.m_InstructionPtr, nullptr);
    EXPECT_EQ(op1, op2);
}

// Test GetInstructionsOfType - Fetching Instructions
TEST(ModuleTests, GetInstructionsOfType)
{
    Module module;

    module.EmplaceInstruction(spv::OpTypeInt, {Operand{1}});
    module.EmplaceInstruction(spv::OpTypeInt, {Operand{2}});
    module.EmplaceInstruction(spv::OpTypeFloat, {Operand{3}});
    auto range = module.GetInstructionsOfType(spv::OpTypeInt);

    // At least one should exist
    EXPECT_NE(range.first, range.second);

    auto count = std::distance(range.first, range.second);
    // Two OpTypeInt instructions should exist
    EXPECT_EQ(count, 2);
}

// Test EmplaceInstructionNonUnique - Instructions are Always Unique
TEST(ModuleTests, EmplaceInstructionNonUniqueCreatesUniqueInstructions)
{
    Module module;

    Operand op1 = module.EmplaceInstructionNonUnique(spv::OpTypeInt, {Operand{1}, RESID});
    Operand op2 = module.EmplaceInstructionNonUnique(spv::OpTypeInt, {Operand{1}, RESID});

    // Both instructions should have unique pointers
    EXPECT_NE(op1.m_InstructionPtr, nullptr);
    EXPECT_NE(op2.m_InstructionPtr, nullptr);
    EXPECT_NE(op1, op2);

    auto& inst1Operands = op1.m_InstructionPtr->m_Operands;
    auto& inst2Operands = op2.m_InstructionPtr->m_Operands;

    EXPECT_EQ(inst1Operands.size(), inst2Operands.size());
    bool hasDifferentResId = false;

    for (size_t i = 0; i < inst1Operands.size(); ++i)
    {
        if (inst1Operands[i].m_Type == RES_ID && inst2Operands[i].m_Type == RES_ID)
        {
            if (inst1Operands[i].m_LiteralWord != inst2Operands[i].m_LiteralWord)
            {
                hasDifferentResId = true;
                break;
            }
        }
    }
    EXPECT_TRUE(hasDifferentResId);
}

} // namespace tfsc::spirv
