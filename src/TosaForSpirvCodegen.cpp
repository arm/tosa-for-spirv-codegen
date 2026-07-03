//
// Copyright © 2024-2026 Arm Ltd and Contributors. All rights reserved.
// SPDX-License-Identifier: Apache-2.0
//

#include <InstructionPlacement.hpp>
#include <Module.hpp>
#include <TosaForSpirvCodegen.hpp>
#include <TosaInstructionOrderingPolicy.hpp>

#include <algorithm>
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <memory>
#include <set>
#include <string>
#include <vector>

namespace tfsc
{
using namespace spv;
using namespace spirv;

// C++17 doesn't support enum using declarations; use fully qualified enum values directly.

bool IsError(const Instruction* resId) { return resId != nullptr && resId->GetOpCode() == OpError; }

TFSCError CheckError(const Instruction* resId)
{
    if (!IsError(resId))
    {
        return TFSCError::Success;
    }
    return static_cast<TFSCError>(resId->m_Operands[0].m_LiteralWord);
}

std::string GetErrorMsg(const Instruction* resId)
{
    if (!IsError(resId))
    {
        return {};
    }
    if (resId->m_Operands.size() > 1 && resId->m_Operands[1].m_Type == LITERAL_STRING)
    {
        return *resId->m_Operands[1].m_LiteralStr;
    }
    return {};
}

std::shared_ptr<Module> CreateModule(TOSAVersion version)
{
    static_cast<void>(version); // Reserved for future version-specific configuration

    auto module = std::make_shared<Module>(TosaInstructionOrderingPolicy{});

    // Capabilities
    constexpr uint32_t capabilities[] = {
        static_cast<uint32_t>(Capability::CapabilityVulkanMemoryModel),
        static_cast<uint32_t>(Capability::CapabilityShader),
        static_cast<uint32_t>(Capability::CapabilityInt8),
        static_cast<uint32_t>(Capability::CapabilityInt16),
        static_cast<uint32_t>(Capability::CapabilityInt64),
        static_cast<uint32_t>(Capability::CapabilityFloat16),
        static_cast<uint32_t>(Capability::CapabilityBFloat16TypeKHR),
        static_cast<uint32_t>(Capability::CapabilityGraphARM),
        static_cast<uint32_t>(Capability::CapabilityTensorsARM),
        static_cast<uint32_t>(Capability::CapabilityReplicatedCompositesEXT),
    };
    for (const auto cap : capabilities)
    {
        module->EmplaceInstruction(Op::OpCapability, {Operand{cap}});
    }

    // Extensions
    constexpr const char* extensions[] = {
        "SPV_ARM_graph", "SPV_ARM_tensors", "SPV_EXT_replicated_composites", "SPV_KHR_bfloat16"};
    for (const auto* ext : extensions)
    {
        module->EmplaceInstruction(Op::OpExtension, {Operand{ext}});
    }

    const std::string versionStr = "TOSA.001000.1";
    module->EmplaceInstruction(Op::OpExtInstImport, {RESID, Operand{versionStr}});

    module->EmplaceInstruction(Op::OpMemoryModel,
                               {Operand{static_cast<uint32_t>(AddressingModel::AddressingModelLogical)},
                                Operand{static_cast<uint32_t>(MemoryModel::MemoryModelVulkan)}});

    return module;
}

namespace
{

constexpr uint32_t GetMinorVersion()
{
    switch (Version)
    {
        case 0x00010000: return 0;
        case 0x00010100: return 1;
        case 0x00010200: return 2;
        case 0x00010300: return 3;
        case 0x00010400: return 4;
        case 0x00010500: return 5;
        case 0x00010600: return 6;
        default: return 0; // Unreachable: Version is a compile-time constant from spirv.hpp11
    }
}

void WriteOperand(const Operand& operand, std::vector<uint32_t>& binary)
{
    switch (operand.m_Type)
    {
        case LITERAL_STRING:
        {
            const auto* str = operand.m_LiteralStr;
            const char* data = str->c_str();
            const size_t numWords = str->size() / 4;

            for (size_t idx = 0; idx < numWords; ++idx)
            {
                binary.push_back(*reinterpret_cast<const uint32_t*>(&data[4 * idx]));
            }

            const uint32_t remainder = str->size() % 4;
            uint32_t lastWord = 0;
            if (remainder)
            {
                for (size_t idx = 0; idx < remainder; ++idx)
                {
                    lastWord |= static_cast<uint32_t>(data[4 * numWords + idx]) << (8 * idx);
                }
            }

            binary.push_back(lastWord);
            break;
        }
        case RES_ID:
        case LITERAL_WORD:
        {
            binary.push_back(operand.m_LiteralWord);
            break;
        }
        case INSTRUCTION_POINTER:
        {
            for (const Operand& instructionOperand : operand.m_InstructionPtr->m_Operands)
            {
                if (instructionOperand.m_Type == RES_ID)
                {
                    WriteOperand(instructionOperand, binary);
                    break;
                }
            }
            break;
        }
        default:
        {
            break;
        }
    }
}

void WriteInstruction(const Instruction& instruction, std::vector<uint32_t>& binary)
{
    uint32_t word = static_cast<uint32_t>(instruction.GetOpCode());
    word |= instruction.m_WordCount << 16;
    binary.push_back(word);
    for (const Operand& operand : instruction.m_Operands)
    {
        WriteOperand(operand, binary);
    }
}

/// Iterative depth-first write of an instruction and its INSTRUCTION_POINTER
/// dependencies.  Dependencies are emitted before the instructions that
/// reference them.
///
/// Uses an explicit stack on the heap instead of the call stack, because
/// OpExtInst chains can be as deep as the model's operator graph — too deep
/// for small embedded stacks.
void WriteInstructionRecursive(const Instruction& instruction,
                               std::vector<uint32_t>& binary,
                               std::set<unsigned int>& visited)
{
    // Each frame tracks the instruction and how far we've progressed through
    // its operand list.  When all operands have been visited we emit the
    // instruction itself (post-order).
    struct Frame
    {
        const Instruction* inst;
        size_t nextOperand; // index of the next operand to inspect
    };

    std::vector<Frame> stack;

    const auto rootResId = GetResId(instruction);
    if (visited.count(rootResId))
    {
        return;
    }
    visited.emplace(rootResId);
    stack.push_back({&instruction, 0});

    while (!stack.empty())
    {
        Frame& frame = stack.back();
        const auto& operands = frame.inst->m_Operands;

        // Look for the next INSTRUCTION_POINTER operand that hasn't been
        // visited yet.  If we find one, push it and come back later.
        bool pushedChild = false;
        while (frame.nextOperand < operands.size())
        {
            const Operand& op = operands[frame.nextOperand];
            ++frame.nextOperand;

            if (op.m_Type == INSTRUCTION_POINTER)
            {
                const auto childResId = GetResId(*op.m_InstructionPtr);
                if (visited.find(childResId) == visited.end())
                {
                    visited.emplace(childResId);
                    stack.push_back({op.m_InstructionPtr, 0});
                    pushedChild = true;
                    break;
                }
            }
        }

        if (!pushedChild)
        {
            // All dependencies have been written — emit this instruction.
            WriteInstruction(*frame.inst, binary);
            stack.pop_back();
        }
    }
}

} // anonymous namespace

std::vector<uint32_t> WriteToBinary(const std::shared_ptr<Module>& module)
{
    // Check for error instructions before writing anything.
    const auto& spirv = module->GetSpirvGraph();
    const auto errors = module->GetInstructionsOfType(OpError);
    if (errors.first != errors.second)
    {
        return {};
    }

    std::vector<uint32_t> binary;
    const auto& getPlacement = module->GetPlacementQuery();
    std::set<unsigned int> visited;

    // --- Header ---
    binary.push_back(static_cast<uint32_t>(MagicNumber));
    const uint32_t version = (1 << 16) | (GetMinorVersion() << 8);
    binary.push_back(version);

    // Use the ARM vendor ID, which is 5.
    // This is defined in SPIRV-Headers/include/spirv/spir-v.xml
    constexpr uint32_t vendor = 5 << 16;
    binary.push_back(vendor);

    uint32_t bound = 1;
    for (const Instruction& inst : spirv)
    {
        const auto resId = GetResId(inst);
        if (resId >= bound)
        {
            bound = resId + 1;
        }
    }
    binary.push_back(bound);
    // Output the schema (reserved for use and must be 0)
    binary.push_back(0);

    // --- Emit instructions ---
    // The multiset is already sorted by the ordering policy (segment →
    // segmentOrder → custom → operands). We walk it front-to-back, grouping
    // contiguous runs of the same opcode. For each group we consult the
    // placement flags to decide how to emit:
    // how to emit:
    //
    //   RecursiveWrite  — emit via WriteInstructionRecursive, which depth-first
    //                     writes any INSTRUCTION_POINTER dependencies before the
    //                     instruction itself.  Already-visited dependencies are
    //                     skipped, so consumer instructions that appear later
    //                     will find their deps already in the binary.
    //   SortByResId     — re-sort the group by result-id before emitting, since
    //                     result-ids are only assigned at insertion time and the
    //                     ordering policy cannot sort by them.
    //   (default)       — write directly, skip if already visited.

    auto it = spirv.begin();
    while (it != spirv.end())
    {
        const auto opcode = it->GetOpCode();
        const auto placement = getPlacement(opcode);

        // Find the end of this opcode's contiguous run
        auto groupEnd = it;
        while (groupEnd != spirv.end() && groupEnd->GetOpCode() == opcode)
        {
            ++groupEnd;
        }

        // Collect the group into a vector so we can optionally re-sort
        std::vector<const Instruction*> group;
        for (auto gi = it; gi != groupEnd; ++gi)
        {
            group.push_back(&(*gi));
        }

        // SortByResId: re-order this group by assigned result-id
        if (placement.flags & EmissionFlags::SortByResId)
        {
            std::sort(group.begin(), group.end(), [](const Instruction* lhs, const Instruction* rhs) {
                return GetResId(*lhs) < GetResId(*rhs);
            });
        }

        for (const Instruction* inst : group)
        {
            if (placement.flags & EmissionFlags::RecursiveWrite)
            {
                const auto resId = GetResId(*inst);
                // RecursiveWrite instructions without a result-id are only
                // emitted when pulled in as a dependency of another instruction.
                // If nothing references them, they are dead code and are dropped.
                if (resId == 0)
                {
                    continue;
                }
                WriteInstructionRecursive(*inst, binary, visited);
                visited.emplace(resId);
                continue;
            }

            const auto resId = GetResId(*inst);
            if (resId == 0)
            {
                // Instructions without a result-id (e.g. OpCapability, OpMemoryModel)
                WriteInstruction(*inst, binary);
                continue;
            }
            if (visited.find(resId) == visited.end())
            {
                WriteInstruction(*inst, binary);
                visited.emplace(resId);
            }
        }

        it = groupEnd;
    }

    return binary;
}

} // namespace tfsc
