//
// Copyright © 2025-2026 Arm Ltd and Contributors. All rights reserved.
// SPDX-License-Identifier: Apache-2.0
//

#include <AssemblyUtils.hpp>
#include <ModuleComparator.hpp>
#include <spirvmodels/Add.hpp>

#include <spirvmodels/Conv2d.hpp>
#include <spirvmodels/MaxPool.hpp>
#include <spirvmodels/Rescale.hpp>

#include <Graph.hpp>
#include <TosaForSpirvCodegen.hpp>
#include <gtest/gtest.h>

#include <sstream>

namespace testutils
{
using namespace tfsc;
using namespace tfsc::tosa;

TEST(TESTUTILS, TestReader)
{
    const auto module0 = LoadSPIRVDisassembly(spirvmodels::SimpleMaxpool2d);
    const auto binary0 = WriteToBinary(module0);
    EXPECT_EQ(binary0.size(), 216);
}

void RoundTripModel(const std::string& model)
{
    const auto module0 = LoadSPIRVDisassembly(model);
    EXPECT_FALSE(module0->GetSpirvGraph().empty());
    const auto binary0 = WriteToBinary(module0);
    EXPECT_FALSE(binary0.empty());
    const std::string disassembly0 = DisassembleSPIRV(binary0, true);
    EXPECT_FALSE(disassembly0.empty());

    const auto module1 = LoadSPIRVDisassembly(disassembly0);
    const auto diff = CompareModules(module0, module1);
    EXPECT_TRUE(diff.empty());
}

TEST(TESTUTILS, RoundTripModels)
{
    RoundTripModel(spirvmodels::SimpleMaxpool2d);
    RoundTripModel(spirvmodels::SimpleMaxpool2dGenerator);
    RoundTripModel(spirvmodels::AddZeroDimOutputTensor);
    RoundTripModel(spirvmodels::SimpleConv2d);
    RoundTripModel(spirvmodels::Conv2DRescaleConv2D);
    RoundTripModel(spirvmodels::Conv2DRescaleConv2DDualOutput);
    RoundTripModel(spirvmodels::simpleRescale);
}

TEST(TESTUTILS, LoadSpirvDisassemblyResolvesForwardReferences)
{
    const auto reference = LoadSPIRVDisassembly(spirvmodels::SimpleMaxpool2d);
    ASSERT_NE(reference, nullptr);

    const auto disassembly = DisassembleSPIRV(WriteToBinary(reference), true);
    ASSERT_FALSE(disassembly.empty());

    std::istringstream input(disassembly);
    std::vector<std::string> lines;
    std::string line;
    while (std::getline(input, line))
    {
        lines.push_back(line);
    }

    auto typeArrayIt = std::find_if(lines.begin(), lines.end(), [](const std::string& candidate) {
        return candidate.find("OpTypeArray") != std::string::npos;
    });
    auto constantIt = std::find_if(lines.begin(), lines.end(), [](const std::string& candidate) {
        return candidate.find("= OpConstant %uint 1") != std::string::npos;
    });

    ASSERT_NE(typeArrayIt, lines.end());
    ASSERT_NE(constantIt, lines.end());

    const std::string constantLine = *constantIt;
    lines.erase(constantIt);
    lines.insert(typeArrayIt, constantLine);

    std::ostringstream reordered;
    for (const auto& current : lines)
    {
        reordered << current << '\n';
    }

    const auto parsed = LoadSPIRVDisassembly(reordered.str());
    ASSERT_NE(parsed, nullptr);
    EXPECT_TRUE(CompareModules(reference, parsed).empty());
}

TEST(TESTUTILS, LoadSpirvDisassemblyParsesBFloat16Encoding)
{
    const auto module = LoadSPIRVDisassembly(R"(
OpCapability BFloat16TypeKHR
%1 = OpTypeFloat 16 BFloat16KHR
)");

    ASSERT_NE(module, nullptr);
    const auto [begin, end] = module->GetInstructionsOfType(spv::Op::OpTypeFloat);
    ASSERT_NE(begin, end);

    EXPECT_EQ(begin->m_Operands.size(), 3);
    EXPECT_EQ(begin->m_Operands[1].m_LiteralWord, 16);
    EXPECT_EQ(begin->m_Operands[2].m_LiteralWord, static_cast<uint32_t>(spv::FPEncoding::FPEncodingBFloat16KHR));
}

TEST(TESTUTILS, LoadSpirvDisassemblyParsesFP8Encoding)
{
    struct FP8EncodingCase
    {
        const char* token;
        spv::FPEncoding fpEncoding;
    };

    for (const auto& type : {FP8EncodingCase{"Float8E4M3EXT", spv::FPEncoding::FPEncodingFloat8E4M3EXT},
                             FP8EncodingCase{"Float8E5M2EXT", spv::FPEncoding::FPEncodingFloat8E5M2EXT}})
    {
        const auto assembly = std::string{R"(
OpCapability Float8EXT
OpExtension "SPV_EXT_float8"
%1 = OpTypeFloat 8 )"} + type.token + "\n";
        const auto module = LoadSPIRVDisassembly(assembly);

        ASSERT_NE(module, nullptr);
        const auto [begin, end] = module->GetInstructionsOfType(spv::Op::OpTypeFloat);
        ASSERT_NE(begin, end);

        EXPECT_EQ(begin->m_Operands.size(), 3);
        EXPECT_EQ(begin->m_Operands[1].m_LiteralWord, 8);
        EXPECT_EQ(begin->m_Operands[2].m_LiteralWord, static_cast<uint32_t>(type.fpEncoding));
    }
}

TEST(TESTUTILS, Idempotence)
{
    const auto reference = LoadSPIRVDisassembly(spirvmodels::SimpleMaxpool2d);
    auto module = LoadSPIRVDisassembly(spirvmodels::SimpleMaxpool2d);

    for (int i = 0; i < 10; i++)
    {
        const auto binary = WriteToBinary(module);
        const auto modelDisassembly = DisassembleSPIRV(binary, true);
        module = LoadSPIRVDisassembly(modelDisassembly);
        const auto diff = CompareModules(module, reference);
        EXPECT_TRUE(diff.empty());
    }
}

TEST(TESTUTILS, RoundTripDisassemblyWithOpName)
{
    const auto reference = LoadSPIRVDisassembly(spirvmodels::SimpleMaxpool2d);
    ASSERT_NE(reference, nullptr);

    const auto disassembly = DisassembleSPIRV(WriteToBinary(reference), true);
    ASSERT_FALSE(disassembly.empty());

    std::istringstream input(disassembly);
    std::ostringstream withName;
    std::string line;
    std::string firstResultId;

    while (std::getline(input, line))
    {
        const auto firstNonSpace = line.find_first_not_of(' ');
        if (firstResultId.empty() && firstNonSpace != std::string::npos && line[firstNonSpace] == '%')
        {
            const auto space = line.find(' ', firstNonSpace);
            firstResultId = line.substr(firstNonSpace, space - firstNonSpace);
        }

        withName << line << '\n';
        if (line.find("OpMemoryModel") != std::string::npos)
        {
            ASSERT_FALSE(firstResultId.empty());
            withName << "OpName " << firstResultId << " \"round_trip_name\"\n";
        }
    }

    const auto namedModule = LoadSPIRVDisassembly(withName.str());
    ASSERT_NE(namedModule, nullptr);

    const auto roundTripped = DisassembleSPIRV(WriteToBinary(namedModule), true);
    EXPECT_FALSE(roundTripped.empty());
    EXPECT_NE(roundTripped.find("OpName"), std::string::npos);
    EXPECT_NE(roundTripped.find("\"round_trip_name\""), std::string::npos);
}

} // namespace testutils
