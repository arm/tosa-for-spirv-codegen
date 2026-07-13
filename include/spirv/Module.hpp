//
// Copyright © 2025-2026 Arm Ltd and Contributors. All rights reserved.
// SPDX-License-Identifier: Apache-2.0
//

#pragma once

#include "Instruction.hpp"
#include "InstructionPlacement.hpp"

#include <algorithm>
#include <functional>
#include <set>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

// tosa-for-spirv-codegen's shorthand namespace
namespace tfsc::spirv
{

/// Type-erased ordering function signature used by Module.
using InstructionOrderingFn = std::function<bool(const Instruction&, const Instruction&)>;

/// Type-erased placement query function signature used by Module.
/// Maps an opcode to its segment placement and serialisation flags.
using InstructionPlacementQueryFn = std::function<InstructionPlacement(spv::Op)>;

namespace detail
{
template <typename T, typename = void> struct HasStaticGetPlacement : std::false_type
{
};

template <typename T>
struct HasStaticGetPlacement<T, std::void_t<decltype(T::GetPlacement(std::declval<spv::Op>()))>> : std::true_type
{
};
} // namespace detail

/// tosa-for-spirv-codegen's implementation of SPIR-V module.
///
/// This is the low-level SPIR-V module builder. Most TFSC users should create
/// modules through `tfsc::CreateModule()`, which installs the TOSA-specific
/// ordering policy and required baseline module state.
///
/// By default the module uses DefaultInstructionOrderingPolicy for ordering.
/// Advanced users can either:
///   - pass an arbitrary strict-weak-order callable plus an optional placement query
///   - pass a CustomInstructionOrderingPolicy-style type whose GetPlacement()
///     method defines placement and serializer flags
///
/// @code
///   // Default — no policy needed
///   auto module = std::make_shared<Module>();
///
///   // Custom ordering policy
///   auto module = std::make_shared<Module>(MyOrderingPolicy{});
///
///   // Expert mode: arbitrary callable + placement query
///   auto module = std::make_shared<Module>(myLess, myPlacementQuery);
/// @endcode
class Module
{
    public:
    /// Construct a Module with the default instruction ordering policy.
    Module();
    Module(const Module&) = delete;
    Module& operator=(const Module&) = delete;
    Module(Module&&) noexcept = default;
    Module& operator=(Module&&) noexcept = default;

    /// Construct a Module with an arbitrary ordering callable.
    /// The callable must have signature
    /// `bool(const Instruction&, const Instruction&)` implementing strict-weak-ordering.
    /// The ordering must keep instructions of the same opcode contiguous.
    /// Placement defaults to tfsc::spirv::GetPlacement unless an explicit query is provided.
    explicit Module(InstructionOrderingFn ordering,
                    InstructionPlacementQueryFn getPlacement = InstructionPlacementQueryFn(tfsc::spirv::GetPlacement))
        : m_SPIRVGraph(std::move(ordering))
        , m_GetPlacement(std::move(getPlacement))
    {
    }

    /// Construct a Module with a policy type exposing static GetPlacement().
    /// This is the supported customization path for advanced public usage.
    template <typename OrderingPolicy,
              std::enable_if_t<detail::HasStaticGetPlacement<std::decay_t<OrderingPolicy>>::value, int> = 0>
    explicit Module(OrderingPolicy orderingPolicy)
        : m_SPIRVGraph(InstructionOrderingFn(std::move(orderingPolicy)))
        , m_GetPlacement(
              InstructionPlacementQueryFn([](spv::Op op) { return std::decay_t<OrderingPolicy>::GetPlacement(op); }))
    {
    }

    /// Conditionally emplace an Instruction into the SPIR-V module.
    /// Function moves the given operands into an Instruction and adds it to the module if
    /// no matching instruction is found within the Module.
    /// The ResId of an Instruction will only be assigned once it has been successfully placed into the Module.
    /// The operands vector is moved and must not be reused after this call.
    /// @param[in] opCode opcode of the Instruction
    /// @param[in] operands operands of the instruction, ownership is moved.
    /// @return An operand pointing to either the newly created Instruction or
    /// to a matching Instruction already existing in the Module
    Operand EmplaceInstruction(spv::Op opCode, std::vector<Operand> operands);

    /// Conditionally emplace an Instruction into the SPIR-V module.
    /// Accepts instruction operands as separate arguments.
    /// @param[in] opCode opcode of the Instruction
    /// @param[in] operandArgs operands of the Instruction
    /// @return An operand pointing to either the newly created Instruction or
    /// to a matching Instruction already existing in the Module
    template <
        typename... OperandArgs,
        std::enable_if_t<(sizeof...(OperandArgs) > 0 && (... && std::is_constructible<Operand, OperandArgs&&>::value)),
                         int> = 0>
    Operand EmplaceInstruction(spv::Op opCode, OperandArgs&&... operandArgs)
    {
        std::vector<Operand> operands;
        operands.reserve(sizeof...(OperandArgs));
        (operands.emplace_back(std::forward<OperandArgs>(operandArgs)), ...);
        return EmplaceInstruction(opCode, std::move(operands));
    }

