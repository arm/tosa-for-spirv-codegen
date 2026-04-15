//
// Copyright © 2025-2026 Arm Ltd and Contributors. All rights reserved.
// SPDX-License-Identifier: Apache-2.0
//

#include <cstdio>
#include <cstring>
#include <fstream>
#include <map>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>

#include <AssemblyUtils.hpp>
#include <EnumMaps.hpp>
#include <Graph.hpp>
#include <Module.hpp>
#include <ModuleComparator.hpp>
#include <OperatorDefinitions.hpp>
#include <OperatorEnum.hpp>
#include <RegenTool.hpp>
#include <StringUtils.hpp>
#include <TosaForSpirvCodegen.hpp>
#include <TosaOperator.hpp>
#include <TosaRegen.hpp>

#include <tosa_serialization_handler.h>

namespace tfsc::regen
{

void Usage()
{
    std::puts("tosa-regen usage:");
    std::puts("./tosa-regen <spirv disassembly file> <ops|tests|delegate-tests|tosa> [options...]");
    std::puts(" ops ..... generate C/C++ strings for present TOSA Operators");
    std::puts("   options:");
    std::puts("   --unique: only show operators with unique opcodes");
    std::puts(" tests ... generate C/C++ source files containing Operator Tests");
    std::puts("   options:");
    std::puts("   --dir <output test files directory>");
    std::puts("   --overwrite: overwrite tests rather than appending to existing files if found");
    std::puts("   --unique: only add a single test case for each opcode");
    std::puts(" delegate-tests ... generate C/C++ source files that validate NXDelegate output");
    std::puts("   Uses SpirvMappingFixture instead of building a reference module.");
    std::puts("   Requires --model-builder <expr> naming the flatbuffer builder call.");
    std::puts("   options:");
    std::puts("   --dir <output test files directory>");
    std::puts("   --overwrite: overwrite tests rather than appending to existing files if found");
    std::puts("   --unique: only add a single test case for each opcode");
    std::puts("   --model-builder <expr>  C++ expression that returns std::vector<char>");
    std::puts("   --variant-name <name>   suffix appended to test name (e.g. ValidPadding_DM1)");
    std::puts(" delegate-module-test ... generate a single test that validates the full NXDelegate");
    std::puts("   SPIR-V module against a golden .spvasm file using CompareModules.");
    std::puts("   One test per TFLite stub; validates the complete TOSA subgraph (including Rescales).");
    std::puts("   Requires --model-builder <expr> and --variant-name <name>.");
    std::puts("   options:");
    std::puts("   --dir <output test files directory>");
    std::puts("   --overwrite: overwrite the output file rather than appending");
    std::puts("   --model-builder <expr>  C++ expression that returns std::vector<char>");
    std::puts("   --variant-name <name>   used as test name suffix and to derive the op name / filename");
    std::puts(" delegate-graph-test ... generate a single test that builds the full TOSA");
    std::puts("   subgraph via the tfsc::tosa Graph API and validates NXDelegate output.");
    std::puts("   One test per TFLite stub; validates the complete TOSA subgraph (including Rescales).");
    std::puts("   Requires --model-builder <expr> and --variant-name <name>.");
    std::puts("   options:");
    std::puts("   --dir <output test files directory>");
    std::puts("   --overwrite: overwrite the output file rather than appending");
    std::puts("   --model-builder <expr>  C++ expression that returns std::vector<char>");
    std::puts("   --variant-name <name>   used as test name suffix and to derive the op name / filename");
    std::puts(" tosa .... generate TOSA Flatbuffer file (.tosa format) from disassembly");
    std::puts("   options:");
    std::puts("   --output <output file name>");
}

std::shared_ptr<spirv::Module> LoadSpirvFile(const std::ifstream& spirvFile)
{
    std::string spirvDisassembly;
    try
    {
        std::ostringstream spirvBuffer;
        spirvBuffer << spirvFile.rdbuf();
        spirvDisassembly = spirvBuffer.str();
    }
    catch (std::exception& e)
    {
        std::string errText = "Error loading file data: ";
        errText += e.what();
        throw std::runtime_error{errText};
    }

    try
    {
        return testutils::LoadSPIRVDisassembly(spirvDisassembly);
    }
    catch (std::invalid_argument& e)
    {
        std::string errText = "Error processing loaded SPIR-V data: ";
        errText += e.what();
        throw std::runtime_error{errText};
    }
}

int Ops(const int argc, char** argv, const std::ifstream& spirvFile)
{
    tosaregen::OperatorComparator opComparator = tosaregen::defaultOpComparator;

    for (size_t argIdx = 3; argIdx < static_cast<size_t>(argc); ++argIdx)
    {
        if (std::strcmp(argv[argIdx], "--unique") == 0)
        {
            opComparator = [](const tosaregen::TosaOperator& lhs, const tosaregen::TosaOperator& rhs) -> bool {
                return lhs.op < rhs.op;
            };
        }
    }

    const auto& module = LoadSpirvFile(spirvFile);
    const std::vector<std::string> ops = tosaregen::Spirv2tosa(module, opComparator);

    std::puts("------");
    for (const auto& opString : ops)
    {
        std::puts(opString.c_str());
        std::puts("------");
    }

    return 0;
}

void Tosa(const int argc, char** argv, const std::ifstream& spirvFile)
{
    std::string outputFile = "output.tosa";
    for (size_t argIdx = 3; argIdx < static_cast<size_t>(argc); ++argIdx)
    {
        if (std::strcmp(argv[argIdx], "--output") == 0)
        {
            if (++argIdx < static_cast<size_t>(argc))
            {
                outputFile = argv[argIdx];
            }
        }
    }

    const auto& module = LoadSpirvFile(spirvFile);
    auto handler = tosaregen::GetTosaSerializationHandler(module);
    handler->SaveFileTosaFlatbuffer(outputFile.c_str());
}

std::string GetTestDefinition(const tosaregen::TosaOperator op,
                              const std::string& operatorDefinition,
                              const std::string& testHash,
                              const std::string& testName)
{
    std::string testDefinition =
        "// TEST HASH " + testHash + "\nTEST(TOSA_FOR_SPIRV_CODEGEN_OPERATOR, " + testName + ")\n{\n";
    testDefinition += "// Operator Definition, separated for reuse in the test fixture\n" + operatorDefinition + "\n\n";

    testDefinition += "// Adding operator using Graph API\n"
                      "std::shared_ptr<tfsc::spirv::Module> module = "
                      "tfsc::CreateModule(tfsc::TOSAVersion::v1_0);\n"
                      "Graph graph{module};\n\n";
    testDefinition += tosaregen::OperatorToGraphDefinition(op, "graph", "inputs", "outputs", "attributes");

    testDefinition += "\n\n// Validating generated SPIR-V Module\n"
                      "testutils::CheckModule(module, op, inputs, outputs, attributes);\n}\n\n";
    return testDefinition;
}

// Variant for NXDelegate: instead of building a module via the Graph API,
// runs the given TFLite flatbuffer through SpirvMappingFixture and validates
// the NXDelegate-compiled module contains the expected operator.
std::string GetDelegateTestDefinition(const tosaregen::TosaOperator /*op*/,
                                      const std::string& operatorDefinition,
                                      const std::string& testHash,
                                      const std::string& testName,
                                      const std::string& modelBuilderExpr)
{
    std::string def = "// TEST HASH " + testHash +
                      "\n"
                      "TEST(NXDelegate_SpirvMapping, " +
                      testName + ")\n{\n";
    def +=
        "// Operator Definition — ground truth extracted from NXDelegate SPIR-V output\n" + operatorDefinition + "\n\n";
    def += "// Run flatbuffer through NXDelegate and validate the compiled module\n"
           "nxdelegate::test::SpirvMappingFixture fixture(" +
           modelBuilderExpr +
           ");\n"
           "ASSERT_TRUE(fixture.IsValid()) << fixture.GetError();\n\n"
           "// Validating NXDelegate SPIR-V Module\n"
           "testutils::CheckModule(fixture.GetModule(), op, inputs, outputs, attributes);\n}\n\n";
    return def;
}

int Tests(const int argc, char** argv, const std::ifstream& spirvFile, std::string testFileHeader)
{
    std::string outputDir = ".";
    bool overwrite = false;
    tosaregen::OperatorComparator opComparator = tosaregen::defaultOpComparator;

    for (size_t argIdx = 3; argIdx < static_cast<size_t>(argc); ++argIdx)
    {
        if (strcmp(argv[argIdx], "--overwrite") == 0)
        {
            overwrite = true;
        }
        else if (strcmp(argv[argIdx], "--dir") == 0)
        {
            if (++argIdx < static_cast<size_t>(argc))
            {
                outputDir = argv[argIdx];
            }
        }
        else if (strcmp(argv[argIdx], "--unique") == 0)
        {
            opComparator = [](const tosaregen::TosaOperator& lhs, const tosaregen::TosaOperator& rhs) -> bool {
                return lhs.op < rhs.op;
            };
        }
    }

    const auto& module = LoadSpirvFile(spirvFile);
    const std::vector<tosaregen::TosaOperator> ops = tosaregen::Spirv2operators(module, opComparator);

    std::map<tosa::OperatorEnum, std::pair<std::fstream, uint32_t>> opFiles;
    for (const auto& op : ops)
    {
        // If file for current operator tests not open yet, open it
        if (opFiles.count(op.op) == 0)
        {
            std::string testFileName = outputDir + "/" + tosa::GetOperatorName(op.op) + "OperatorTest.cpp";
            auto& file = opFiles[op.op].first;
            uint32_t& lastTestId = opFiles[op.op].second;
            lastTestId = 0;
            // If test file for current operator not open yet, open it
            if (overwrite)
            {
                file.open(testFileName, std::ios::in | std::ios::out | std::ios::trunc);
            }
            else
            {
                file.open(testFileName, std::ios::in | std::ios::out | std::ios::app);
                file.seekg(0, std::ios::end);
            }
            // Check that file opened successfully
            if (!file.is_open())
            {
                std::string errText = "Error: Couldn't open file '" + testFileName + "' to generate test case";
                throw std::runtime_error{errText};
            }
            // Finding last test ID if file not empty
            if (file.tellp() != 0)
            {
                file.seekg(0);
                std::string line;
                while (std::getline(file, line))
                {
                    size_t pos = line.find("OperatorTest");
                    if (pos != std::string::npos)
                    {
                        std::string number = line.substr(pos);
                        std::sscanf(number.c_str(), "OperatorTest%d)", &lastTestId);
                    }
                }
                ++lastTestId;
                file.clear();
                file.seekg(0, std::ios::end);
            }
        }
        auto& file = opFiles[op.op].first;
        uint32_t& lastTestId = opFiles[op.op].second;
        // If file for current operator tests empty, insert the preset top
        if (file.tellp() == 0)
        {
            file << testFileHeader;
        }
        // Append test case for the current operator
        const std::string opDefinition = tosaregen::OperatorToString(op);
        const std::string testHash = std::to_string(std::hash<std::string>{}(opDefinition));
        const std::string testName = tosa::GetOperatorName(op.op) + "OperatorTest" + std::to_string(lastTestId);

        const std::streampos oldPos = file.tellp();
        file.seekg(0);
        std::stringstream fileBuffer;
        fileBuffer << file.rdbuf();
        if (fileBuffer.str().find(testHash) == std::string::npos)
        {
            file.clear();
            file.seekg(oldPos);
            file << GetTestDefinition(op, opDefinition, testHash, testName);
            ++lastTestId;
        }
    }
    return 0;
}

// Parallel to Tests() but generates NXDelegate-validating tests.
// Extra args:
//   --model-builder <expr>  : C++ expression that produces the std::vector<char> flatbuffer
//   --variant-name <name>   : optional suffix appended to every test name (e.g. "ValidPadding_DM1")
int DelegateTests(const int argc, char** argv, const std::ifstream& spirvFile, std::string testFileHeader)
{
    std::string outputDir = ".";
    bool overwrite = false;
    tosaregen::OperatorComparator opComparator = tosaregen::defaultOpComparator;
    std::string modelBuilderExpr;
    std::string variantName;

    for (size_t argIdx = 3; argIdx < static_cast<size_t>(argc); ++argIdx)
    {
        if (strcmp(argv[argIdx], "--overwrite") == 0)
        {
            overwrite = true;
        }
        else if (strcmp(argv[argIdx], "--dir") == 0)
        {
            if (++argIdx < static_cast<size_t>(argc))
            {
                outputDir = argv[argIdx];
            }
        }
        else if (strcmp(argv[argIdx], "--unique") == 0)
        {
            opComparator = [](const tosaregen::TosaOperator& lhs, const tosaregen::TosaOperator& rhs) -> bool {
                return lhs.op < rhs.op;
            };
        }
        else if (strcmp(argv[argIdx], "--model-builder") == 0)
        {
            if (++argIdx < static_cast<size_t>(argc))
            {
                modelBuilderExpr = argv[argIdx];
            }
        }
        else if (strcmp(argv[argIdx], "--variant-name") == 0)
        {
            if (++argIdx < static_cast<size_t>(argc))
            {
                variantName = argv[argIdx];
            }
        }
    }

    if (modelBuilderExpr.empty())
    {
        std::fprintf(stderr, "Error: delegate-tests mode requires --model-builder <expr>\n");
        return 1;
    }

    const auto& module = LoadSpirvFile(spirvFile);
    const std::vector<tosaregen::TosaOperator> ops = tosaregen::Spirv2operators(module, opComparator);

    std::map<tosa::OperatorEnum, std::pair<std::fstream, uint32_t>> opFiles;
    for (const auto& op : ops)
    {
        // If file for current operator tests not open yet, open it
        if (opFiles.count(op.op) == 0)
        {
            std::string testFileName = outputDir + "/" + tosa::GetOperatorName(op.op) + "OperatorTest.cpp";
            auto& file = opFiles[op.op].first;
            uint32_t& lastTestId = opFiles[op.op].second;
            lastTestId = 0;
            if (overwrite)
            {
                file.open(testFileName, std::ios::in | std::ios::out | std::ios::trunc);
            }
            else
            {
                file.open(testFileName, std::ios::in | std::ios::out | std::ios::app);
                file.seekg(0, std::ios::end);
            }
            if (!file.is_open())
            {
                std::string errText = "Error: Couldn't open file '" + testFileName + "' to generate test case";
                throw std::runtime_error{errText};
            }
            // Find last test ID if file not empty
            if (file.tellp() != 0)
            {
                file.seekg(0);
                std::string line;
                while (std::getline(file, line))
                {
                    size_t pos = line.find("OperatorTest");
                    if (pos != std::string::npos)
                    {
                        std::string number = line.substr(pos);
                        std::sscanf(number.c_str(), "OperatorTest%d)", &lastTestId);
                    }
                }
                ++lastTestId;
                file.clear();
                file.seekg(0, std::ios::end);
            }
        }
        auto& file = opFiles[op.op].first;
        uint32_t& lastTestId = opFiles[op.op].second;

        // If file for current operator tests empty, insert the preset header
        if (file.tellp() == 0)
        {
            file << testFileHeader;
        }

        // Build test name: <Operator>OperatorTest<id>[_<variant>]
        const std::string opDefinition = tosaregen::OperatorToString(op);
        const std::string testHash = std::to_string(std::hash<std::string>{}(opDefinition));
        std::string testName = tosa::GetOperatorName(op.op) + "OperatorTest" + std::to_string(lastTestId);
        if (!variantName.empty())
        {
            testName += "_" + variantName;
        }

        const std::streampos oldPos = file.tellp();
        file.seekg(0);
        std::stringstream fileBuffer;
        fileBuffer << file.rdbuf();
        if (fileBuffer.str().find(testHash) == std::string::npos)
        {
            file.clear();
            file.seekg(oldPos);
            file << GetDelegateTestDefinition(op, opDefinition, testHash, testName, modelBuilderExpr);
            ++lastTestId;
        }
    }
    return 0;
}

// Generates a single test that embeds the golden .spvasm as a raw string literal and uses
// CompareModules to validate the NXDelegate output against it.
// One test per .spvasm file (i.e. one test per TFLite stub).
std::string GetDelegateModuleTestDefinition(const std::string& spvasmContent,
                                            const std::string& testHash,
                                            const std::string& testName,
                                            const std::string& modelBuilderExpr)
{
    std::string def = "// TEST HASH " + testHash +
                      "\n"
                      "TEST(NXDelegate_SpirvMapping, " +
                      testName + ")\n{\n";
    def += "    static const char* kGoldenSpvasm = R\"spv(\n";
    def += spvasmContent;
    def += ")spv\";\n\n";
    def += "    nxdelegate::test::SpirvMappingFixture fixture(" + modelBuilderExpr +
           ");\n"
           "    ASSERT_TRUE(fixture.IsValid()) << fixture.GetError();\n\n"
           "    const auto diff = testutils::CompareModules(fixture.GetModule(), kGoldenSpvasm);\n"
           "    EXPECT_TRUE(diff.empty()) << diff;\n"
           "}\n\n";
    return def;
}

// Reads a .spvasm golden file and writes a single module-comparison test.
// Extra args:
//   --model-builder <expr>  : C++ expression that produces std::vector<char>
//   --variant-name <name>   : suffix used in the test name and to derive the output filename
//                             (the part before the first '_' or digit is used as the operator name)
int DelegateModuleTest(const int argc, char** argv, const std::ifstream& spirvFile, std::string testFileHeader)
{
    std::string outputDir = ".";
    bool overwrite = false;
    std::string modelBuilderExpr;
    std::string variantName;
    std::string opNameOverride; // --op-name overrides the auto-derived prefix

    for (size_t argIdx = 3; argIdx < static_cast<size_t>(argc); ++argIdx)
    {
        if (strcmp(argv[argIdx], "--overwrite") == 0)
        {
            overwrite = true;
        }
        else if (strcmp(argv[argIdx], "--dir") == 0)
        {
            if (++argIdx < static_cast<size_t>(argc))
                outputDir = argv[argIdx];
        }
        else if (strcmp(argv[argIdx], "--model-builder") == 0)
        {
            if (++argIdx < static_cast<size_t>(argc))
                modelBuilderExpr = argv[argIdx];
        }
        else if (strcmp(argv[argIdx], "--variant-name") == 0)
        {
            if (++argIdx < static_cast<size_t>(argc))
                variantName = argv[argIdx];
        }
        else if (strcmp(argv[argIdx], "--op-name") == 0)
        {
            if (++argIdx < static_cast<size_t>(argc))
                opNameOverride = argv[argIdx];
        }
    }

    if (modelBuilderExpr.empty())
    {
        std::fprintf(stderr, "Error: delegate-module-test mode requires --model-builder <expr>\n");
        return 1;
    }
    if (variantName.empty())
    {
        std::fprintf(stderr, "Error: delegate-module-test mode requires --variant-name <name>\n");
        return 1;
    }

    // Read the entire .spvasm file content
    std::ostringstream spvasmBuffer;
    spvasmBuffer << spirvFile.rdbuf();
    const std::string spvasmContent = spvasmBuffer.str();

    // Hash the spvasm content for deduplication / change detection
    const std::string testHash = std::to_string(std::hash<std::string>{}(spvasmContent));

    // Derive operator name: use --op-name if provided, otherwise take the
    // prefix up to the first '_' in variantName.
    // e.g. "DepthwiseConv2d_mobilenetv1_ssd_i8_op33" → "DepthwiseConv2d"
    std::string opName = variantName;
    if (!opNameOverride.empty())
    {
        opName = opNameOverride;
    }
    else
    {
        const size_t underscorePos = variantName.find('_');
        if (underscorePos != std::string::npos)
        {
            opName = variantName.substr(0, underscorePos);
        }
    }

    const std::string testFileName = outputDir + "/" + opName + "OperatorTest.cpp";
    // Test name: <opName>OperatorTest0_<variantName>
    // (variant name used verbatim so all variants of the same op are distinct)
    const std::string testName = opName + "OperatorTest0_" + variantName;

    // Check if this hash is already present (avoid regenerating identical tests)
    {
        std::ifstream existing(testFileName);
        if (existing.is_open())
        {
            std::ostringstream existingBuffer;
            existingBuffer << existing.rdbuf();
            if (existingBuffer.str().find(testHash) != std::string::npos)
            {
                return 0; // Already up to date
            }
        }
    }

    std::fstream file;
    if (overwrite)
    {
        file.open(testFileName, std::ios::out | std::ios::trunc);
    }
    else
    {
        file.open(testFileName, std::ios::out | std::ios::app);
    }

    if (!file.is_open())
    {
        std::fprintf(stderr, "Error: Couldn't open file '%s' to generate test case\n", testFileName.c_str());
        return 1;
    }

    file << testFileHeader;
    file << GetDelegateModuleTestDefinition(spvasmContent, testHash, testName, modelBuilderExpr);
    return 0;
}

// Generates the test body string for a delegate-graph-test.
// The test builds a full tfsc::tosa graph using the Graph API and validates
// the NXDelegate-compiled module against it using CompareModules.
std::string GetDelegateGraphTestDefinition(const std::string& graphCode,
                                           const std::string& testHash,
                                           const std::string& testName,
                                           const std::string& modelBuilderExpr)
{
    std::string def = "// TEST HASH " + testHash +
                      "\n"
                      "TEST(NXDelegate_SpirvMapping, " +
                      testName + ")\n{\n";
    def += "    auto module = tfsc::CreateModule(tfsc::TOSAVersion::v1_0);\n"
           "    Graph graph{module, \"main\"};\n\n";
    def += graphCode;
    def += "\n"
           "    nxdelegate::test::SpirvMappingFixture fixture(" +
           modelBuilderExpr +
           ");\n"
           "    ASSERT_TRUE(fixture.IsValid()) << fixture.GetError();\n\n"
           "    const auto diff = testutils::CompareModules(fixture.GetModule(), module);\n"
           "    EXPECT_TRUE(diff.empty()) << diff;\n"
           "}\n\n";
    return def;
}

// Reads a .spvasm file, builds a full graph using Spirv2graphOps / GraphToString,
// and writes a single graph-comparison test.
// Extra args (same as delegate-module-test):
//   --model-builder <expr>   C++ expression that returns std::vector<char>
//   --variant-name <name>    suffix used in test name / to derive output filename
int DelegateGraphTest(const int argc, char** argv, const std::ifstream& spirvFile, std::string testFileHeader)
{
    std::string outputDir = ".";
    bool overwrite = false;
    std::string modelBuilderExpr;
    std::string variantName;

    for (size_t argIdx = 3; argIdx < static_cast<size_t>(argc); ++argIdx)
    {
        if (strcmp(argv[argIdx], "--overwrite") == 0)
        {
            overwrite = true;
        }
        else if (strcmp(argv[argIdx], "--dir") == 0)
        {
            if (++argIdx < static_cast<size_t>(argc))
                outputDir = argv[argIdx];
        }
        else if (strcmp(argv[argIdx], "--model-builder") == 0)
        {
            if (++argIdx < static_cast<size_t>(argc))
                modelBuilderExpr = argv[argIdx];
        }
        else if (strcmp(argv[argIdx], "--variant-name") == 0)
        {
            if (++argIdx < static_cast<size_t>(argc))
                variantName = argv[argIdx];
        }
    }

    if (modelBuilderExpr.empty())
    {
        std::fprintf(stderr, "Error: delegate-graph-test mode requires --model-builder <expr>\n");
        return 1;
    }
    if (variantName.empty())
    {
        std::fprintf(stderr, "Error: delegate-graph-test mode requires --variant-name <name>\n");
        return 1;
    }

    const auto& module = LoadSpirvFile(spirvFile);
    const std::vector<tosaregen::TosaOperator> ops = tosaregen::Spirv2graphOps(module);
    const std::vector<uint32_t> graphOutputResIds = tosaregen::GetGraphOutputResIds(module);

    // Build the graph code block
    const std::string graphCode = tosaregen::GraphToString(ops, graphOutputResIds, "graph");

    // Hash the graph code for deduplication / change detection
    const std::string testHash = std::to_string(std::hash<std::string>{}(graphCode));

    // Derive operator name: prefix up to first '_' in variantName
    std::string opName = variantName;
    const size_t underscorePos = variantName.find('_');
    if (underscorePos != std::string::npos)
        opName = variantName.substr(0, underscorePos);

    const std::string testFileName = outputDir + "/" + opName + "OperatorTest.cpp";
    const std::string testSuffix =
        (underscorePos != std::string::npos) ? variantName.substr(underscorePos + 1) : variantName;
    const std::string testName = opName + "OperatorTest0_" + testSuffix;

    // Check if this hash is already present
    {
        std::ifstream existing(testFileName);
        if (existing.is_open())
        {
            std::ostringstream existingBuffer;
            existingBuffer << existing.rdbuf();
            if (existingBuffer.str().find(testHash) != std::string::npos)
                return 0; // Already up to date
        }
    }

    std::fstream file;
    if (overwrite)
        file.open(testFileName, std::ios::out | std::ios::trunc);
    else
        file.open(testFileName, std::ios::out | std::ios::app);

    if (!file.is_open())
    {
        std::fprintf(stderr, "Error: Couldn't open file '%s' to generate test case\n", testFileName.c_str());
        return 1;
    }

    file << testFileHeader;
    file << GetDelegateGraphTestDefinition(graphCode, testHash, testName, modelBuilderExpr);
    return 0;
}

} // namespace tfsc::regen

