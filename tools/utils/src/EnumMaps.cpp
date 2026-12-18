//
// Copyright © 2025-2026 Arm Ltd and Contributors. All rights reserved.
// SPDX-License-Identifier: Apache-2.0
//

#include "EnumMaps.hpp"

#include <Instruction.hpp>
#include <Operand.hpp>
#include <sstream>
#include <stdexcept>
#include <string>
#include <unordered_map>

namespace
{

const std::unordered_map<std::string, spv::Op>& GetInstructionMap()
{
    static const auto mapInstance = []() {
        std::unordered_map<std::string, spv::Op> tmp;
        tmp.reserve(29);
        tmp.emplace("OpCapability", spv::Op::OpCapability);
        tmp.emplace("OpExtension", spv::Op::OpExtension);
        tmp.emplace("OpMemoryModel", spv::Op::OpMemoryModel);
        tmp.emplace("OpTypeInt", spv::Op::OpTypeInt);
        tmp.emplace("OpTypeFloat", spv::Op::OpTypeFloat);
        tmp.emplace("OpTypeBool", spv::Op::OpTypeBool);
        tmp.emplace("OpConstantTrue", spv::Op::OpConstantTrue);
        tmp.emplace("OpConstantFalse", spv::Op::OpConstantFalse);
        tmp.emplace("OpConstant", spv::Op::OpConstant);
        tmp.emplace("OpConstantComposite", spv::Op::OpConstantComposite);
        tmp.emplace("OpConstantNull", spv::Op::OpConstantNull);
        tmp.emplace("OpConstantCompositeReplicateEXT", spv::Op::OpConstantCompositeReplicateEXT);
        tmp.emplace("OpTypeArray", spv::Op::OpTypeArray);
        tmp.emplace("OpTypeTensorARM", spv::Op::OpTypeTensorARM);
        tmp.emplace("OpTypeStruct", spv::Op::OpTypeStruct);
        tmp.emplace("OpExtInst", spv::Op::OpExtInst);
        tmp.emplace("OpCompositeExtract", spv::Op::OpCompositeExtract);
        tmp.emplace("OpTypeGraphARM", spv::Op::OpTypeGraphARM);
        tmp.emplace("OpExtInstImport", spv::Op::OpExtInstImport);
        tmp.emplace("OpString", spv::Op::OpString);
        tmp.emplace("OpGraphInputARM", spv::Op::OpGraphInputARM);
        tmp.emplace("OpGraphSetOutputARM", spv::Op::OpGraphSetOutputARM);
        tmp.emplace("OpGraphARM", spv::Op::OpGraphARM);
        tmp.emplace("OpTypePointer", spv::Op::OpTypePointer);
        tmp.emplace("OpVariable", spv::Op::OpVariable);
        tmp.emplace("OpDecorate", spv::Op::OpDecorate);
        tmp.emplace("OpGraphEntryPointARM", spv::Op::OpGraphEntryPointARM);
        tmp.emplace("OpGraphEndARM", spv::Op::OpGraphEndARM);
        tmp.emplace("OpGraphConstantARM", spv::Op::OpGraphConstantARM);
        tmp.emplace("OpName", spv::Op::OpName);
        return tmp;
    }();
    return mapInstance;
}

const std::unordered_map<std::string, TOSAInstructions>& GetTosaInstructionsMap()
{
    static const auto mapInstance = []() {
        std::unordered_map<std::string, TOSAInstructions> tmp;
        tmp.reserve(66);
        tmp.emplace("ARGMAX", TOSAARGMAX);
        tmp.emplace("AVG_POOL2D", TOSAAVG_POOL2D);
        tmp.emplace("CONV2D", TOSACONV2D);
        tmp.emplace("CONV3D", TOSACONV3D);
        tmp.emplace("DEPTHWISE_CONV2D", TOSADEPTHWISE_CONV2D);
        tmp.emplace("FFT2D", TOSAFFT2D);
        tmp.emplace("MATMUL", TOSAMATMUL);
        tmp.emplace("MAX_POOL2D", TOSAMAX_POOL2D);
        tmp.emplace("RFFT2D", TOSARFFT2D);
        tmp.emplace("TRANSPOSE_CONV2D", TOSATRANSPOSE_CONV2D);
        tmp.emplace("CLAMP", TOSACLAMP);
        tmp.emplace("ERF", TOSAERF);
        tmp.emplace("SIGMOID", TOSASIGMOID);
        tmp.emplace("TANH", TOSATANH);
        tmp.emplace("ADD", TOSAADD);
        tmp.emplace("ARITHMETIC_RIGHT_SHIFT", TOSAARITHMETIC_RIGHT_SHIFT);
        tmp.emplace("BITWISE_AND", TOSABITWISE_AND);
        tmp.emplace("BITWISE_OR", TOSABITWISE_OR);
        tmp.emplace("BITWISE_XOR", TOSABITWISE_XOR);
        tmp.emplace("INTDIV", TOSAINTDIV);
        tmp.emplace("LOGICAL_AND", TOSALOGICAL_AND);
        tmp.emplace("LOGICAL_LEFT_SHIFT", TOSALOGICAL_LEFT_SHIFT);
        tmp.emplace("LOGICAL_RIGHT_SHIFT", TOSALOGICAL_RIGHT_SHIFT);
        tmp.emplace("LOGICAL_OR", TOSALOGICAL_OR);
        tmp.emplace("LOGICAL_XOR", TOSALOGICAL_XOR);
        tmp.emplace("MAXIMUM", TOSAMAXIMUM);
        tmp.emplace("MINIMUM", TOSAMINIMUM);
        tmp.emplace("MUL", TOSAMUL);
        tmp.emplace("POW", TOSAPOW);
        tmp.emplace("SUB", TOSASUB);
        tmp.emplace("TABLE", TOSATABLE);
        tmp.emplace("ABS", TOSAABS);
        tmp.emplace("BITWISE_NOT", TOSABITWISE_NOT);
        tmp.emplace("CEIL", TOSACEIL);
        tmp.emplace("CLZ", TOSACLZ);
        tmp.emplace("COS", TOSACOS);
        tmp.emplace("EXP", TOSAEXP);
        tmp.emplace("FLOOR", TOSAFLOOR);
        tmp.emplace("LOG", TOSALOG);
        tmp.emplace("LOGICAL_NOT", TOSALOGICAL_NOT);
        tmp.emplace("NEGATE", TOSANEGATE);
        tmp.emplace("RECIPROCAL", TOSARECIPROCAL);
        tmp.emplace("RSQRT", TOSARSQRT);
        tmp.emplace("SIN", TOSASIN);
        tmp.emplace("SELECT", TOSASELECT);
        tmp.emplace("EQUAL", TOSAEQUAL);
        tmp.emplace("GREATER", TOSAGREATER);
        tmp.emplace("GREATER_EQUAL", TOSAGREATER_EQUAL);
        tmp.emplace("REDUCE_ALL", TOSAREDUCE_ALL);
        tmp.emplace("REDUCE_ANY", TOSAREDUCE_ANY);
        tmp.emplace("REDUCE_MAX", TOSAREDUCE_MAX);
        tmp.emplace("REDUCE_MIN", TOSAREDUCE_MIN);
        tmp.emplace("REDUCE_PRODUCT", TOSAREDUCE_PRODUCT);
        tmp.emplace("REDUCE_SUM", TOSAREDUCE_SUM);
        tmp.emplace("CONCAT", TOSACONCAT);
        tmp.emplace("PAD", TOSAPAD);
        tmp.emplace("RESHAPE", TOSARESHAPE);
        tmp.emplace("REVERSE", TOSAREVERSE);
        tmp.emplace("SLICE", TOSASLICE);
        tmp.emplace("TILE", TOSATILE);
        tmp.emplace("TRANSPOSE", TOSATRANSPOSE);
        tmp.emplace("GATHER", TOSAGATHER);
        tmp.emplace("SCATTER", TOSASCATTER);
        tmp.emplace("RESIZE", TOSARESIZE);
        tmp.emplace("CAST", TOSACAST);
        tmp.emplace("RESCALE", TOSARESCALE);
        return tmp;
    }();
    return mapInstance;
}

const std::unordered_map<std::string, spv::Capability>& GetCapabilityMap()
{
    static const auto mapInstance = []() {
        std::unordered_map<std::string, spv::Capability> tmp;
        tmp.reserve(12);
        tmp.emplace("VulkanMemoryModel", spv::Capability::CapabilityVulkanMemoryModel);
        tmp.emplace("Shader", spv::Capability::CapabilityShader);
        tmp.emplace("Int8", spv::Capability::CapabilityInt8);
        tmp.emplace("Int16", spv::Capability::CapabilityInt16);
        tmp.emplace("Float8EXT", spv::Capability::CapabilityFloat8EXT);
        tmp.emplace("Float16", spv::Capability::CapabilityFloat16);
        tmp.emplace("BFloat16TypeKHR", spv::Capability::CapabilityBFloat16TypeKHR);
        tmp.emplace("Int64", spv::Capability::CapabilityInt64);
        tmp.emplace("GraphARM", spv::Capability::CapabilityGraphARM);
        tmp.emplace("TensorsARM", spv::Capability::CapabilityTensorsARM);
        tmp.emplace("Matrix", spv::Capability::CapabilityMatrix);
        tmp.emplace("ReplicatedCompositesEXT", spv::Capability::CapabilityReplicatedCompositesEXT);
        return tmp;
    }();
    return mapInstance;
}

const std::unordered_map<spv::Op, std::string>& GetOpToStringMap()
{
    static const auto mapInstance = []() {
        std::unordered_map<spv::Op, std::string> tmp;
        tmp.reserve(29);
        tmp.emplace(spv::Op::OpCapability, "OpCapability");
        tmp.emplace(spv::Op::OpExtension, "OpExtension");
        tmp.emplace(spv::Op::OpMemoryModel, "OpMemoryModel");
        tmp.emplace(spv::Op::OpTypeInt, "OpTypeInt");
        tmp.emplace(spv::Op::OpTypeFloat, "OpTypeFloat");
        tmp.emplace(spv::Op::OpTypeBool, "OpTypeBool");
        tmp.emplace(spv::Op::OpConstantTrue, "OpConstantTrue");
        tmp.emplace(spv::Op::OpConstantFalse, "OpConstantFalse");
        tmp.emplace(spv::Op::OpConstant, "OpConstant");
        tmp.emplace(spv::Op::OpConstantComposite, "OpConstantComposite");
        tmp.emplace(spv::Op::OpConstantNull, "OpConstantNull");
        tmp.emplace(spv::Op::OpConstantCompositeReplicateEXT, "OpConstantCompositeReplicateEXT");
        tmp.emplace(spv::Op::OpTypeArray, "OpTypeArray");
        tmp.emplace(spv::Op::OpTypeTensorARM, "OpTypeTensorARM");
        tmp.emplace(spv::Op::OpTypeStruct, "OpTypeStruct");
        tmp.emplace(spv::Op::OpExtInst, "OpExtInst");
        tmp.emplace(spv::Op::OpCompositeExtract, "OpCompositeExtract");
        tmp.emplace(spv::Op::OpTypeGraphARM, "OpTypeGraphARM");
        tmp.emplace(spv::Op::OpExtInstImport, "OpExtInstImport");
        tmp.emplace(spv::Op::OpString, "OpString");
        tmp.emplace(spv::Op::OpGraphInputARM, "OpGraphInputARM");
        tmp.emplace(spv::Op::OpGraphSetOutputARM, "OpGraphSetOutputARM");
        tmp.emplace(spv::Op::OpGraphARM, "OpGraphARM");
        tmp.emplace(spv::Op::OpTypePointer, "OpTypePointer");
        tmp.emplace(spv::Op::OpVariable, "OpVariable");
        tmp.emplace(spv::Op::OpDecorate, "OpDecorate");
        tmp.emplace(spv::Op::OpGraphEntryPointARM, "OpGraphEntryPointARM");
        tmp.emplace(spv::Op::OpGraphEndARM, "OpGraphEndARM");
        tmp.emplace(spv::Op::OpName, "OpName");
        tmp.emplace(spv::Op::OpGraphConstantARM, "OpGraphConstantARM");
        return tmp;
    }();
    return mapInstance;
}

} // namespace

