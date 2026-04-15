//
// Copyright © 2024-2026 Arm Ltd and Contributors. All rights reserved.
// SPDX-License-Identifier: Apache-2.0
//

#pragma once

#include "Instruction.hpp"
#include "InstructionOrderingPolicy.hpp"
#include "InstructionPlacement.hpp"

namespace tfsc::spirv
{

unsigned int GetResId(const Instruction& instruction);

/// TOSA-specific instruction ordering policy.
///
/// Provides per-opcode ordering for TOSA graph operations:
///   - Decorations: sorted by target resId, then decoration literal
///   - Graph inputs: sorted by index constant
///   - Operators (OpExtInst): sorted by result literal
///   - Graph outputs: sorted by index constant
///
/// This is the reference policy used by CreateModule(). Custom frontends can
/// use it as a starting point or write their own using the
/// CustomInstructionOrderingPolicy CRTP base.
struct TosaInstructionOrderingPolicy : CustomInstructionOrderingPolicy<TosaInstructionOrderingPolicy>
{
    static constexpr InstructionPlacement GetPlacement(spv::Op opcode) noexcept
    {
        return tfsc::spirv::GetPlacement(opcode);
    }

    int CompareCustom(const Instruction& lhs, const Instruction& rhs) const noexcept
    {
        if (lhs.m_Opcode != rhs.m_Opcode)
        {
            return 0;
        }

        switch (lhs.m_Opcode)
        {
            case spv::Op::OpDecorate:
            {
                auto resolveTarget = [](const Instruction& inst) -> uint64_t {
                    if (inst.m_Operands.empty())
                    {
                        return 0u;
                    }
                    const auto& op = inst.m_Operands[0];
                    if (op.m_Type == INSTRUCTION_POINTER && op.m_InstructionPtr != nullptr)
                    {
                        return GetResId(*op.m_InstructionPtr);
                    }
                    if (op.m_Type == RES_ID || op.m_Type == LITERAL_WORD)
                    {
                        return op.m_LiteralWord;
                    }
                    return 0u;
                };

                const auto lhsTarget = resolveTarget(lhs);
                const auto rhsTarget = resolveTarget(rhs);
                if (lhsTarget != rhsTarget)
                {
                    return lhsTarget < rhsTarget ? -1 : 1;
                }

                if (lhs.m_Operands.size() > 1 && rhs.m_Operands.size() > 1)
                {
                    if (lhs.m_Operands.size() > 2 && rhs.m_Operands.size() > 2)
                    {
                        const auto lhsLit = lhs.m_Operands[2].m_LiteralWord;
                        const auto rhsLit = rhs.m_Operands[2].m_LiteralWord;
                        if (lhsLit != rhsLit)
                        {
                            return lhsLit < rhsLit ? -1 : 1;
                        }
                    }

                    const auto lhsDec = lhs.m_Operands[1].m_LiteralWord;
                    const auto rhsDec = rhs.m_Operands[1].m_LiteralWord;
                    if (lhsDec != rhsDec)
                    {
                        return lhsDec < rhsDec ? -1 : 1;
                    }
                }
                break;
            }
            case spv::Op::OpGraphInputARM:
            {
                if (lhs.m_Operands.size() > 2 && rhs.m_Operands.size() > 2 &&
                    lhs.m_Operands[2].m_Type == INSTRUCTION_POINTER &&
                    rhs.m_Operands[2].m_Type == INSTRUCTION_POINTER && lhs.m_Operands[2].m_InstructionPtr != nullptr &&
                    rhs.m_Operands[2].m_InstructionPtr != nullptr)
                {
                    const auto& lConst = lhs.m_Operands[2].m_InstructionPtr->m_Operands;
                    const auto& rConst = rhs.m_Operands[2].m_InstructionPtr->m_Operands;
                    if (lConst.size() > 2 && rConst.size() > 2)
                    {
                        const auto l = lConst[2].m_LiteralWord;
                        const auto r = rConst[2].m_LiteralWord;
                        if (l != r)
                        {
                            return l < r ? -1 : 1;
                        }
                    }
                }
                break;
            }
            case spv::Op::OpExtInst:
            {
                if (lhs.m_Operands.size() > 1 && rhs.m_Operands.size() > 1)
                {
                    const auto l = lhs.m_Operands[1].m_LiteralWord;
                    const auto r = rhs.m_Operands[1].m_LiteralWord;
                    if (l != r)
                    {
                        return l < r ? -1 : 1;
                    }
                }
                break;
            }
            case spv::Op::OpGraphSetOutputARM:
            {
                if (lhs.m_Operands.size() > 1 && rhs.m_Operands.size() > 1 &&
                    lhs.m_Operands[1].m_Type == INSTRUCTION_POINTER &&
                    rhs.m_Operands[1].m_Type == INSTRUCTION_POINTER && lhs.m_Operands[1].m_InstructionPtr != nullptr &&
                    rhs.m_Operands[1].m_InstructionPtr != nullptr)
                {
                    const auto& lConst = lhs.m_Operands[1].m_InstructionPtr->m_Operands;
                    const auto& rConst = rhs.m_Operands[1].m_InstructionPtr->m_Operands;
                    if (lConst.size() > 2 && rConst.size() > 2)
                    {
                        const auto l = lConst[2].m_LiteralWord;
                        const auto r = rConst[2].m_LiteralWord;
                        if (l != r)
                        {
                            return l < r ? -1 : 1;
                        }
                    }
                }
                break;
            }
            default: break;
        }

        return 0;
    }
};

} // namespace tfsc::spirv
