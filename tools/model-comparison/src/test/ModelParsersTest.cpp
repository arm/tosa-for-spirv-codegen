//
// Copyright © 2026 Arm Ltd and Contributors. All rights reserved.
// SPDX-License-Identifier: Apache-2.0
//

#include <AssemblyUtils.hpp>
#include <ModelParsers.hpp>
#include <ModuleComparator.hpp>
#include <TosaRegen.hpp>
#include <VgfWriter.hpp>

#include <Graph.hpp>
#include <TosaForSpirvCodegen.hpp>

#include <filesystem>
#include <fstream>

#include <gtest/gtest.h>
#include <spirvmodels/MaxPool.hpp>

namespace testutils
{
using namespace tfsc;
using namespace tfsc::tosa;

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

fs::path MakeTempPath(const std::string& stem, const std::string& extension)
{
    static size_t counter = 0;
    fs::path candidate;
    do
    {
        candidate = fs::temp_directory_path() / (stem + "_" + std::to_string(counter++) + extension);
    } while (fs::exists(candidate));
    return candidate;
}

void WriteBinaryFile(const fs::path& path, const std::vector<uint32_t>& data)
{
    std::ofstream file(path, std::ios::binary | std::ios::trunc);
    if (!file.is_open())
    {
        throw std::runtime_error("Failed to create test binary file: " + path.string());
    }
    file.write(reinterpret_cast<const char*>(data.data()),
               static_cast<std::streamsize>(data.size() * sizeof(uint32_t)));
}

void WriteTextFile(const fs::path& path, const std::string& text)
{
    std::ofstream file(path, std::ios::trunc);
    if (!file.is_open())
    {
        throw std::runtime_error("Failed to create test text file: " + path.string());
    }
    file << text;
}

std::shared_ptr<spirv::Module> CreateSimpleAddModule()
{
    auto module = CreateModule();
    Graph graph{module};

    const auto lhs = graph.AddInput(Tensor{DataType::uint32_t, {2}}, 0);
    const auto rhs = graph.AddInput(Tensor{DataType::uint32_t, {2}}, 1);
    const auto out = graph.AddAddOperator(lhs, rhs, Tensor{DataType::uint32_t, {2}});

    graph.AddOutput(out, 0);
    graph.FinalizeGraph();
    return module;
}

} // namespace

TEST(TESTUTILS, LoadSpirvFromAssemblyAndDisassemblyFiles)
{
    const auto reference = testutils::LoadSPIRVDisassembly(spirvmodels::SimpleMaxpool2d);
    ASSERT_NE(reference, nullptr);

    const auto binary = WriteToBinary(reference);
    ASSERT_FALSE(binary.empty());
    const auto disassembly = DisassembleSPIRV(binary, true);
    ASSERT_FALSE(disassembly.empty());

    const ScopedPath binaryPath{MakeTempPath("tfsc_model_parsers", ".spv")};
    const ScopedPath textPath{MakeTempPath("tfsc_model_parsers", ".spvasm")};

    WriteBinaryFile(binaryPath.path, binary);
    WriteTextFile(textPath.path, disassembly);

    const auto fromAssembly = ::LoadSPIRVAssembly(binaryPath.path.string());
    ASSERT_NE(fromAssembly, nullptr);
    EXPECT_TRUE(CompareModules(reference, fromAssembly).empty());

    const auto fromDisassembly = ::LoadSPIRVDisassembly(textPath.path.string());
    ASSERT_NE(fromDisassembly, nullptr);
    EXPECT_TRUE(CompareModules(reference, fromDisassembly).empty());

    const auto autoDetectedBinary = ::LoadSPIRV(binaryPath.path.string());
    ASSERT_NE(autoDetectedBinary, nullptr);
    EXPECT_TRUE(CompareModules(reference, autoDetectedBinary).empty());

    const auto autoDetectedText = ::LoadSPIRV(textPath.path.string());
    ASSERT_NE(autoDetectedText, nullptr);
    EXPECT_TRUE(CompareModules(reference, autoDetectedText).empty());
}

TEST(TESTUTILS, LoadSpirvHandlesMissingAndMalformedFiles)
{
    EXPECT_EQ(::LoadSPIRV("definitely_missing_model.spv"), nullptr);
    EXPECT_EQ(::LoadSPIRVAssembly("definitely_missing_model.spv"), nullptr);
    EXPECT_EQ(::LoadSPIRVDisassembly("definitely_missing_model.spvasm"), nullptr);

    const ScopedPath malformedPath{MakeTempPath("tfsc_model_parsers_bad", ".spv")};
    std::ofstream malformedFile(malformedPath.path, std::ios::binary | std::ios::trunc);
    ASSERT_TRUE(malformedFile.is_open());
    malformedFile.write("abc", 3);
    malformedFile.close();

    EXPECT_EQ(::LoadSPIRV(malformedPath.path.string()), nullptr);
    EXPECT_EQ(::LoadSPIRVAssembly(malformedPath.path.string()), nullptr);
}

TEST(TESTUTILS, LoadTosaFileRoundTrips)
{
    const auto reference = CreateSimpleAddModule();
    const auto handler = tosaregen::GetTosaSerializationHandler(reference);

    const ScopedPath tosaPath{MakeTempPath("tfsc_model_parsers", ".tosa")};
    handler->SaveFileTosaFlatbuffer(tosaPath.path.string().c_str());

    const auto loaded = ::LoadTOSAFile(tosaPath.path.string());
    ASSERT_NE(loaded, nullptr);
    EXPECT_TRUE(CompareModules(reference, loaded).empty());
}

TEST(TESTUTILS, LoadTosaFileRejectsMissingFile)
{
    EXPECT_THROW(::LoadTOSAFile("definitely_missing_model.tosa"), std::runtime_error);
}

TEST(TESTUTILS, LoadVgfFileRoundTrips)
{
    auto reference = testutils::LoadSPIRVDisassembly(spirvmodels::SimpleMaxpool2d);
    ASSERT_NE(reference, nullptr);

    const ScopedPath vgfPath{MakeTempPath("tfsc_model_parsers", ".vgf")};
    tfsc::vgfwriter::WriteVGF(reference,
                              {},
                              "tfsc_model_parsers",
                              vgfPath.path.parent_path().string(),
                              vgfPath.path.filename().string());

    const auto loaded = ::LoadVGFFile(vgfPath.path.string());
    ASSERT_NE(loaded, nullptr);
    EXPECT_TRUE(CompareModules(reference, loaded).empty());
}

TEST(TESTUTILS, LoadVgfFileRejectsMissingAndTinyFiles)
{
    EXPECT_THROW(::LoadVGFFile("definitely_missing_model.vgf"), std::runtime_error);

    const ScopedPath tinyPath{MakeTempPath("tfsc_model_parsers_tiny", ".vgf")};
    std::ofstream tinyFile(tinyPath.path, std::ios::binary | std::ios::trunc);
    ASSERT_TRUE(tinyFile.is_open());
    tinyFile.put('\0');
    tinyFile.close();

    EXPECT_THROW(::LoadVGFFile(tinyPath.path.string()), std::runtime_error);

    const ScopedPath malformedPath{MakeTempPath("tfsc_model_parsers_malformed", ".vgf")};
    std::ofstream malformedFile(malformedPath.path, std::ios::binary | std::ios::trunc);
    ASSERT_TRUE(malformedFile.is_open());
    malformedFile << std::string(128, '\0');
    malformedFile.close();

    EXPECT_THROW(::LoadVGFFile(malformedPath.path.string()), std::runtime_error);
}

} // namespace testutils
