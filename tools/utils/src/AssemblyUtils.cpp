//
// Copyright © 2023-2026 Arm Ltd and Contributors. All rights reserved.
// SPDX-License-Identifier: Apache-2.0
//

#include "EnumMaps.hpp"
#include <AssemblyUtils.hpp>
#include <cctype>
#include <cstring>

#include <spirv-tools/libspirv.hpp>
#include <spirv/unified1/ArmExperimentalMLOperations.h>

#include <iostream>
#include <list>
#include <sstream>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <vector>

namespace testutils
{

std::string DisassembleSPIRV(const std::vector<uint32_t>& binary, bool runValidation, bool friendlyNames)
{
    spvtools::SpirvTools tools{SPV_ENV_UNIVERSAL_1_6};

    if (!tools.IsValid())
    {
        std::cerr << "DisassembleSPIRV(): Failed to validate SPIR-V tools." << std::endl;
        return {};
    }

    std::string humanReadableSpirV;

    static const spvtools::MessageConsumer messageConsumer =
        [](spv_message_level_t level, const char*, const spv_position_t& pos, const char* message) {
            std::string levelStr;
            switch (level)
            {
                case SPV_MSG_FATAL: levelStr = "FATAL"; break;
                case SPV_MSG_INTERNAL_ERROR: levelStr = "INTERNAL ERROR"; break;
                case SPV_MSG_ERROR: levelStr = "ERROR"; break;
                case SPV_MSG_WARNING: levelStr = "WARNING"; break;
                case SPV_MSG_INFO: levelStr = "INFO"; break;
                case SPV_MSG_DEBUG: levelStr = "DEBUG"; break;
            }
            std::cout << "spvtools reported " << message << "(" << levelStr.c_str() << ") at position: " << pos.index
                      << std::endl;
        };
    tools.SetMessageConsumer(messageConsumer);

    if (runValidation && !tools.Validate(binary))
    {
        std::cerr << "DisassembleSPIRV():Failed to validate SPIR-V program." << std::endl;
        return {};
    }
    uint32_t options = SPV_BINARY_TO_TEXT_OPTION_INDENT | SPV_BINARY_TO_TEXT_OPTION_NO_HEADER;
    if (friendlyNames)
    {
        options |= SPV_BINARY_TO_TEXT_OPTION_FRIENDLY_NAMES;
    }
    // Return SPIR-V in human-readable form with indentation and friendly names
    // for types.
    if (!tools.Disassemble(binary, &humanReadableSpirV, options))
    {
        // Exception
        std::cerr << "DisassembleSPIRV():Failed to disassemble SPIR-V program." << std::endl;
        return {};
    }

    return humanReadableSpirV;
}

using tfsc::spirv::Instruction;
using tfsc::spirv::Module;
using tfsc::spirv::Operand;
using ResIdMap = std::unordered_map<std::string, Operand>;

namespace
{

struct UnresolvedOperand
{
    size_t index;
    std::string resId;
};

struct PendingInstruction
{
    Instruction instruction;
    std::vector<UnresolvedOperand> unresolvedOperands;
    std::string resultId;
    bool nonUnique = false;
    int lineNumber = 0;
};

std::vector<std::string> TokenizeSpirvLine(const std::string& line)
{
    std::vector<std::string> tokens;
    std::string current;
    bool inQuote = false;

    for (char c : line)
    {
        if (inQuote)
        {
            current.push_back(c);
            if (c == '"')
            {
                inQuote = false;
                tokens.push_back(std::move(current));
                current.clear();
            }
            continue;
        }

        if (std::isspace(static_cast<unsigned char>(c)))
        {
            if (!current.empty())
            {
                tokens.push_back(std::move(current));
                current.clear();
            }
            continue;
        }

        current.push_back(c);
        if (c == '"')
        {
            inQuote = true;
        }
    }

    if (inQuote)
    {
        throw std::invalid_argument("Mismatched quotes in line: " + line);
    }
    if (!current.empty())
    {
        tokens.push_back(std::move(current));
    }

    return tokens;
}

std::vector<Operand> ParseImmediateOperand(const std::string& token)
{
    if (token.empty())
    {
        throw std::invalid_argument("Empty operand token");
    }

    if (token.front() == '"')
    {
        if (token.back() != '"')
        {
            throw std::invalid_argument("Mismatched quotes in operand: " + token);
        }
        const std::string inner = token.substr(1, token.size() - 2);
        return {Operand(inner)};
    }

    if (token == "Float8E4M3EXT")
    {
        return {Operand(static_cast<uint32_t>(spv::FPEncoding::FPEncodingFloat8E4M3EXT))};
    }

    if (token == "Float8E5M2EXT")
    {
        return {Operand(static_cast<uint32_t>(spv::FPEncoding::FPEncodingFloat8E5M2EXT))};
    }

    if (token == "BFloat16KHR")
    {
        return {Operand(static_cast<uint32_t>(spv::FPEncoding::FPEncodingBFloat16KHR))};
    }

    auto isNumericChar = [](unsigned char c) {
        return static_cast<bool>(std::isdigit(c)) || c == '-' || c == '+' || c == '.' || c == 'e' || c == 'E';
    };

    std::string numToken = token;
    while (!numToken.empty() && !isNumericChar(static_cast<unsigned char>(numToken.back())))
    {
        numToken.pop_back();
    }
    if (numToken.empty())
    {
        throw std::invalid_argument("Invalid terminal operand: " + token);
    }

    if (numToken.find('.') != std::string::npos || numToken.find('e') != std::string::npos ||
        numToken.find('E') != std::string::npos)
    {
        try
        {
            const float f = std::stof(numToken);
            static_assert(sizeof(float) == 4, "Float is not 32-bit on this platform");
            uint32_t bits = 0;
            std::memcpy(&bits, &f, sizeof(bits));
            return {Operand(bits)};
        }
        catch (const std::out_of_range&)
        {
            throw std::invalid_argument("Invalid terminal operand (float32 out of range): " + token);
        }
        catch (const std::exception&)
        {
            throw std::invalid_argument("Invalid terminal operand (float32 parse): " + token);
        }
    }

    try
    {
        const uint64_t value = std::stoull(numToken);
        const auto low = static_cast<uint32_t>(value);
        const auto high = static_cast<uint32_t>(value >> 32);
        if (high == 0)
        {
            return {Operand(low)};
        }
        return {Operand{high}, Operand{low}};
    }
    catch (const std::out_of_range&)
    {
        throw std::invalid_argument("Invalid terminal operand (out of range): " + token);
    }
    catch (const std::exception&)
    {
        throw std::invalid_argument("Invalid terminal operand: " + token);
    }
}

void AppendOperandToken(const std::string& token,
                        std::vector<Operand>& operands,
                        std::vector<UnresolvedOperand>& unresolvedOperands)
{
    if (!token.empty() && token.front() == '%')
    {
        unresolvedOperands.push_back({operands.size(), token});
        operands.emplace_back(0u, tfsc::spirv::RES_ID);
        return;
    }

    const auto values = ParseImmediateOperand(token);
    operands.insert(operands.end(), values.begin(), values.end());
}

PendingInstruction ParseInstructionTokens(const std::vector<std::string>& tokens, int lineNumber)
{
    size_t opcodeIndex = tokens.size();
    std::string resultId;

    for (size_t idx = 0; idx < tokens.size(); ++idx)
    {
        if (tokens[idx].rfind("Op", 0) == 0)
        {
            opcodeIndex = idx;
            break;
        }
        if (resultId.empty() && !tokens[idx].empty() && tokens[idx].front() == '%')
        {
            resultId = tokens[idx];
        }
    }

    if (opcodeIndex == tokens.size())
    {
        throw std::invalid_argument("No SPIR-V opcode found");
    }

    const spv::Op opcode = GetOpEnum(tokens[opcodeIndex]);
    std::vector<Operand> operands;
    std::vector<UnresolvedOperand> unresolvedOperands;
    const auto operandBegin = tokens.begin() + static_cast<std::ptrdiff_t>(opcodeIndex + 1);
    const auto operandEnd = tokens.end();

    switch (opcode)
    {
        case spv::Op::OpExtInst:
        {
            if (std::distance(operandBegin, operandEnd) < 3)
            {
                throw std::invalid_argument("OpExtInst requires at least 3 operands");
            }

            auto it = operandBegin;
            AppendOperandToken(*it++, operands, unresolvedOperands);
            AppendOperandToken(*it++, operands, unresolvedOperands);
            if (*it == "CALL")
            {
                operands.emplace_back(static_cast<unsigned int>(ArmExperimentalMLOperationsCALL));
                ++it;
            }
            else
            {
                operands.emplace_back(static_cast<unsigned int>(GetTosaOpEnum(*it++)));
            }
            for (; it != operandEnd; ++it)
            {
                AppendOperandToken(*it, operands, unresolvedOperands);
            }
            break;
        }
        case spv::Op::OpDecorate:
        {
            if (std::distance(operandBegin, operandEnd) < 3)
            {
                throw std::invalid_argument("OpDecorate requires at least 3 operands");
            }

            auto it = operandBegin;
            AppendOperandToken(*it++, operands, unresolvedOperands);

            if (*it == "DescriptorSet")
            {
                operands.emplace_back(static_cast<uint32_t>(spv::Decoration::DecorationDescriptorSet));
            }
            else if (*it == "Binding")
            {
                operands.emplace_back(static_cast<uint32_t>(spv::Decoration::DecorationBinding));
            }
            else
            {
                throw std::invalid_argument("Unsupported decoration: " + *it);
            }
            ++it;

            for (; it != operandEnd; ++it)
            {
                AppendOperandToken(*it, operands, unresolvedOperands);
            }
            break;
        }
        case spv::Op::OpMemoryModel:
        {
            operands.emplace_back(static_cast<uint32_t>(spv::AddressingModel::AddressingModelLogical));
            operands.emplace_back(static_cast<uint32_t>(spv::MemoryModel::MemoryModelVulkan));
            break;
        }
        case spv::Op::OpCapability:
        {
            if (operandBegin == operandEnd)
            {
                throw std::invalid_argument("OpCapability requires 1 operand");
            }
            operands.emplace_back(static_cast<unsigned int>(GetCapabilityEnum(*operandBegin)));
            break;
        }
        case spv::Op::OpTypePointer:
        {
            if (std::distance(operandBegin, operandEnd) < 2)
            {
                throw std::invalid_argument("OpTypePointer requires at least 2 operands");
            }

            operands.emplace_back(static_cast<uint32_t>(spv::StorageClass::StorageClassUniformConstant));
            AppendOperandToken(*(operandBegin + 1), operands, unresolvedOperands);
            break;
        }
        case spv::Op::OpVariable:
        {
            if (operandBegin == operandEnd)
            {
                throw std::invalid_argument("OpVariable requires at least 1 operand");
            }

            AppendOperandToken(*operandBegin, operands, unresolvedOperands);
            operands.emplace_back(static_cast<uint32_t>(spv::StorageClass::StorageClassUniformConstant));
            break;
        }
        default:
        {
            for (auto it = operandBegin; it != operandEnd; ++it)
            {
                AppendOperandToken(*it, operands, unresolvedOperands);
            }
            break;
        }
    }

    if (!resultId.empty())
    {
        const unsigned int resultIdPosition = GetResultIdPosition(opcode);
        operands.insert(operands.begin() + static_cast<std::ptrdiff_t>(resultIdPosition), tfsc::spirv::RESID);
        for (auto& unresolvedOperand : unresolvedOperands)
        {
            if (unresolvedOperand.index >= resultIdPosition)
            {
                ++unresolvedOperand.index;
            }
        }
    }

    return PendingInstruction{Instruction(opcode, std::move(operands)),
                              std::move(unresolvedOperands),
                              std::move(resultId),
                              opcode == spv::Op::OpVariable,
                              lineNumber};
}

std::list<PendingInstruction> ParseSpirvText(const std::string& text)
{
    std::istringstream input(text);
    std::string line;
    int lineNumber = 0;
    std::list<PendingInstruction> pendingInstructions;

    while (std::getline(input, line))
    {
        ++lineNumber;

        try
        {
            const auto tokens = TokenizeSpirvLine(line);
            if (tokens.empty() || (!tokens.front().empty() && tokens.front().front() == ';'))
            {
                continue;
            }
            pendingInstructions.push_back(ParseInstructionTokens(tokens, lineNumber));
        }
        catch (const std::invalid_argument& ex)
        {
            std::cout << "Line " << lineNumber << ": " << ex.what() << std::endl;
        }
    }

    return pendingInstructions;
}

bool ResolvePendingInstruction(PendingInstruction& pendingInstruction, const ResIdMap& resIdMap)
{
    for (const auto& unresolvedOperand : pendingInstruction.unresolvedOperands)
    {
        if (resIdMap.find(unresolvedOperand.resId) == resIdMap.end())
        {
            return false;
        }
    }

    for (const auto& unresolvedOperand : pendingInstruction.unresolvedOperands)
    {
        pendingInstruction.instruction.m_Operands[unresolvedOperand.index] = resIdMap.at(unresolvedOperand.resId);
    }
    pendingInstruction.unresolvedOperands.clear();
    return true;
}

std::string DescribeUnresolvedInstructions(const std::list<PendingInstruction>& pendingInstructions)
{
    std::ostringstream message;
    message << "Failed to resolve SPIR-V instruction dependencies";

    for (const auto& pendingInstruction : pendingInstructions)
    {
        message << "\nLine " << pendingInstruction.lineNumber << ": "
                << OpToString(pendingInstruction.instruction.GetOpCode());
        if (!pendingInstruction.unresolvedOperands.empty())
        {
            message << " unresolved";
            for (const auto& unresolvedOperand : pendingInstruction.unresolvedOperands)
            {
                message << " " << unresolvedOperand.resId;
            }
        }
    }

    return message.str();
}

} // namespace

std::shared_ptr<Module> LoadSPIRVDisassembly(const std::string& text)
{
    auto module = std::make_shared<Module>();
    ResIdMap resIdMap;
    auto pendingInstructions = ParseSpirvText(text);

    while (!pendingInstructions.empty())
    {
        bool madeProgress = false;

        for (auto it = pendingInstructions.begin(); it != pendingInstructions.end();)
        {
            if (!ResolvePendingInstruction(*it, resIdMap))
            {
                ++it;
                continue;
            }

            Operand instructionOperand =
                it->nonUnique
                    ? module->EmplaceInstructionNonUnique(it->instruction.GetOpCode(),
                                                          std::move(it->instruction.m_Operands))
                    : module->EmplaceInstruction(it->instruction.GetOpCode(), std::move(it->instruction.m_Operands));
            if (!it->resultId.empty())
            {
                resIdMap.insert({it->resultId, instructionOperand});
            }

            it = pendingInstructions.erase(it);
            madeProgress = true;
        }

        if (!madeProgress)
        {
            throw std::runtime_error(DescribeUnresolvedInstructions(pendingInstructions));
        }
    }

    return module;
}

} // namespace testutils
