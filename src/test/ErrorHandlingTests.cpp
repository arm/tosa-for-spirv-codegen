//
// Copyright © 2025-2026 Arm Ltd and Contributors. All rights reserved.
// SPDX-License-Identifier: Apache-2.0
//

#include <InstructionPlacement.hpp>
#include <Module.hpp>
#include <TosaForSpirvCodegen.hpp>
#include <TosaInstructionOrderingPolicy.hpp>

#include <gtest/gtest.h>

namespace tfsc
{

// ---- EmplaceError creates a well-formed error instruction ----

TEST(ErrorHandlingTests, EmplaceErrorCreatesInstruction)
{
    auto module = std::make_shared<spirv::Module>(spirv::TosaInstructionOrderingPolicy{});

    const auto* err = module->EmplaceError(static_cast<uint8_t>(TFSCError::UnsupportedOp), "op not supported");

    ASSERT_NE(err, nullptr);
    EXPECT_EQ(err->GetOpCode(), spirv::OpError);
    EXPECT_GE(err->m_Operands.size(), 2u);
    EXPECT_EQ(err->m_Operands[0].m_LiteralWord, static_cast<uint32_t>(TFSCError::UnsupportedOp));
    EXPECT_EQ(*err->m_Operands[1].m_LiteralStr, "op not supported");
}

// ---- IsError returns true for error ResIds, false otherwise ----

TEST(ErrorHandlingTests, IsErrorReturnsTrueForError)
{
    auto module = std::make_shared<spirv::Module>(spirv::TosaInstructionOrderingPolicy{});
    const auto* err = module->EmplaceError(static_cast<uint8_t>(TFSCError::InvalidModel), "bad model");

    EXPECT_TRUE(IsError(err));
}

TEST(ErrorHandlingTests, IsErrorReturnsFalseForNormalInstruction)
{
    auto module = std::make_shared<spirv::Module>(spirv::TosaInstructionOrderingPolicy{});

    std::vector<spirv::Operand> operands;
    operands.emplace_back(static_cast<uint32_t>(spv::CapabilityShader));
    auto op = module->EmplaceInstruction(spv::Op::OpCapability, std::move(operands));

    EXPECT_FALSE(IsError(op.m_InstructionPtr));
}

TEST(ErrorHandlingTests, IsErrorReturnsFalseForNull) { EXPECT_FALSE(IsError(nullptr)); }

// ---- CheckError returns the correct error code ----

TEST(ErrorHandlingTests, CheckErrorReturnsCorrectCode)
{
    auto module = std::make_shared<spirv::Module>(spirv::TosaInstructionOrderingPolicy{});

    const auto* err = module->EmplaceError(static_cast<uint8_t>(TFSCError::InvalidTensor), "tensor bad");
    EXPECT_EQ(CheckError(err), TFSCError::InvalidTensor);
}

TEST(ErrorHandlingTests, CheckErrorReturnsSuccessForNonError)
{
    auto module = std::make_shared<spirv::Module>(spirv::TosaInstructionOrderingPolicy{});

    std::vector<spirv::Operand> operands;
    operands.emplace_back(static_cast<uint32_t>(spv::CapabilityShader));
    auto op = module->EmplaceInstruction(spv::Op::OpCapability, std::move(operands));

    EXPECT_EQ(CheckError(op.m_InstructionPtr), TFSCError::Success);
}

TEST(ErrorHandlingTests, CheckErrorReturnsSuccessForNull) { EXPECT_EQ(CheckError(nullptr), TFSCError::Success); }

// ---- GetErrorMsg returns the message string ----

TEST(ErrorHandlingTests, GetErrorMsgReturnsMessage)
{
    auto module = std::make_shared<spirv::Module>(spirv::TosaInstructionOrderingPolicy{});
    const auto* err = module->EmplaceError(static_cast<uint8_t>(TFSCError::MissingAttribute), "pad attribute missing");

    EXPECT_EQ(GetErrorMsg(err), "pad attribute missing");
}

TEST(ErrorHandlingTests, GetErrorMsgReturnsEmptyForNonError)
{
    auto module = std::make_shared<spirv::Module>(spirv::TosaInstructionOrderingPolicy{});

    std::vector<spirv::Operand> operands;
    operands.emplace_back(static_cast<uint32_t>(spv::CapabilityShader));
    auto op = module->EmplaceInstruction(spv::Op::OpCapability, std::move(operands));

    EXPECT_EQ(GetErrorMsg(op.m_InstructionPtr), "");
}

TEST(ErrorHandlingTests, GetErrorMsgReturnsEmptyForNull) { EXPECT_EQ(GetErrorMsg(nullptr), ""); }

// ---- Multiple errors can coexist ----

TEST(ErrorHandlingTests, MultipleDistinctErrors)
{
    auto module = std::make_shared<spirv::Module>(spirv::TosaInstructionOrderingPolicy{});

    const auto* err1 = module->EmplaceError(static_cast<uint8_t>(TFSCError::UnsupportedOp), "op A");
    const auto* err2 = module->EmplaceError(static_cast<uint8_t>(TFSCError::UnsupportedType), "type B");

    ASSERT_NE(err1, nullptr);
    ASSERT_NE(err2, nullptr);
    EXPECT_NE(err1, err2);

    EXPECT_EQ(CheckError(err1), TFSCError::UnsupportedOp);
    EXPECT_EQ(GetErrorMsg(err1), "op A");

    EXPECT_EQ(CheckError(err2), TFSCError::UnsupportedType);
    EXPECT_EQ(GetErrorMsg(err2), "type B");
}

// ---- Duplicate errors are stored (AllowDuplicates) ----

TEST(ErrorHandlingTests, DuplicateErrorsAreStored)
{
    auto module = std::make_shared<spirv::Module>(spirv::TosaInstructionOrderingPolicy{});

    const auto* err1 = module->EmplaceError(static_cast<uint8_t>(TFSCError::UnsupportedOp), "same message");
    const auto* err2 = module->EmplaceError(static_cast<uint8_t>(TFSCError::UnsupportedOp), "same message");

    // Both pointers are valid (both stored, since EmplaceInstructionNonUnique is used)
    ASSERT_NE(err1, nullptr);
    ASSERT_NE(err2, nullptr);

    // Both report the same error
    EXPECT_EQ(CheckError(err1), TFSCError::UnsupportedOp);
    EXPECT_EQ(CheckError(err2), TFSCError::UnsupportedOp);
}

// ---- All enum codes round-trip through EmplaceError / CheckError ----

TEST(ErrorHandlingTests, AllErrorCodesRoundTrip)
{
    auto module = std::make_shared<spirv::Module>(spirv::TosaInstructionOrderingPolicy{});

    const TFSCError codes[] = {
        TFSCError::InvalidModel,
        TFSCError::UnsupportedOp,
        TFSCError::UnsupportedType,
        TFSCError::InvalidTensor,
        TFSCError::MissingAttribute,
        TFSCError::InvalidAttribute,
        TFSCError::SpirvBuildFail,
        TFSCError::InternalError,
        TFSCError::NotImplemented,
    };

    for (const auto code : codes)
    {
        const auto* err = module->EmplaceError(static_cast<uint8_t>(code), "test");
        ASSERT_NE(err, nullptr);
        EXPECT_EQ(CheckError(err), code);
    }
}

// ---- WriteToBinary returns empty when errors exist ----

TEST(ErrorHandlingTests, WriteToBinaryReturnsEmptyOnError)
{
    auto module = CreateModule(TOSAVersion::v1_0);

    // Module with no errors should produce non-empty binary
    auto binary = WriteToBinary(module);
    ASSERT_FALSE(binary.empty());

    // Now inject an error
    module->EmplaceError(static_cast<uint8_t>(TFSCError::InternalError), "something went wrong");

    // WriteToBinary should now return empty
    auto errorBinary = WriteToBinary(module);
    EXPECT_TRUE(errorBinary.empty());
}

// ---- Error instructions appear in GetInstructionsOfType ----

TEST(ErrorHandlingTests, GetInstructionsOfTypeFindsErrors)
{
    auto module = std::make_shared<spirv::Module>(spirv::TosaInstructionOrderingPolicy{});

    module->EmplaceError(static_cast<uint8_t>(TFSCError::UnsupportedOp), "op X");
    module->EmplaceError(static_cast<uint8_t>(TFSCError::InvalidTensor), "tensor Y");

    const auto range = module->GetInstructionsOfType(spirv::OpError);
    int count = 0;
    for (auto it = range.first; it != range.second; ++it)
    {
        EXPECT_EQ(it->GetOpCode(), spirv::OpError);
        ++count;
    }
    EXPECT_EQ(count, 2);
}

} // namespace tfsc
