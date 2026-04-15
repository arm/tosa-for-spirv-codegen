//
// Copyright © 2025-2026 Arm Ltd and Contributors. All rights reserved.
// SPDX-License-Identifier: Apache-2.0
//

#include <Instruction.hpp>

namespace tfsc::spirv
{

/// Get the ResId from an instruction
/// Searches through operands to find the RES_ID type operand
unsigned int GetResId(const Instruction& instruction)
{
    for (const auto& operand : instruction.m_Operands)
    {
        if (operand.m_Type == RES_ID)
        {
            return operand.m_LiteralWord;
        }
    }
    return 0;
}

} // namespace tfsc::spirv