spv::Op GetOpEnum(const std::string& instruction)
{
    const auto& instructionMap = GetInstructionMap();

    // Look up the instruction in the map.
    if (const auto it = instructionMap.find(instruction); it != instructionMap.end())
    {
        return it->second;
    }
    // If not found, throw an exception.
    throw std::invalid_argument("Unsupported instruction: " + instruction);
}

TOSAInstructions GetTosaOpEnum(const std::string& instruction)
{
    const auto& tosaInstructionsMap = GetTosaInstructionsMap();
    if (const auto it = tosaInstructionsMap.find(instruction); it != tosaInstructionsMap.end())
    {
        return it->second;
    }
    throw std::invalid_argument("Unsupported instruction: " + instruction);
}

tfsc::tosa::OperatorEnum GetOperatorEnum(TOSAInstructions instructionType)
{
    // OPERATOR ENUM MAP SECTION BEGIN
    switch (instructionType)
    {
        case TOSAARGMAX: return tfsc::tosa::OperatorEnum::ArgMax;
        case TOSAAVG_POOL2D: return tfsc::tosa::OperatorEnum::AvgPool2d;
        case TOSACONV2D: return tfsc::tosa::OperatorEnum::Conv2d;
        case TOSACONV3D: return tfsc::tosa::OperatorEnum::Conv3d;
        case TOSADEPTHWISE_CONV2D: return tfsc::tosa::OperatorEnum::DepthwiseConv2d;
        case TOSAFFT2D: return tfsc::tosa::OperatorEnum::Fft2d;
        case TOSAMATMUL: return tfsc::tosa::OperatorEnum::Matmul;
        case TOSAMAX_POOL2D: return tfsc::tosa::OperatorEnum::MaxPool2d;
        case TOSARFFT2D: return tfsc::tosa::OperatorEnum::Rfft2d;
        case TOSATRANSPOSE_CONV2D: return tfsc::tosa::OperatorEnum::TransposeConv2d;
        case TOSACLAMP: return tfsc::tosa::OperatorEnum::Clamp;
        case TOSAERF: return tfsc::tosa::OperatorEnum::Erf;
        case TOSASIGMOID: return tfsc::tosa::OperatorEnum::Sigmoid;
        case TOSATANH: return tfsc::tosa::OperatorEnum::Tanh;
        case TOSAADD: return tfsc::tosa::OperatorEnum::Add;
        case TOSAARITHMETIC_RIGHT_SHIFT: return tfsc::tosa::OperatorEnum::ArithmeticRightShift;
        case TOSABITWISE_AND: return tfsc::tosa::OperatorEnum::BitwiseAnd;
        case TOSABITWISE_OR: return tfsc::tosa::OperatorEnum::BitwiseOr;
        case TOSABITWISE_XOR: return tfsc::tosa::OperatorEnum::BitwiseXor;
        case TOSAINTDIV: return tfsc::tosa::OperatorEnum::IntDiv;
        case TOSALOGICAL_AND: return tfsc::tosa::OperatorEnum::LogicalAnd;
        case TOSALOGICAL_LEFT_SHIFT: return tfsc::tosa::OperatorEnum::LogicalLeftShift;
        case TOSALOGICAL_RIGHT_SHIFT: return tfsc::tosa::OperatorEnum::LogicalRightShift;
        case TOSALOGICAL_OR: return tfsc::tosa::OperatorEnum::LogicalOr;
        case TOSALOGICAL_XOR: return tfsc::tosa::OperatorEnum::LogicalXor;
        case TOSAMAXIMUM: return tfsc::tosa::OperatorEnum::Maximum;
        case TOSAMINIMUM: return tfsc::tosa::OperatorEnum::Minimum;
        case TOSAMUL: return tfsc::tosa::OperatorEnum::Mul;
        case TOSAPOW: return tfsc::tosa::OperatorEnum::Pow;
        case TOSASUB: return tfsc::tosa::OperatorEnum::Sub;
        case TOSATABLE: return tfsc::tosa::OperatorEnum::Table;
        case TOSAABS: return tfsc::tosa::OperatorEnum::Abs;
        case TOSABITWISE_NOT: return tfsc::tosa::OperatorEnum::BitwiseNot;
        case TOSACEIL: return tfsc::tosa::OperatorEnum::Ceil;
        case TOSACLZ: return tfsc::tosa::OperatorEnum::Clz;
        case TOSACOS: return tfsc::tosa::OperatorEnum::Cos;
        case TOSAEXP: return tfsc::tosa::OperatorEnum::Exp;
        case TOSAFLOOR: return tfsc::tosa::OperatorEnum::Floor;
        case TOSALOG: return tfsc::tosa::OperatorEnum::Log;
        case TOSALOGICAL_NOT: return tfsc::tosa::OperatorEnum::LogicalNot;
        case TOSANEGATE: return tfsc::tosa::OperatorEnum::Negate;
        case TOSARECIPROCAL: return tfsc::tosa::OperatorEnum::Reciprocal;
        case TOSARSQRT: return tfsc::tosa::OperatorEnum::Rsqrt;
        case TOSASIN: return tfsc::tosa::OperatorEnum::Sin;
        case TOSASELECT: return tfsc::tosa::OperatorEnum::Select;
        case TOSAEQUAL: return tfsc::tosa::OperatorEnum::Equal;
        case TOSAGREATER: return tfsc::tosa::OperatorEnum::Greater;
        case TOSAGREATER_EQUAL: return tfsc::tosa::OperatorEnum::GreaterEqual;
        case TOSAREDUCE_ALL: return tfsc::tosa::OperatorEnum::ReduceAll;
        case TOSAREDUCE_ANY: return tfsc::tosa::OperatorEnum::ReduceAny;
        case TOSAREDUCE_MAX: return tfsc::tosa::OperatorEnum::ReduceMax;
        case TOSAREDUCE_MIN: return tfsc::tosa::OperatorEnum::ReduceMin;
        case TOSAREDUCE_PRODUCT: return tfsc::tosa::OperatorEnum::ReduceProduct;
        case TOSAREDUCE_SUM: return tfsc::tosa::OperatorEnum::ReduceSum;
        case TOSACONCAT: return tfsc::tosa::OperatorEnum::Concat;
        case TOSAPAD: return tfsc::tosa::OperatorEnum::Pad;
        case TOSARESHAPE: return tfsc::tosa::OperatorEnum::Reshape;
        case TOSAREVERSE: return tfsc::tosa::OperatorEnum::Reverse;
        case TOSASLICE: return tfsc::tosa::OperatorEnum::Slice;
        case TOSATILE: return tfsc::tosa::OperatorEnum::Tile;
        case TOSATRANSPOSE: return tfsc::tosa::OperatorEnum::Transpose;
        case TOSAGATHER: return tfsc::tosa::OperatorEnum::Gather;
        case TOSASCATTER: return tfsc::tosa::OperatorEnum::Scatter;
        case TOSARESIZE: return tfsc::tosa::OperatorEnum::Resize;
        case TOSACAST: return tfsc::tosa::OperatorEnum::Cast;
        case TOSARESCALE: return tfsc::tosa::OperatorEnum::Rescale;
        // OPERATOR ENUM MAP SECTION END
        default: throw std::invalid_argument("Invalid TOSAInstruction");
    }
}