    /// Conditionally emplace an Instruction with no operands into the SPIR-V module.
    /// @param[in] opCode opcode of the Instruction
    /// @return An operand pointing to either the newly created Instruction or
    /// to a matching Instruction already existing in the Module
    Operand EmplaceInstruction(spv::Op opCode) { return EmplaceInstruction(opCode, std::vector<Operand>{}); }

    /// Emplace an Instruction into the SPIR-V module.
    /// Function will always create a new Instruction in the Module, moving the provided operands into it.
    /// The operands vector is moved and must not be reused after this call.
    /// @param[in] opCode opcode of the Instruction
    /// @param[in] operands operands of the instruction, ownership is moved.
    /// @return An operand pointing the newly created Instruction
    Operand EmplaceInstructionNonUnique(spv::Op opCode, std::vector<Operand> operands);

    /// Emplace an Instruction into the SPIR-V module.
    /// Accepts instruction operands as separate arguments.
    /// @param[in] opCode opcode of the Instruction
    /// @param[in] operandArgs operands of the Instruction
    /// @return An operand pointing the newly created Instruction
    template <
        typename... OperandArgs,
        std::enable_if_t<(sizeof...(OperandArgs) > 0 && (... && std::is_constructible<Operand, OperandArgs&&>::value)),
                         int> = 0>
    Operand EmplaceInstructionNonUnique(spv::Op opCode, OperandArgs&&... operandArgs)
    {
        std::vector<Operand> operands;
        operands.reserve(sizeof...(OperandArgs));
        (operands.emplace_back(std::forward<OperandArgs>(operandArgs)), ...);
        return EmplaceInstructionNonUnique(opCode, std::move(operands));
    }

    /// Emplace an Instruction with no operands into the SPIR-V module.
    /// @param[in] opCode opcode of the Instruction
    /// @return An operand pointing the newly created Instruction
    Operand EmplaceInstructionNonUnique(spv::Op opCode)
    {
        return EmplaceInstructionNonUnique(opCode, std::vector<Operand>{});
    }

    /// Emplace an error instruction into the SPIR-V module.
    /// The error instruction carries an error code and message, and causes
    /// WriteToBinary() to return an empty vector instead of emitting output.
    /// @param[in] error the error code
    /// @param[in] message human-readable error description
    /// @return A ResId pointing to the error instruction
    const Instruction* EmplaceError(uint8_t error, const std::string& message);

    using InstructionSet = std::multiset<Instruction, InstructionOrderingFn>;
    using InstructionIterator = InstructionSet::const_iterator;
    using InstructionRange = std::pair<InstructionIterator, InstructionIterator>;

    /// Get all Instructions of a given opCode from the Module.
    /// Requires the module ordering to keep same-opcode instructions contiguous.
    /// @param opCode opCode to match
    /// @return An iterator range of those Instructions
    InstructionRange GetInstructionsOfType(const spv::Op opCode) const
    {
        auto begin = m_SPIRVGraph.begin();
        auto end = m_SPIRVGraph.end();

        // Find the first instruction with a matching opcode
        auto lower = std::find_if(begin, end, [&](const Instruction& instr) { return instr.GetOpCode() == opCode; });

        if (lower == end)
        {
            // No matching instruction found
            return {end, end};
        }

        // Finds the first instruction after the matching block (with a different opcode)
        auto upper = std::find_if(lower, end, [&](const Instruction& instr) { return instr.GetOpCode() != opCode; });

        // Returns a range of all instructions with the given opcode
        return {lower, upper};
    }

    /// Get spirv graph, containing all Instructions in the module
    const InstructionSet& GetSpirvGraph() const { return m_SPIRVGraph; }

    /// Get the placement query function used by this module.
    /// Returns the policy's GetPlacement if a custom policy was provided,
    /// otherwise falls back to the global tfsc::spirv::GetPlacement.
    const InstructionPlacementQueryFn& GetPlacementQuery() const { return m_GetPlacement; }

    private:
    uint32_t m_ResId = 1;
    InstructionSet m_SPIRVGraph;
    InstructionPlacementQueryFn m_GetPlacement;
};

/// Operand Instance used to specify the position of an Instructions ResId
static const auto RESID = Operand{0u, RES_ID};

} // namespace tfsc::spirv
