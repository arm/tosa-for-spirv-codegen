//
// Copyright © 2023-2026 Arm Ltd and Contributors. All rights reserved.
// SPDX-License-Identifier: Apache-2.0
//

#include <TosaForSpirvCodegen.hpp>
#include <spirv/SPIRVDefinitions.hpp>

#include <algorithm>

namespace tfsc::spirv
{

using namespace spv;
using namespace tfsc::tosa;

namespace
{
bool IsTwoWordInteger(const DataType dataType)
{
    return dataType == DataType::int48_t || dataType == DataType::int64_t;
}

size_t GetWordWidth(const DataType dataType) { return IsTwoWordInteger(dataType) ? 2u : 1u; }

size_t GetWordCount(const Tensor& tensor)
{
    size_t wordCount = GetWordWidth(tensor.GetDataType());
    for (const auto dim : tensor.GetTensorShape())
    {
        wordCount *= dim;
    }
    return wordCount;
}

Operand CreateTensorConstantComposite(const std::vector<uint32_t>& array,
                                      const Tensor& tensor,
                                      const Operand& resultType,
                                      Module& module,
                                      const bool tryReduce)
{
    const auto& shape = tensor.GetTensorShape();
    if (shape.size() <= 1)
    {
        return CreateConstantComposite(array, resultType, module, tensor.GetDataType(), tryReduce);
    }

    if (tryReduce && !array.empty())
    {
        const bool uniformValue =
            (std::adjacent_find(array.begin(), array.end(), std::not_equal_to<>()) == array.end());
        if (uniformValue)
        {
            return CreateConstantComposite(array, resultType, module, tensor.GetDataType(), true);
        }
    }

    Tensor::TensorShape childShape(shape.begin() + 1, shape.end());
    const Tensor childTensor(tensor.GetDataType(), childShape);
    const auto childWordCount = GetWordCount(childTensor);
    const auto outerDim = static_cast<size_t>(shape.front());
    if (childWordCount == 0u || array.size() != outerDim * childWordCount)
    {
        return Operand{module.EmplaceError(static_cast<uint8_t>(tfsc::TFSCError::InvalidAttribute),
                                           "CreateTensorConstantComposite: constant data does not match tensor shape")};
    }

    std::vector<Operand> operands;
    operands.reserve(outerDim + 2u);
    operands.push_back(resultType);
    operands.push_back(RESID);
    const auto childType = CreateTensor(childTensor, module);
    for (size_t idx = 0; idx < outerDim; ++idx)
    {
        const auto begin = array.begin() + static_cast<std::ptrdiff_t>(idx * childWordCount);
        const auto end = begin + static_cast<std::ptrdiff_t>(childWordCount);
        operands.push_back(
            CreateTensorConstantComposite(std::vector<uint32_t>(begin, end), childTensor, childType, module, true));
    }
    return module.EmplaceInstruction(Op::OpConstantComposite, std::move(operands));
}
} // namespace

Operand CreateDataType(const DataType datatype, Module& module)
{
    using tosa::DataType;
    switch (datatype)
    {
        case DataType::int4_t:
        case DataType::int8_t:
        case DataType::uint8_t: return module.EmplaceInstruction(Op::OpTypeInt, RESID, Operand{8U}, Operand{0U});
        case DataType::int16_t:
        case DataType::uint16_t: return module.EmplaceInstruction(Op::OpTypeInt, RESID, Operand{16U}, Operand{0U});
        case DataType::int32_t:
        case DataType::uint32_t: return module.EmplaceInstruction(Op::OpTypeInt, RESID, Operand{32U}, Operand{0U});
        case DataType::int64_t:
        case DataType::int48_t: return module.EmplaceInstruction(Op::OpTypeInt, RESID, Operand{64U}, Operand{0U});
        case DataType::float16_t: return module.EmplaceInstruction(Op::OpTypeFloat, RESID, Operand{16U});
        case DataType::float32_t: return module.EmplaceInstruction(Op::OpTypeFloat, RESID, Operand{32U});
        case DataType::bfloat16_t:
            return module.EmplaceInstruction(Op::OpTypeFloat,
                                             RESID,
                                             Operand{16U},
                                             Operand{FPEncoding::FPEncodingBFloat16KHR});
        case DataType::fp8e4m3_t:
            return module.EmplaceInstruction(
                Op::OpTypeFloat, RESID, Operand{8U}, Operand{FPEncoding::FPEncodingFloat8E4M3EXT});
        case DataType::fp8e5m2_t:
            return module.EmplaceInstruction(
                Op::OpTypeFloat, RESID, Operand{8U}, Operand{FPEncoding::FPEncodingFloat8E5M2EXT});
        case DataType::bool_t: return module.EmplaceInstruction(Op::OpTypeBool, RESID);
        case DataType::null_t:
            return Operand{module.EmplaceError(static_cast<uint8_t>(tfsc::TFSCError::UnsupportedType),
                                               "CreateDataType: null_t is not a valid data type")};
        default:
            return Operand{module.EmplaceError(static_cast<uint8_t>(tfsc::TFSCError::UnsupportedType),
                                               "CreateDataType: unknown data type")};
    }
}

Operand CreateConstant(const uint32_t value, const DataType dataType, Module& module)
{
    auto constTypeId = CreateDataType(dataType, module);
    if (dataType == DataType::bool_t)
    {
        const auto opConstant = value != 0 ? Op::OpConstantTrue : Op::OpConstantFalse;
        return module.EmplaceInstruction(opConstant, constTypeId, RESID);
    }
    if (IsTwoWordInteger(dataType))
    {
        return module.EmplaceInstruction(Op::OpConstant, constTypeId, RESID, Operand{value}, Operand{0u});
    }
    return module.EmplaceInstruction(Op::OpConstant, constTypeId, RESID, Operand{value});
}

Operand CreateConstantDouble(const uint32_t valueLow, const uint32_t valueHigh, Module& module, const DataType dataType)
{
    if (!IsTwoWordInteger(dataType))
    {
        return Operand{module.EmplaceError(static_cast<uint8_t>(tfsc::TFSCError::UnsupportedType),
                                           "CreateConstantDouble: data type is not a 64-bit integer type")};
    }

    auto constTypeId = CreateDataType(dataType, module);
    return module.EmplaceInstruction(Op::OpConstant, constTypeId, RESID, Operand{valueLow}, Operand{valueHigh});
}

Operand CreateConstantComposite(const std::vector<uint32_t>& array,
                                const Operand& resultType,
                                Module& module,
                                tosa::DataType constituentType,
                                const bool tryReduce)
{
    std::vector<Operand> operands;
    operands.reserve(array.size() + 2U);
    operands.push_back(resultType);
    operands.push_back(RESID);

    if (array.empty())
    {
        return module.EmplaceInstruction(Op::OpConstantNull, resultType, RESID);
    }

    if (IsTwoWordInteger(constituentType))
    {
        if (array.size() % 2u != 0u)
        {
            return Operand{module.EmplaceError(static_cast<uint8_t>(tfsc::TFSCError::InvalidAttribute),
                                               "CreateConstantComposite: two-word integer data has odd word count")};
        }

        auto constTypeId = CreateDataType(constituentType, module);
        for (auto val = array.begin(); val != array.end();)
        {
            const auto low = *val++;
            const auto high = *val++;
            operands.push_back(
                module.EmplaceInstruction(Op::OpConstant, constTypeId, RESID, Operand{low}, Operand{high}));
        }
        return module.EmplaceInstruction(Op::OpConstantComposite, std::move(operands));
    }

    if (tryReduce)
    {
        const bool uniformValue =
            (std::adjacent_find(array.begin(), array.end(), std::not_equal_to<>()) == array.end());
        if (uniformValue)
        {
            if (array[0] == 0u)
            {
                return module.EmplaceInstruction(Op::OpConstantNull, resultType, RESID);
            }

            if (array.size() > 1)
            {
                return module.EmplaceInstruction(Op::OpConstantCompositeReplicateEXT,
                                                 resultType,
                                                 RESID,
                                                 CreateConstant(array[0], constituentType, module));
            }
        }
    }

    for (const auto val : array)
    {
        operands.push_back(CreateConstant(val, constituentType, module));
    }
    return module.EmplaceInstruction(Op::OpConstantComposite, std::move(operands));
}

Operand CreateTensor(const Tensor& tensor, Module& module)
{
    const Operand rankValue(static_cast<unsigned int>(tensor.GetTensorShape().size()));
    const auto U32Type = CreateDataType(DataType::uint32_t, module);
    const auto dataType = CreateDataType(tensor.GetDataType(), module);
    const auto tensorRank = module.EmplaceInstruction(Op::OpConstant, U32Type, RESID, rankValue);
    const auto arrayTypeId = module.EmplaceInstruction(Op::OpTypeArray, RESID, U32Type, tensorRank);
    const auto TensorShapeId = CreateConstantComposite(tensor.GetTensorShape(), arrayTypeId, module);
    return module.EmplaceInstruction(Op::OpTypeTensorARM, RESID, dataType, tensorRank, TensorShapeId);
}

Operand CreateAttribute(const Attribute& attribute, Module& module)
{
    const auto tensor = CreateTensor(attribute.GetTensor(), module);
    return CreateTensorConstantComposite(attribute.GetData(), attribute.GetTensor(), tensor, module, true);
}

} // namespace tfsc::spirv