spv::Capability GetCapabilityEnum(const std::string& instruction)
{
    const auto& capabilityMap = GetCapabilityMap();

    if (const auto it = capabilityMap.find(instruction); it != capabilityMap.end())
    {
        return it->second;
    }
    throw std::invalid_argument("Unsupported capability: " + instruction);
}

unsigned int GetResultIdPosition(const spv::Op op)
{
    switch (op)
    {
        case spv::Op::OpTypeInt:
        case spv::Op::OpTypeFloat:
        case spv::Op::OpTypeBool:
        case spv::Op::OpTypeArray:
        case spv::Op::OpTypeStruct:
        case spv::Op::OpTypeTensorARM:
        case spv::Op::OpTypePointer:
        case spv::Op::OpTypeGraphARM:
        case spv::Op::OpString:
        case spv::Op::OpExtInstImport: return 0;
        case spv::Op::OpConstant:
        case spv::Op::OpConstantTrue:
        case spv::Op::OpConstantFalse:
        case spv::Op::OpConstantNull:
        case spv::Op::OpConstantComposite:
        case spv::Op::OpCompositeExtract:
        case spv::Op::OpVariable:
        case spv::Op::OpGraphInputARM:
        case spv::Op::OpExtInst:
        case spv::Op::OpGraphARM:
        case spv::Op::OpConstantCompositeReplicateEXT:
        case spv::Op::OpGraphConstantARM: return 1;

        // Instructions that do not produce a result id.
        case spv::Op::OpMemoryModel:
        case spv::Op::OpDecorate:
        case spv::Op::OpGraphEntryPointARM:
        case spv::Op::OpGraphSetOutputARM:
        case spv::Op::OpGraphEndARM:
        default:
        {
            std::ostringstream oss;
            oss << "Opcode " << static_cast<unsigned int>(op) << " does not produce a result id.";
            throw std::runtime_error(oss.str());
        }
    }
}

std::string OpToString(const spv::Op op)
{
    const auto& opToString = GetOpToStringMap();

    if (const auto it = opToString.find(op); it != opToString.end())
    {
        return it->second;
    }
    std::string er = "GetOpString::Unsupported op enum value: " + std::to_string(static_cast<unsigned>(op));
    throw std::invalid_argument(er);
}

unsigned int GetResId(const tfsc::spirv::Instruction& instruction)
{
    for (const auto& operand : instruction.m_Operands)
    {
        if (operand.m_Type == tfsc::spirv::RES_ID)
        {
            return operand.m_LiteralWord;
        }
    }
    return 0;
}