int tfsc::regen::RunTosaRegen(const int argc, char** argv)
{
    if (argc < 3)
    {
        tfsc::regen::Usage();
        return 1;
    }

    // Loading file
    std::ifstream spirvFile{argv[1]};
    if (!spirvFile)
    {
        std::string errText = "Error: could not open file: ";
        errText += argv[1];
        throw std::runtime_error{errText};
    }

    // Processing requested operation string
    int result = 1;
    if (strcmp(argv[2], "ops") == 0)
    {
        result = tfsc::regen::Ops(argc, argv, spirvFile);
    }
    else if (strcmp(argv[2], "tests") == 0)
    {
        /* REUSE-IgnoreStart */
        std::string fileHeader = "//\n"
                                 "// Copyright © 2025-2026 Arm Ltd and Contributors. All rights reserved.\n"
                                 "// SPDX-License-Identifier: Apache-2.0\n"
                                 "//\n\n"
                                 "// Generated automatically by tosa-regen for TOSA 1.0\n\n"
                                 "#include <OpTestUtils.hpp>\n"
                                 "#include <TosaForSpirvCodegen.hpp>\n\n"
                                 "#include <gtest/gtest.h>\n\n"
                                 "using namespace tfsc::tosa;\n"
                                 "using namespace testutils;\n"
                                 "\n";
        /* REUSE-IgnoreEnd */
        result = tfsc::regen::Tests(argc, argv, spirvFile, fileHeader);
    }
    else if (strcmp(argv[2], "delegate-tests") == 0)
    {
        /* REUSE-IgnoreStart */
        std::string fileHeader = "//\n"
                                 "// Copyright © 2025-2026 Arm Ltd and Contributors. All rights reserved.\n"
                                 "// SPDX-License-Identifier: Apache-2.0\n"
                                 "//\n\n"
                                 "// Generated automatically by tosa-regen for NXDelegate SPIR-V mapping validation\n\n"
                                 "#include <OpTestUtils.hpp>\n"
                                 "#include <TosaForSpirvCodegen.hpp>\n"
                                 "#include \"SpirvMappingFixture.hpp\"\n"
                                 "#include \"TfliteFileLoader.hpp\"\n\n"
                                 "#include <gtest/gtest.h>\n\n"
                                 "using namespace tfsc::tosa;\n"
                                 "using namespace testutils;\n"
                                 "using namespace nxdelegate::test;\n"
                                 "\n";
        /* REUSE-IgnoreEnd */
        result = tfsc::regen::DelegateTests(argc, argv, spirvFile, fileHeader);
    }
    else if (strcmp(argv[2], "delegate-module-test") == 0)
    {
        /* REUSE-IgnoreStart */
        std::string fileHeader = "//\n"
                                 "// Copyright © 2025-2026 Arm Ltd and Contributors. All rights reserved.\n"
                                 "// SPDX-License-Identifier: Apache-2.0\n"
                                 "//\n\n"
                                 "// Generated automatically by tosa-regen for NXDelegate SPIR-V module comparison\n\n"
                                 "#include <ModuleComparator.hpp>\n"
                                 "#include \"SpirvMappingFixture.hpp\"\n"
                                 "#include \"TfliteFileLoader.hpp\"\n\n"
                                 "#include <gtest/gtest.h>\n\n"
                                 "using namespace testutils;\n"
                                 "using namespace nxdelegate::test;\n"
                                 "\n";
        /* REUSE-IgnoreEnd */
        result = tfsc::regen::DelegateModuleTest(argc, argv, spirvFile, fileHeader);
    }
    else if (strcmp(argv[2], "delegate-graph-test") == 0)
    {
        /* REUSE-IgnoreStart */
        std::string fileHeader = "//\n"
                                 "// Copyright \u00a9 2025 Arm Ltd and Contributors. All rights reserved.\n"
                                 "// SPDX-License-Identifier: Apache-2.0\n"
                                 "//\n\n"
                                 "// Generated automatically by tosa-regen for NXDelegate SPIR-V graph comparison\n\n"
                                 "#include <Graph.hpp>\n"
                                 "#include <ModuleComparator.hpp>\n"
                                 "#include <TosaForSpirvCodegen.hpp>\n"
                                 "#include \"SpirvMappingFixture.hpp\"\n"
                                 "#include \"TfliteFileLoader.hpp\"\n\n"
                                 "#include <gtest/gtest.h>\n\n"
                                 "using namespace tfsc::tosa;\n"
                                 "using namespace testutils;\n"
                                 "using namespace nxdelegate::test;\n"
                                 "\n";
        /* REUSE-IgnoreEnd */
        result = tfsc::regen::DelegateGraphTest(argc, argv, spirvFile, fileHeader);
    }
    else if (strcmp(argv[2], "tosa") == 0)
    {
        tfsc::regen::Tosa(argc, argv, spirvFile);
        result = 0;
    }
    else
    {
        std::printf("Error: unsupported operation: %s\n", argv[2]);
    }

    return result;
}
