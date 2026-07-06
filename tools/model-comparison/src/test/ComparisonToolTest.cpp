//
// Copyright © 2026 Arm Ltd and Contributors. All rights reserved.
// SPDX-License-Identifier: Apache-2.0
//

#include "ComparisonTool.hpp"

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
        fs::remove(path, ec);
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

TEST(ComparisonToolTest, RejectsMissingInputFile)
{
    std::vector<std::string> args{"model-comparison", "definitely_missing_module.spv"};

    testing::internal::CaptureStderr();
    const int result = tfsc::SPIRVComparison::RunComparisonTool(static_cast<int>(args.size()), ToArgv(args));
    const std::string stderrOutput = testing::internal::GetCapturedStderr();

    EXPECT_EQ(result, EXIT_FAILURE);
    EXPECT_NE(stderrOutput.find("failed to parse file"), std::string::npos);
}

TEST(ComparisonToolTest, RejectsMalformedVgfInputFile)
{
    const ScopedPath vgfPath{fs::temp_directory_path() / "tfsc_model_comparison_cli_malformed.vgf"};
    std::ofstream file(vgfPath.path, std::ios::binary | std::ios::trunc);
    ASSERT_TRUE(file.is_open());
    file << std::string(128, '\0');
    file.close();

    std::vector<std::string> args{"model-comparison", vgfPath.path.string()};

    testing::internal::CaptureStderr();
    const int result = tfsc::SPIRVComparison::RunComparisonTool(static_cast<int>(args.size()), ToArgv(args));
    const std::string stderrOutput = testing::internal::GetCapturedStderr();

    EXPECT_EQ(result, EXIT_FAILURE);
    EXPECT_NE(stderrOutput.find("failed to parse file"), std::string::npos);
}

TEST(ComparisonToolTest, DisassemblesSingleInputFile)
{
    const ScopedPath spvasmPath{fs::temp_directory_path() / "tfsc_model_comparison_cli.spvasm"};
    std::ofstream file(spvasmPath.path);
    ASSERT_TRUE(file.is_open());
    file << spirvmodels::SimpleMaxpool2d;
    file.close();

    std::vector<std::string> args{"model-comparison", spvasmPath.path.string()};

    testing::internal::CaptureStdout();
    const int result = tfsc::SPIRVComparison::RunComparisonTool(static_cast<int>(args.size()), ToArgv(args));
    const std::string stdoutOutput = testing::internal::GetCapturedStdout();

    EXPECT_EQ(result, EXIT_SUCCESS);
    EXPECT_FALSE(stdoutOutput.empty());
}

TEST(ComparisonToolTest, ComparesTwoEqualFiles)
{
    const ScopedPath spvasmPath{fs::temp_directory_path() / "tfsc_model_comparison_cli_equal.spvasm"};
    std::ofstream file(spvasmPath.path);
    ASSERT_TRUE(file.is_open());
    file << spirvmodels::SimpleMaxpool2d;
    file.close();

    std::vector<std::string> args{"model-comparison", spvasmPath.path.string(), spvasmPath.path.string(), "--short"};

    testing::internal::CaptureStdout();
    const int result = tfsc::SPIRVComparison::RunComparisonTool(static_cast<int>(args.size()), ToArgv(args));
    const std::string stdoutOutput = testing::internal::GetCapturedStdout();

    EXPECT_EQ(result, EXIT_SUCCESS);
    EXPECT_EQ(stdoutOutput, "\n");
}

} // namespace
