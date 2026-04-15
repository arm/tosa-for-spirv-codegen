//
// Copyright © 2023-2026 Arm Ltd and Contributors. All rights reserved.
// SPDX-License-Identifier: Apache-2.0
//

#pragma once

#include "Instruction.hpp"
#include "InstructionPlacement.hpp"

namespace tfsc::spirv
{

/// Default operand comparison for deduplication.
/// Compares operands in reverse order, skipping RES_ID operands.
/// Returns negative if lhs < rhs, positive if lhs > rhs, 0 if equal.
inline int CompareOperands(const Instruction& lhs, const Instruction& rhs) noexcept
{
    if (lhs.m_Operands.size() != rhs.m_Operands.size())
    {
        return lhs.m_Operands.size() < rhs.m_Operands.size() ? -1 : 1;
    }

    auto itRhs = rhs.m_Operands.crbegin();
    for (auto itLhs = lhs.m_Operands.crbegin(); itLhs != lhs.m_Operands.crend(); ++itLhs, ++itRhs)
    {
        if (itLhs->m_Type == RES_ID)
        {
            continue; // Skip for deduplication
        }
        if (*itLhs != *itRhs)
        {
            return *itLhs < *itRhs ? -1 : 1;
        }
    }
    return 0;
}

/// CRTP base for instruction ordering policies.
///
/// Users can customise module ordering in two ways:
///
/// 1. **Override `GetPlacement`** — a static constexpr function that maps
///    `spv::Op` → `InstructionPlacement`. Override individual opcodes and fall
///    back to `tfsc::spirv::GetPlacement(opcode)` for the rest.
///
/// 2. **Override `CompareCustom`** — a member function called only after
///    segment, segmentOrder, and opcode are equal. Return a *negative* value
///    for lhs < rhs, *positive* for lhs > rhs, or *zero* to fall through to
///    the default operand comparison.
///
/// This keeps same-opcode instructions contiguous in the module's multiset,
/// which `GetInstructionsOfType()` and `WriteToBinary()` rely on.
///
/// Example – override placement to put OpFunction in the Operators segment:
/// @code
/// struct MyPolicy : CustomInstructionOrderingPolicy<MyPolicy>
/// {
///     static constexpr InstructionPlacement GetPlacement(spv::Op opcode) noexcept
///     {
///         if (opcode == spv::Op::OpFunction)
///             return {ModuleSegment::Operators, 0};
///         return tfsc::spirv::GetPlacement(opcode);
///     }
/// };
/// @endcode
///
/// Example – reverse-order OpConstant by literal value:
/// @code
/// struct ReverseConstants : CustomInstructionOrderingPolicy<ReverseConstants>
/// {
///     int CompareCustom(const Instruction& lhs, const Instruction& rhs) const noexcept
///     {
///         if (lhs.m_Opcode == spv::Op::OpConstant && rhs.m_Opcode == spv::Op::OpConstant)
///         {
///             auto l = lhs.m_Operands.size() > 2 ? lhs.m_Operands[2].m_LiteralWord : 0u;
///             auto r = rhs.m_Operands.size() > 2 ? rhs.m_Operands[2].m_LiteralWord : 0u;
///             if (l != r) return l > r ? -1 : 1;  // reverse
///         }
///         return 0;  // fall through to default
///     }
/// };
/// @endcode
template <typename Derived> struct CustomInstructionOrderingPolicy
{
    /// Override this to remap opcodes to different segments / orders.
    /// Default implementation delegates to the global placement table.
    static constexpr InstructionPlacement GetPlacement(spv::Op opcode) noexcept
    {
        return tfsc::spirv::GetPlacement(opcode);
    }

    /// Override this to provide custom ordering within a single opcode.
    /// Return negative (lhs < rhs), positive (lhs > rhs), or 0 (fall through).
    constexpr int CompareCustom(const Instruction&, const Instruction&) const noexcept
    {
        return 0; // No custom behavior, use default
    }

    bool operator()(const Instruction& lhs, const Instruction& rhs) const noexcept
    {
        const auto lhsPlacement = Derived::GetPlacement(lhs.m_Opcode);
        const auto rhsPlacement = Derived::GetPlacement(rhs.m_Opcode);

        // 1. Compare by segment
        if (lhsPlacement.segment != rhsPlacement.segment)
        {
            return lhsPlacement.segment < rhsPlacement.segment;
        }

        // 2. Compare by segment order
        if (lhsPlacement.segmentOrder != rhsPlacement.segmentOrder)
        {
            return lhsPlacement.segmentOrder < rhsPlacement.segmentOrder;
        }

        // 3. Compare by opcode value so same-opcode instructions stay contiguous
        if (lhs.m_Opcode != rhs.m_Opcode)
        {
            return static_cast<uint32_t>(lhs.m_Opcode) < static_cast<uint32_t>(rhs.m_Opcode);
        }

        // 4. Derived class's custom comparison (tri-state)
        const int custom = static_cast<const Derived*>(this)->CompareCustom(lhs, rhs);
        if (custom != 0)
        {
            return custom < 0;
        }

        // 5. Fall back to default operand comparison
        return CompareOperands(lhs, rhs) < 0;
    }
};

/// Default instruction ordering policy — provides segment-based ordering and deduplication.
/// This is the standard policy used by Module when no custom policy is provided.
///
/// Custom per-opcode sorting that depends on assigned result ids is still handled
/// in WriteToBinary(), which applies explicit reorder steps before emission.
struct DefaultInstructionOrderingPolicy : CustomInstructionOrderingPolicy<DefaultInstructionOrderingPolicy>
{
};

} // namespace tfsc::spirv
