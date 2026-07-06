//
// Copyright © 2024-2026 Arm Ltd and Contributors. All rights reserved.
// SPDX-License-Identifier: Apache-2.0
//

#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace tfsc
{

namespace spirv
{
class Module;
class Instruction;
} // namespace spirv

/// Error codes reported through error ResIds.
/// When an operation fails, the returned ResId points to an error instruction
/// that carries the error code and a human-readable message.
/// Use CheckError() and GetErrorMsg() to inspect error ResIds.
enum class TFSCError : uint8_t
{
    Success = 0,
    InvalidModel,
    UnsupportedOp,
    UnsupportedType,
    InvalidTensor,
    MissingAttribute,
    InvalidAttribute,
    SpirvBuildFail,
    InternalError,
    NotImplemented,
};

/// Check whether a ResId represents an error.
/// @param resId the ResId to check
/// @return true if the ResId points to an error instruction
bool IsError(const spirv::Instruction* resId);

/// Get the error code from an error ResId.
/// @param resId the ResId to check
/// @return the TFSCError code, or TFSCError::Success if not an error
TFSCError CheckError(const spirv::Instruction* resId);

/// Get the error message from an error ResId.
/// @param resId the ResId to check
/// @return the error message string, or empty string if not an error
std::string GetErrorMsg(const spirv::Instruction* resId);

/// Preferred entry point for standard TFSC module construction.
/// Creates a Module configured with the TOSA instruction ordering policy and
/// the baseline SPIR-V capabilities and memory model required by TFSC.
/// Graph construction/finalization adds graph-specific capabilities and extensions as required.
/// @return shared pointer of the Module
std::shared_ptr<spirv::Module> CreateModule();

/// Write the Module to a binary representation of SPIR-V.
/// If the module contains any error instructions, returns an empty vector.
/// @param module the SPIR-V Module
/// @return uint32_t binary SPIR-V vector, or empty if errors exist
std::vector<uint32_t> WriteToBinary(const std::shared_ptr<spirv::Module>& module);

} // namespace tfsc
