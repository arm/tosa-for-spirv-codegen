//
// Copyright © 2025-2026 Arm Ltd and Contributors. All rights reserved.
// SPDX-License-Identifier: Apache-2.0
//

#include <InstructionOrderingPolicy.hpp>
#include <Module.hpp>

#include <string>

namespace tfsc::spirv
{

Module::Module()
    : m_SPIRVGraph(InstructionOrderingFn(DefaultInstructionOrderingPolicy{}))
    , m_GetPlacement(
          InstructionPlacementQueryFn([](spv::Op op) { return DefaultInstructionOrderingPolicy::GetPlacement(op); }))
{
}

Operand Module::EmplaceInstruction(const spv::Op opCode, std::vector<Operand> operands)
{
    Instruction inst{opCode, std::move(operands)};
    const auto res = m_SPIRVGraph.find(inst);
    if (res == m_SPIRVGraph.end())
    {
        for (auto& operand : inst.m_Operands)
        {
            if (operand.m_Type == RES_ID)
            {
                operand = Operand{m_ResId++, RES_ID};
                break;
            }
        }
        return Operand{&(*m_SPIRVGraph.emplace(std::move(inst)))};
    }
    return Operand{&(*res)};
}

Operand Module::EmplaceInstructionNonUnique(const spv::Op opCode, std::vector<Operand> operands)
{
    Instruction inst{opCode, std::move(operands)};
    for (auto& operand : inst.m_Operands)
    {
        if (operand.m_Type == RES_ID)
        {
            operand = Operand{m_ResId++, RES_ID};
            break;
        }
    }
    return Operand{&(*m_SPIRVGraph.emplace(std::move(inst)))};
}

const Instruction* Module::EmplaceError(const uint8_t error, const std::string& message)
{
    std::vector<Operand> operands;
    operands.emplace_back(static_cast<uint32_t>(error));
    operands.emplace_back(message);
    return EmplaceInstructionNonUnique(OpError, std::move(operands)).m_InstructionPtr;
}

} // namespace tfsc::spirv
