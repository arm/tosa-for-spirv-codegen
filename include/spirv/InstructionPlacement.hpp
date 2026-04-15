//
// Copyright © 2025-2026 Arm Ltd and Contributors. All rights reserved.
// SPDX-License-Identifier: Apache-2.0
//

#pragma once

#include <cstdint>
#include <spirv/unified1/spirv.hpp>

namespace tfsc::spirv
{

/// Module segments — logical sections of a SPIR-V module.
///
/// Segments define the high-level ordering of instructions within a module.
/// The values 0–7 follow the SPIR-V spec's required layout order.
/// Values 8+ are for the type/constant/variable blob (which the spec treats
/// as one section) and ARM graph extensions.
///
/// Custom ordering policies can use any raw `uint8_t` value via the
/// `InstructionPlacement(uint8_t, uint16_t, uint32_t)` constructor — the enum
/// only names the segments used by the default placement table.
enum class ModuleSegment : uint8_t
{
    Capabilities = 0,
    Extensions = 1,
    ExtInstImports = 2,
    MemoryModel = 3,
    EntryPoints = 4,
    ExecutionModes = 5,
    DebugNames = 6,
    Annotations = 7,
    /// Types, constants, and global variables. The SPIR-V spec treats these
    /// as a single section ("all type / constant / global-variable instructions
    /// must precede function definitions"). Relative ordering within this
    /// segment is controlled by `segmentOrder`; `RecursiveWrite` ensures that
    /// dependencies are emitted before the instructions that reference them.
    TypesAndConstants = 8,
    GraphIO = 9,
    Operators = 10,
    GraphOutput = 11,
};

/// Placement metadata describing where an instruction belongs and how it is emitted.
///
/// To create placement data for a custom instruction, use one of the constructors:
/// @code
///   InstructionPlacement{ModuleSegment::Operators, 0}
///   InstructionPlacement{ModuleSegment::TypesAndConstants, 4, RecursiveWrite}
/// @endcode
struct InstructionPlacement
{
    uint8_t segment;
    uint16_t segmentOrder;
    uint32_t flags;

    /// Construct from a ModuleSegment, order, and optional flags.
    constexpr InstructionPlacement(ModuleSegment seg, uint16_t ord, uint32_t flg = 0)
        : segment(static_cast<uint8_t>(seg))
        , segmentOrder(ord)
        , flags(flg)
    {
    }

