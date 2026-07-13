//
// Copyright © 2023-2026 Arm Ltd and Contributors. All rights reserved.
// SPDX-License-Identifier: Apache-2.0
//

#include "GeneratorTool.hpp"

#include <TosaSerializationParser.hpp>

#include <argparse.hpp>

#include <VgfWriter.hpp>
#include <filesystem>
#include <iostream>

using namespace tosa;

namespace tfsc::generator
{

int RunGenerator(const int argc, char** argv)
{
    namespace fs = std::filesystem;

    std::string tosaFile;
    std::string jsonFile;
    std::string schemaFile;
    std::string outputFile;

    try
    {
        argparse::ArgumentParser parser("tfsc-generator");
        parser.add_argument("-t", "--tosa-file")
            .help("TOSA Flatbuffers input file. Supports .tosa extension.")
            .default_value(std::string{""});

        parser.add_argument("-j", "--json-file")
            .help("JSON descriptor file. Requires Flatbuffers Schema to be supplied.")
            .default_value(std::string{""});

        parser.add_argument("-s", "--schema-file")
            .help("Flatbuffers Schema file. Required if using JSON descriptor file.")
            .default_value(std::string{""});

        parser.add_argument("-o", "--output-file")
            .help("Name of vgf file to package SPIR-V model binary and JSON companion file into;"
                  " may include path otherwise it will output to the same directory as the Generator"
                  " executable. Filename must end in '.vgf'.")
            .required()
            .default_value(std::string{""});

        parser.parse_args(argc, argv);

        tosaFile = parser.get("--tosa-file");
        jsonFile = parser.get("--json-file");
        schemaFile = parser.get("--schema-file");
        outputFile = parser.get("--output-file");

        if (outputFile.empty())
        {
            std::cerr << "Both the output file (.vgf) path specified is empty,"
                         " please specify a file to write to for one or both of them."
                      << std::endl;
            std::cerr << parser << std::endl;
            return EXIT_FAILURE;
        }

        if (fs::path(outputFile).extension() != ".vgf")
        {
            std::cerr << "Output file (.vgf) name must end in: .vgf" << std::endl;
            std::cerr << parser << std::endl;
            return EXIT_FAILURE;
        }
    }
    catch (const std::exception& e)
    {
        std::cerr << e.what() << std::endl;
        return EXIT_FAILURE;
    }

    TosaSerializationHandler handler;
    try
    {
        LoadGraph(handler, tosaFile, jsonFile, schemaFile);
    }
    catch (const std::exception& e)
    {
        std::cerr << e.what() << std::endl;
        return EXIT_FAILURE;
    }

    if (handler.GetRegions().empty())
    {
        std::cerr << "Handler did not produce any regions." << std::endl;
        return EXIT_FAILURE;
    }

    auto* mainRegion = handler.GetMainRegion();
    if (mainRegion == nullptr)
    {
        std::cerr << "No main region found from the handler." << std::endl;
        return EXIT_FAILURE;
    }

    auto* mainBlock = mainRegion->GetBlockByName("main");
    if (mainBlock == nullptr)
    {
        std::cerr << "Please ensure there is a block called \"main\" within the TOSA graph." << std::endl;
        return EXIT_FAILURE;
    }

    auto parser = tfsc::parsers::TosaSerializationParser(mainBlock);
    auto module = parser.GenerateSPIRVModule("main");
    auto constants = parser.GetExternalConstants();

    const fs::path outputPath(outputFile);
    const std::string path = outputPath.has_parent_path() ? outputPath.parent_path().string() : ".";
    outputFile = outputPath.filename().string();
    const std::string modelName = outputPath.stem().string();

    tfsc::vgfwriter::WriteVGF(module,
                              tfsc::parsers::ConvertConstantDataToVoid(constants),
                              modelName,
                              path,
                              outputFile);

    return EXIT_SUCCESS;
}

void LoadGraph(TosaSerializationHandler& handler,
               const std::string& tosaFile,
               const std::string& jsonFile,
               const std::string& schemaFile)
{
    tosa_err_t error;

    if ((!jsonFile.empty() && schemaFile.empty()) || (jsonFile.empty() && !schemaFile.empty()))
    {
        throw std::runtime_error("Both JSON file and Schema file options must be supplied, to parse JSON file.");
    }

    if (!jsonFile.empty() && !schemaFile.empty())
    {
        error = handler.LoadFileSchema(schemaFile.c_str());
        if (error != tosa_err_t::TOSA_OK)
        {
            throw std::runtime_error("Error loading Schema file. Error code: " + std::to_string(error));
        }

        error = handler.LoadFileJson(jsonFile.c_str());
        if (error != tosa_err_t::TOSA_OK)
        {
            throw std::runtime_error("Error loading JSON file. Error code: " + std::to_string(error));
        }
    }
    else
    {
        if (tosaFile.empty())
        {
            throw std::runtime_error("Please supply a TOSA Flatbuffers file.");
        }

        error = handler.LoadFileTosaFlatbuffer(tosaFile.c_str());
        if (error != tosa_err_t::TOSA_OK)
        {
            throw std::runtime_error("Error loading TOSA Flatbuffers file. Error code: " + std::to_string(error));
        }
    }
}

} // namespace tfsc::generator
