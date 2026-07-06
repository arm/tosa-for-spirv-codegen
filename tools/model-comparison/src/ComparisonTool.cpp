//
// Copyright © 2025-2026 Arm Ltd and Contributors. All rights reserved.
// SPDX-License-Identifier: Apache-2.0
//

#include "ComparisonTool.hpp"

#include <AssemblyUtils.hpp>
#include <ModelParsers.hpp>
#include <ModuleComparator.hpp>

#include <argparse.hpp>

#include <exception>
#include <iostream>
#include <string>

namespace tfsc::SPIRVComparison
{

std::shared_ptr<spirv::Module> ParseSpirvFile(const std::string& spirvFile)
{
    if (spirvFile.find(".tosa") != std::string::npos)
    {
        return LoadTOSAFile(spirvFile);
    }
    if (spirvFile.find(".spv") != std::string::npos)
    {
        return LoadSPIRV(spirvFile);
    }
    if (spirvFile.find(".vgf") != std::string::npos)
    {
        return LoadVGFFile(spirvFile);
    }

    return LoadSPIRVDisassembly(spirvFile);
}

int RunComparisonTool(const int argc, char** argv)
{
    argparse::ArgumentParser parser("SPIRVComparisonTool");
    parser.add_description("Compare two SPIR-V/TOSA/VGF files for differences, or disassemble a single file.\n"
                           "\n"
                           "If both 'lhs' and 'rhs' are provided, the tool will parse and compare them.\n"
                           "If only 'lhs' is provided, the tool will disassemble and print the module.\n");
    parser.add_argument("lhs").help("Path to first input (.vgf/.spv/.tosa)");
    parser.add_argument("rhs").nargs('?').default_value(std::string{}).help("Path to second input (.vgf/.spv/.tosa)");
    parser.add_argument("--short").default_value(false).implicit_value(true).help("Show short diff (default: false)");
    parser.add_argument("--full").default_value(false).implicit_value(true).help("Show full diff (default: false)");
    parser.add_argument("--help").default_value(false).implicit_value(true).nargs(0).help("Display this help menu");

    try
    {
        parser.parse_args(argc, argv);
    }
    catch (const std::exception& e)
    {
        std::cerr << e.what() << "\n" << parser << std::endl;
        return EXIT_FAILURE;
    }

    if (parser.get<bool>("--help"))
    {
        std::cout << parser << std::endl;
        return EXIT_SUCCESS;
    }

    const std::string lhsPath = parser.get("lhs");
    const std::string rhsPath = parser.get("rhs");

    std::shared_ptr<spirv::Module> lhsModule;
    try
    {
        lhsModule = ParseSpirvFile(lhsPath);
    }
    catch (const std::exception& e)
    {
        std::cerr << "Error: failed to parse file: " << lhsPath << ": " << e.what() << std::endl;
        return EXIT_FAILURE;
    }

    if (!lhsModule)
    {
        std::cerr << "Error: failed to parse file: " << lhsPath << std::endl;
        return EXIT_FAILURE;
    }

    if (rhsPath.empty())
    {
        const auto binary = tfsc::WriteToBinary(lhsModule);
        const auto disassembly = testutils::DisassembleSPIRV(binary);
        std::cout << disassembly << std::endl;
        return EXIT_SUCCESS;
    }

    std::shared_ptr<spirv::Module> rhsModule;
    try
    {
        rhsModule = ParseSpirvFile(rhsPath);
    }
    catch (const std::exception& e)
    {
        std::cerr << "Error: failed to parse file: " << rhsPath << ": " << e.what() << std::endl;
        return EXIT_FAILURE;
    }
    if (!rhsModule)
    {
        std::cerr << "Error: failed to load one or both modules." << std::endl;
        return EXIT_FAILURE;
    }

    testutils::ComparatorOptions options;
    if (parser.get<bool>("--short"))
    {
        options.m_modelView = testutils::ModelView::problemsOnly;
    }
    if (parser.get<bool>("--full"))
    {
        options.m_modelView = testutils::ModelView::module;
    }

    const auto diff = testutils::CompareModules(lhsModule, rhsModule, options);
    std::cout << diff << std::endl;

    return EXIT_SUCCESS;
}

} // namespace tfsc::SPIRVComparison
