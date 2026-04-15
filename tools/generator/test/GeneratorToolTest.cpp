//
// Copyright © 2026 Arm Ltd and Contributors. All rights reserved.
// SPDX-License-Identifier: Apache-2.0
//

#include "GeneratorTool.hpp"

#include <gtest/gtest.h>

#include <filesystem>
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

std::string ExampleTosaFile()
{
    const std::string sourceFile = __FILE__;
    const std::string dir = sourceFile.substr(0, sourceFile.rfind("GeneratorToolTest.cpp"));
    return dir + "../../../examples/simple_maxpool2d.tosa";
}

TEST(GeneratorToolTest, RejectsInvalidOutputExtension)
{
    std::vector<std::string> args{"tfsc-generator", "-t", "unused.tosa", "-o", "bad-output.bin"};

    testing::internal::CaptureStderr();
    const int result = tfsc::generator::RunGenerator(static_cast<int>(args.size()), ToArgv(args));
    const std::string stderrOutput = testing::internal::GetCapturedStderr();

    EXPECT_EQ(result, EXIT_FAILURE);
    EXPECT_NE(stderrOutput.find(".vgf"), std::string::npos);
}

TEST(GeneratorToolTest, RequiresInputFileWhenJsonNotSupplied)
{
    std::vector<std::string> args{"tfsc-generator", "-o", "output.vgf"};

    testing::internal::CaptureStderr();
    const int result = tfsc::generator::RunGenerator(static_cast<int>(args.size()), ToArgv(args));
    const std::string stderrOutput = testing::internal::GetCapturedStderr();

    EXPECT_EQ(result, EXIT_FAILURE);
    EXPECT_NE(stderrOutput.find("Please supply a TOSA Flatbuffers file."), std::string::npos);
}

TEST(GeneratorToolTest, GeneratesVgfFromTosaFile)
{
    const ScopedPath outputDir{fs::temp_directory_path() / "tfsc_generator_tool_test"};
    ASSERT_TRUE(fs::create_directories(outputDir.path));

    const fs::path outputFile = outputDir.path / "simple_maxpool2d.vgf";
    std::vector<std::string> args{
        "tfsc-generator",
        "-t",
        ExampleTosaFile(),
        "-o",
        outputFile.string(),
    };

    const int result = tfsc::generator::RunGenerator(static_cast<int>(args.size()), ToArgv(args));

    EXPECT_EQ(result, EXIT_SUCCESS);
    EXPECT_TRUE(fs::exists(outputFile));
    EXPECT_GT(fs::file_size(outputFile), 0U);
}

} // namespace