    /// Construct from a raw segment id, order, and optional flags.
    constexpr InstructionPlacement(uint8_t seg, uint16_t ord, uint32_t flg = 0)
        : segment(seg)
        , segmentOrder(ord)
        , flags(flg)
    {
    }
};

/// Flags controlling serializer behaviour for an instruction placement.
enum EmissionFlags : uint32_t
{
    /// Instruction and its operand-tree should be written recursively (depth-first)
    /// so that dependencies appear before the instruction that references them.
    RecursiveWrite = 1 << 0,
    /// Identical instructions may legally coexist. To preserve duplicates, callers
    /// must still insert them via EmplaceInstructionNonUnique().
    AllowDuplicates = 1 << 1,
    /// Sort instructions by their assigned result id during serialization.
    SortByResId = 1 << 2,
};

/// Sentinel opcode used for error instructions.
/// Uses the spv::Op enum padding value which can never be a real SPIR-V instruction.
constexpr auto OpError = static_cast<spv::Op>(0x7fffffffu);

/// Compile-time placement lookup for SPIR-V opcodes.
/// Maps each opcode to its module segment and ordering within that segment.
///
/// Emit order:
///   Capabilities → Extensions → ExtInstImports → MemoryModel → EntryPoints →
///   ExecutionModes → DebugNames → Annotations → TypesAndConstants →
///   GraphIO → Operators → GraphOutput
///
/// TypesAndConstants is a single segment because the SPIR-V spec treats types,
/// constants, and global variables as one section. `RecursiveWrite` ensures
/// that dependencies (e.g. a type referenced by a constant) are emitted first;
/// the `segmentOrder` values only control the fallback position for unreferenced
/// instructions.
constexpr InstructionPlacement GetPlacement(spv::Op opcode) noexcept
{
    switch (opcode)
    {
        // --- Segment 0: Capabilities ---
        case spv::Op::OpCapability: return {ModuleSegment::Capabilities, 0};

        // --- Segment 1: Extensions ---
        case spv::Op::OpExtension: return {ModuleSegment::Extensions, 0};

        // --- Segment 2: ExtInstImports ---
        case spv::Op::OpExtInstImport: return {ModuleSegment::ExtInstImports, 0};

        // --- Segment 3: Memory Model ---
        case spv::Op::OpMemoryModel: return {ModuleSegment::MemoryModel, 0};

        // --- Segment 4: Entry Points (standard SPIR-V only) ---
        case spv::Op::OpEntryPoint: return {ModuleSegment::EntryPoints, 0};

        // --- Segment 5: Execution Modes ---
        // Opcode order is correct (16 < 331), no explicit segmentOrder needed.
        case spv::Op::OpExecutionMode: return {ModuleSegment::ExecutionModes, 0};
        case spv::Op::OpExecutionModeId: return {ModuleSegment::ExecutionModes, 0};

        // --- Segment 6: Debug Names ---
        case spv::Op::OpString: return {ModuleSegment::DebugNames, 0};
        case spv::Op::OpSourceExtension: return {ModuleSegment::DebugNames, 1};
        case spv::Op::OpSource: return {ModuleSegment::DebugNames, 2};
        case spv::Op::OpSourceContinued: return {ModuleSegment::DebugNames, 3};
        case spv::Op::OpName: return {ModuleSegment::DebugNames, 4};
        case spv::Op::OpMemberName: return {ModuleSegment::DebugNames, 5};
        case spv::Op::OpModuleProcessed: return {ModuleSegment::DebugNames, 6};

        // --- Segment 7: Annotations / Decorations ---
        // Opcode order is correct (71 < 72 < ... < 5633), no explicit
        // segmentOrder needed.
        case spv::Op::OpDecorate: return {ModuleSegment::Annotations, 0};
        case spv::Op::OpMemberDecorate: return {ModuleSegment::Annotations, 0};
        case spv::Op::OpDecorationGroup: return {ModuleSegment::Annotations, 0};
        case spv::Op::OpGroupDecorate: return {ModuleSegment::Annotations, 0};
        case spv::Op::OpGroupMemberDecorate: return {ModuleSegment::Annotations, 0};
        case spv::Op::OpDecorateId: return {ModuleSegment::Annotations, 0};
        case spv::Op::OpDecorateString: return {ModuleSegment::Annotations, 0};
        case spv::Op::OpMemberDecorateString: return {ModuleSegment::Annotations, 0};

        // --- Segment 8: Types, Constants, and Global Variables ---
        // segmentOrder is 0 for all entries — the ordering policy uses the
        // opcode value itself as a tiebreaker (step 3), so same-opcode
        // instructions are naturally grouped together in the multiset.
        // RecursiveWrite handles define-before-use ordering at emit time.
        // OpUndef (enum value 1) is the only exception: its opcode value
        // would sort it before types, but it belongs after variables.
        case spv::Op::OpTypeVoid: return {ModuleSegment::TypesAndConstants, 0};
        case spv::Op::OpTypeBool: return {ModuleSegment::TypesAndConstants, 0};
        case spv::Op::OpTypeInt: return {ModuleSegment::TypesAndConstants, 0};
        case spv::Op::OpTypeFloat: return {ModuleSegment::TypesAndConstants, 0};
        case spv::Op::OpTypeVector: return {ModuleSegment::TypesAndConstants, 0, RecursiveWrite};
        case spv::Op::OpTypeMatrix: return {ModuleSegment::TypesAndConstants, 0, RecursiveWrite};
        case spv::Op::OpTypeImage: return {ModuleSegment::TypesAndConstants, 0, RecursiveWrite};
        case spv::Op::OpTypeSampler: return {ModuleSegment::TypesAndConstants, 0};
        case spv::Op::OpTypeSampledImage: return {ModuleSegment::TypesAndConstants, 0, RecursiveWrite};
        case spv::Op::OpTypeArray: return {ModuleSegment::TypesAndConstants, 0, RecursiveWrite};
        case spv::Op::OpTypeRuntimeArray: return {ModuleSegment::TypesAndConstants, 0, RecursiveWrite};
        case spv::Op::OpTypeStruct: return {ModuleSegment::TypesAndConstants, 0, RecursiveWrite};
        case spv::Op::OpTypeOpaque: return {ModuleSegment::TypesAndConstants, 0};
        case spv::Op::OpTypePointer: return {ModuleSegment::TypesAndConstants, 0, RecursiveWrite};
        case spv::Op::OpTypeFunction: return {ModuleSegment::TypesAndConstants, 0, RecursiveWrite};
        case spv::Op::OpTypeEvent: return {ModuleSegment::TypesAndConstants, 0};
        case spv::Op::OpTypeDeviceEvent: return {ModuleSegment::TypesAndConstants, 0};
        case spv::Op::OpTypeReserveId: return {ModuleSegment::TypesAndConstants, 0};
        case spv::Op::OpTypeQueue: return {ModuleSegment::TypesAndConstants, 0};
        case spv::Op::OpTypePipe: return {ModuleSegment::TypesAndConstants, 0};
        case spv::Op::OpTypeForwardPointer: return {ModuleSegment::TypesAndConstants, 0};
        case spv::Op::OpTypeTensorARM: return {ModuleSegment::TypesAndConstants, 0, RecursiveWrite | SortByResId};

        case spv::Op::OpConstantTrue: return {ModuleSegment::TypesAndConstants, 0, RecursiveWrite};
        case spv::Op::OpConstantFalse: return {ModuleSegment::TypesAndConstants, 0, RecursiveWrite};
        case spv::Op::OpConstant: return {ModuleSegment::TypesAndConstants, 0, RecursiveWrite};
        case spv::Op::OpConstantComposite: return {ModuleSegment::TypesAndConstants, 0, RecursiveWrite};
        case spv::Op::OpConstantSampler: return {ModuleSegment::TypesAndConstants, 0, RecursiveWrite};
        case spv::Op::OpConstantNull: return {ModuleSegment::TypesAndConstants, 0, RecursiveWrite};
        case spv::Op::OpConstantCompositeReplicateEXT: return {ModuleSegment::TypesAndConstants, 0, RecursiveWrite};
        case spv::Op::OpSpecConstantTrue: return {ModuleSegment::TypesAndConstants, 0, RecursiveWrite};
        case spv::Op::OpSpecConstantFalse: return {ModuleSegment::TypesAndConstants, 0, RecursiveWrite};
        case spv::Op::OpSpecConstant: return {ModuleSegment::TypesAndConstants, 0, RecursiveWrite};
        case spv::Op::OpSpecConstantComposite: return {ModuleSegment::TypesAndConstants, 0, RecursiveWrite};
        case spv::Op::OpSpecConstantOp: return {ModuleSegment::TypesAndConstants, 0, RecursiveWrite};

        case spv::Op::OpVariable:
            return {ModuleSegment::TypesAndConstants, 0, RecursiveWrite | AllowDuplicates | SortByResId};
        case spv::Op::OpUndef:
            return {ModuleSegment::TypesAndConstants, 1}; // opcode value 1 would sort before types

        // --- Segment 9: Graph IO & structure ---
        case spv::Op::OpGraphConstantARM: return {ModuleSegment::GraphIO, 0, RecursiveWrite};
        case spv::Op::OpTypeGraphARM: return {ModuleSegment::GraphIO, 1};
        case spv::Op::OpGraphEntryPointARM: return {ModuleSegment::GraphIO, 2};
        case spv::Op::OpGraphARM: return {ModuleSegment::GraphIO, 3};
        case spv::Op::OpGraphInputARM: return {ModuleSegment::GraphIO, 4};

        // --- Segment 10: Operators ---
        // Opcode order is correct (12 < 81 < 4191 < 4193 < 4194), no explicit
        // segmentOrder needed.
        case spv::Op::OpExtInst: return {ModuleSegment::Operators, 0, RecursiveWrite};
        case spv::Op::OpCompositeExtract: return {ModuleSegment::Operators, 0, RecursiveWrite};

        // --- Segment 11: Graph output & end ---
        // Opcode order is correct (4188 < 4192), no explicit segmentOrder needed.
        case spv::Op::OpGraphSetOutputARM: return {ModuleSegment::GraphOutput, 0};
        case spv::Op::OpGraphEndARM: return {ModuleSegment::GraphOutput, 0};

        // --- Error instructions ---
        // Sorted to the very end of the module (segment 254). WriteToBinary
        // checks for their presence before emitting any output.
        case OpError: return {254, 0, AllowDuplicates};

        // Default: put unknown opcodes at the end
        default: return {255, 0};
    }
}

} // namespace tfsc::spirv
