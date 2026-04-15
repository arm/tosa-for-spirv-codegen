//
// Copyright © 2026 Arm Ltd and Contributors. All rights reserved.
// SPDX-License-Identifier: Apache-2.0
//

#include <RegenTool.hpp>

#include <gtest/gtest.h>
#include <spirvmodels/MaxPool.hpp>

#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace
{

namespace fs = std::filesystem;

struct ScopedPath
{
    explicit ScopedPath(fs::path path)
        : path(std::move(path))
    {
    }

    ~ScopedPath()
    {
        std::error_code ec;
        fs::remove_all(path, ec);
    }

    fs::path path;
};

char** ToArgv(std::vector<std::string>& args)
{
    static std::vector<char*> argv;
    argv.clear();
    argv.reserve(args.size());
    for (auto& arg : args)
    {
        argv.push_back(arg.data());
    }
    return argv.data();
}

fs::path WriteSpvasmFile(const std::string& filename)
{
    const fs::path path = fs::temp_directory_path() / filename;
    std::ofstream file(path);
    file << spirvmodels::SimpleMaxpool2d;
    file.close();
    return path;
}

TEST(RegenToolTest, PrintsUsageWhenArgumentsMissing)
{
    std::vector<std::string> args{"tosa-regen"};

    testing::internal::CaptureStdout();
    const int result = tfsc::regen::RunTosaRegen(static_cast<int>(args.size()), ToArgv(args));
    const std::string stdoutOutput = testing::internal::GetCapturedStdout();

    EXPECT_EQ(result, 1);
    EXPECT_NE(stdoutOutput.find("tosa-regen usage"), std::string::npos);
}

TEST(RegenToolTest, ThrowsWhenInputFileCannotBeOpened)
{
    std::vector<std::string> args{"tosa-regen", "definitely_missing_model.spvasm", "ops"};
    EXPECT_THROW(tfsc::regen::RunTosaRegen(static_cast<int>(args.size()), ToArgv(args)), std::runtime_error);
}

TEST(RegenToolTest, OpsModePrintsOperatorDeclarations)
{
    const ScopedPath inputPath{WriteSpvasmFile("tfsc_regen_ops.spvasm")};
    std::vector<std::string> args{"tosa-regen", inputPath.path.string(), "ops", "--unique"};

    testing::internal::CaptureStdout();
    const int result = tfsc::regen::RunTosaRegen(static_cast<int>(args.size()), ToArgv(args));
    const std::string stdoutOutput = testing::internal::GetCapturedStdout();

    EXPECT_EQ(result, 0);
    EXPECT_NE(stdoutOutput.find("MaxPool2d"), std::string::npos);
}

TEST(RegenToolTest, TestsModeWritesOperatorTestFile)
{
    const ScopedPath inputPath{WriteSpvasmFile("tfsc_regen_tests.spvasm")};
    const ScopedPath outputDir{fs::temp_directory_path() / "tfsc_regen_tests_output"};
    ASSERT_TRUE(fs::create_directories(outputDir.path));

    std::vector<std::string> args{
        "tosa-regen",
        inputPath.path.string(),
        "tests",
        "--dir",
        outputDir.path.string(),
        "--overwrite",
    };

    const int result = tfsc::regen::RunTosaRegen(static_cast<int>(args.size()), ToArgv(args));
    const fs::path generatedFile = outputDir.path / "MaxPool2dOperatorTest.cpp";

    EXPECT_EQ(result, 0);
    EXPECT_TRUE(fs::exists(generatedFile));

    std::ifstream file(generatedFile);
    ASSERT_TRUE(file.is_open());
    const std::string content((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    EXPECT_NE(content.find("TEST(TOSA_FOR_SPIRV_CODEGEN_OPERATOR"), std::string::npos);
}

TEST(RegenToolTest, DelegateModesValidateRequiredOptions)
{
    const ScopedPath inputPath{WriteSpvasmFile("tfsc_regen_delegate.spvasm")};

    std::vector<std::string> delegateTestsArgs{"tosa-regen", inputPath.path.string(), "delegate-tests"};
    testing::internal::CaptureStderr();
    const int delegateTestsResult =
        tfsc::regen::RunTosaRegen(static_cast<int>(delegateTestsArgs.size()), ToArgv(delegateTestsArgs));
    const std::string delegateTestsStderr = testing::internal::GetCapturedStderr();
    EXPECT_EQ(delegateTestsResult, 1);
    EXPECT_NE(delegateTestsStderr.find("--model-builder"), std::string::npos);

    std::vector<std::string> delegateModuleArgs{
        "tosa-regen",
        inputPath.path.string(),
        "delegate-module-test",
        "--model-builder",
        "BuildModel()",
    };
    testing::internal::CaptureStderr();
    const int delegateModuleResult =
        tfsc::regen::RunTosaRegen(static_cast<int>(delegateModuleArgs.size()), ToArgv(delegateModuleArgs));
    const std::string delegateModuleStderr = testing::internal::GetCapturedStderr();
    EXPECT_EQ(delegateModuleResult, 1);
    EXPECT_NE(delegateModuleStderr.find("--variant-name"), std::string::npos);

    std::vector<std::string> delegateGraphArgs{
        "tosa-regen",
        inputPath.path.string(),
        "delegate-graph-test",
        "--model-builder",
        "BuildModel()",
    };
    testing::internal::CaptureStderr();
    const int delegateGraphResult =
        tfsc::regen::RunTosaRegen(static_cast<int>(delegateGraphArgs.size()), ToArgv(delegateGraphArgs));
    const std::string delegateGraphStderr = testing::internal::GetCapturedStderr();
    EXPECT_EQ(delegateGraphResult, 1);
    EXPECT_NE(delegateGraphStderr.find("--variant-name"), std::string::npos);
}

TEST(RegenToolTest, TosaModeWritesFlatbufferFile)
{
    const ScopedPath inputPath{WriteSpvasmFile("tfsc_regen_tosa.spvasm")};
    const ScopedPath outputPath{fs::temp_directory_path() / "tfsc_regen_output.tosa"};

    std::vector<std::string> args{
        "tosa-regen",
        inputPath.path.string(),
        "tosa",
        "--output",
        outputPath.path.string(),
    };

    const int result = tfsc::regen::RunTosaRegen(static_cast<int>(args.size()), ToArgv(args));

    EXPECT_EQ(result, 0);
    EXPECT_TRUE(fs::exists(outputPath.path));
    EXPECT_GT(fs::file_size(outputPath.path), 0U);
}

TEST(RegenToolTest, DelegateTestsModeWritesNxdelegateOperatorTest)
{
    const ScopedPath inputPath{WriteSpvasmFile("tfsc_regen_delegate_tests.spvasm")};
    const ScopedPath outputDir{fs::temp_directory_path() / "tfsc_regen_delegate_tests_output"};
    ASSERT_TRUE(fs::create_directories(outputDir.path));

    std::vector<std::string> args{"tosa-regen",
                                  inputPath.path.string(),
                                  "delegate-tests",
                                  "--dir",
                                  outputDir.path.string(),
                                  "--overwrite",
                                  "--model-builder",
                                  "BuildModel()",
                                  "--variant-name",
                                  "ValidPadding_DM1"};

    const int result = tfsc::regen::RunTosaRegen(static_cast<int>(args.size()), ToArgv(args));
    const fs::path generatedFile = outputDir.path / "MaxPool2dOperatorTest.cpp";

    EXPECT_EQ(result, 0);
    EXPECT_TRUE(fs::exists(generatedFile));

    std::ifstream file(generatedFile);
    ASSERT_TRUE(file.is_open());
    const std::string content((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    EXPECT_NE(content.find("TEST(NXDelegate_SpirvMapping, MaxPool2dOperatorTest0_ValidPadding_DM1)"),
              std::string::npos);
    EXPECT_NE(content.find("SpirvMappingFixture fixture(BuildModel())"), std::string::npos);
}

TEST(RegenToolTest, DelegateModuleModeWritesModuleComparisonTest)
{
    const ScopedPath inputPath{WriteSpvasmFile("tfsc_regen_delegate_module.spvasm")};
    const ScopedPath outputDir{fs::temp_directory_path() / "tfsc_regen_delegate_module_output"};
    ASSERT_TRUE(fs::create_directories(outputDir.path));

    std::vector<std::string> args{"tosa-regen",
                                  inputPath.path.string(),
                                  "delegate-module-test",
                                  "--dir",
                                  outputDir.path.string(),
                                  "--overwrite",
                                  "--model-builder",
                                  "BuildModel()",
                                  "--variant-name",
                                  "MaxPool2d_Model1"};

    const int result = tfsc::regen::RunTosaRegen(static_cast<int>(args.size()), ToArgv(args));
    const fs::path generatedFile = outputDir.path / "MaxPool2dOperatorTest.cpp";

    EXPECT_EQ(result, 0);
    EXPECT_TRUE(fs::exists(generatedFile));

    std::ifstream file(generatedFile);
    ASSERT_TRUE(file.is_open());
    const std::string content((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    EXPECT_NE(content.find("TEST(NXDelegate_SpirvMapping, MaxPool2dOperatorTest0_MaxPool2d_Model1)"),
              std::string::npos);
    EXPECT_NE(content.find("CompareModules(fixture.GetModule(), kGoldenSpvasm)"), std::string::npos);
}

TEST(RegenToolTest, DelegateGraphModeWritesGraphComparisonTest)
{
    const ScopedPath inputPath{WriteSpvasmFile("tfsc_regen_delegate_graph.spvasm")};
    const ScopedPath outputDir{fs::temp_directory_path() / "tfsc_regen_delegate_graph_output"};
    ASSERT_TRUE(fs::create_directories(outputDir.path));

    std::vector<std::string> args{"tosa-regen",
                                  inputPath.path.string(),
                                  "delegate-graph-test",
                                  "--dir",
                                  outputDir.path.string(),
                                  "--overwrite",
                                  "--model-builder",
                                  "BuildModel()",
                                  "--variant-name",
                                  "MaxPool2d_Model1"};

    const int result = tfsc::regen::RunTosaRegen(static_cast<int>(args.size()), ToArgv(args));
    const fs::path generatedFile = outputDir.path / "MaxPool2dOperatorTest.cpp";

    EXPECT_EQ(result, 0);
    EXPECT_TRUE(fs::exists(generatedFile));

    std::ifstream file(generatedFile);
    ASSERT_TRUE(file.is_open());
    const std::string content((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    EXPECT_NE(content.find("TEST(NXDelegate_SpirvMapping, MaxPool2dOperatorTest0_Model1)"), std::string::npos);
    EXPECT_NE(content.find("Graph graph{module, \"main\"};"), std::string::npos);
    EXPECT_NE(content.find("CompareModules(fixture.GetModule(), module)"), std::string::npos);
}

TEST(RegenToolTest, UnsupportedModeReturnsFailure)
{
    const ScopedPath inputPath{WriteSpvasmFile("tfsc_regen_unsupported.spvasm")};
    std::vector<std::string> args{"tosa-regen", inputPath.path.string(), "unsupported-mode"};

    testing::internal::CaptureStdout();
    const int result = tfsc::regen::RunTosaRegen(static_cast<int>(args.size()), ToArgv(args));
    const std::string stdoutOutput = testing::internal::GetCapturedStdout();

    EXPECT_EQ(result, 1);
    EXPECT_NE(stdoutOutput.find("unsupported operation"), std::string::npos);
}

} // namespace
