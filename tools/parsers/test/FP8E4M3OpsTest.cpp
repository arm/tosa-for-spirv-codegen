//
// Copyright © 2026 Arm Ltd and Contributors. All rights reserved.
// SPDX-License-Identifier: Apache-2.0
//

#include <AssemblyUtils.hpp>
#include <OpTestUtils.hpp>
#include <TosaSerializationParser.hpp>

#include <gtest/gtest.h>

#include <string>
#include <utility>
#include <vector>

using namespace tosa;
using namespace tfsc::parsers;

namespace
{
constexpr uint32_t kAccTypeFp16 = 2U;
constexpr uint32_t kAccTypeFp32 = 3U;

struct TensorSpec
{
    std::string name;
    std::vector<int32_t> shape;
    DType dtype;
    std::vector<uint8_t> data = {};
    bool isConst = false;
    bool isGraphInput = false;
};

void AddTensor(std::vector<std::unique_ptr<TosaSerializationTensor>>& tensors,
               std::vector<std::unique_ptr<TosaSerializationOperator>>& ops,
               const TensorSpec& tensor)
{
    auto serializationTensor =
        std::make_unique<TosaSerializationTensor>(tensor.name, tensor.shape, tensor.dtype, tensor.data);
    tensors.push_back(std::move(serializationTensor));
    if (tensor.isConst)
    {
        auto constOp = std::make_unique<TosaSerializationOperator>(Op::Op_CONST,
                                                                   TosaNoneAttribute{},
                                                                   std::vector<std::string>{},
                                                                   std::vector<std::string>{tensor.name},
                                                                   TosaOpLocation{});
        ops.push_back(std::move(constOp));
    }
}

void AddShape(std::vector<std::unique_ptr<TosaSerializationShape>>& shapes,
              std::vector<std::unique_ptr<TosaSerializationOperator>>& ops,
              const std::string& name,
              const std::vector<int64_t>& dims)
{
    std::vector<uint8_t> shapeBytes;
    TosaSerializationHandler::ConvertI64toU8(dims, shapeBytes);
    auto shape = std::make_unique<TosaSerializationShape>(name, static_cast<uint32_t>(dims.size()), shapeBytes);
    shapes.push_back(std::move(shape));
    auto constShapeOp = std::make_unique<TosaSerializationOperator>(Op::Op_CONST_SHAPE,
                                                                    TosaNoneAttribute{},
                                                                    std::vector<std::string>{},
                                                                    std::vector<std::string>{name},
                                                                    TosaOpLocation{});
    ops.push_back(std::move(constShapeOp));
}

void RunParserCase(const std::string& blockName,
                   const Op opCode,
                   const Attribute attributeType,
                   const TosaAttributeBase* attribute,
                   const std::vector<TensorSpec>& tensorsToCreate,
                   const std::vector<std::string>& opInputs,
                   const std::vector<std::string>& opOutputs,
                   const TOSAInstructions expectedOp,
                   const std::vector<tfsc::tosa::Attribute>& expectedInputs,
                   const std::vector<tfsc::tosa::Tensor>& expectedOutputs,
                   const std::vector<tfsc::tosa::Attribute>& expectedAttributes = {},
                   const std::vector<std::pair<std::string, std::vector<int64_t>>>& shapesToCreate = {})
{
    SCOPED_TRACE(blockName);

    std::vector<std::unique_ptr<TosaSerializationTensor>> tensors;
    std::vector<std::unique_ptr<TosaSerializationOperator>> ops;
    std::vector<std::unique_ptr<TosaSerializationShape>> shapes;
    std::vector<std::string> blockInputs;

    for (const auto& shape : shapesToCreate)
    {
        AddShape(shapes, ops, shape.first, shape.second);
    }

    for (const auto& tensor : tensorsToCreate)
    {
        AddTensor(tensors, ops, tensor);
        if (tensor.isGraphInput)
        {
            blockInputs.push_back(tensor.name);
        }
    }

    if (attribute == nullptr)
    {
        auto op = std::make_unique<TosaSerializationOperator>(
            opCode, TosaNoneAttribute{}, opInputs, opOutputs, TosaOpLocation{});
        ops.push_back(std::move(op));
    }
    else
    {
        auto op = std::make_unique<TosaSerializationOperator>(
            opCode, attributeType, attribute, opInputs, opOutputs, TosaOpLocation{});
        ops.push_back(std::move(op));
    }

    TosaSerializationBasicBlock block(blockName,
                                      "main",
                                      std::move(ops),
                                      std::move(tensors),
                                      std::move(shapes),
                                      blockInputs,
                                      opOutputs);

    TosaSerializationParser parser(&block);
    const auto& spirvModule = parser.GenerateSPIRVModule("main");
    testutils::CheckModule(spirvModule, expectedOp, expectedInputs, expectedOutputs, expectedAttributes);
}
} // namespace

TEST(TOSA_FOR_SPIRV_CODEGEN_PARSER_FP8E4M3, ArgMax)
{
    TosaArgMaxAttribute attribute(1, NanPropagationMode_PROPAGATE);
    RunParserCase("fp8e4m3_argmax",
                  Op_ARGMAX,
                  Attribute_ArgMaxAttribute,
                  &attribute,
                  {{"input", {1, 2, 1, 1}, DType_FP8E4M3, {}, false, true}, {"output", {1, 1, 1}, DType_INT32}},
                  {"input"},
                  {"output"},
                  TOSAARGMAX,
                  {{std::initializer_list<uint32_t>{}, tfsc::tosa::DataType::fp8e4m3_t, {1, 2, 1, 1}}},
                  {{tfsc::tosa::DataType::int32_t, {1, 1, 1}}},
                  {{{1}, tfsc::tosa::DataType::int32_t, {1}},
                   {{static_cast<uint32_t>(NanPropagationMode_PROPAGATE)}, tfsc::tosa::DataType::int32_t, {1}}});
}

TEST(TOSA_FOR_SPIRV_CODEGEN_PARSER_FP8E4M3, Pooling)
{
    TosaAvgPool2dAttribute avgPoolAttribute({1, 1}, {1, 1}, {0, 0, 0, 0}, DType_FP32);
    RunParserCase("fp8e4m3_avg_pool2d",
                  Op_AVG_POOL2D,
                  Attribute_AvgPool2dAttribute,
                  &avgPoolAttribute,
                  {{"input", {1, 1, 1, 1}, DType_FP8E4M3, {}, false, true},
                   {"input_zp", {1}, DType_FP8E4M3, {0}, true, false},
                   {"output_zp", {1}, DType_FP8E4M3, {0}, true, false},
                   {"output", {1, 1, 1, 1}, DType_FP8E4M3}},
                  {"input", "input_zp", "output_zp"},
                  {"output"},
                  TOSAAVG_POOL2D,
                  {{std::initializer_list<uint32_t>{}, tfsc::tosa::DataType::fp8e4m3_t, {1, 1, 1, 1}},
                   {{0}, tfsc::tosa::DataType::fp8e4m3_t, {1}},
                   {{0}, tfsc::tosa::DataType::fp8e4m3_t, {1}}},
                  {{tfsc::tosa::DataType::fp8e4m3_t, {1, 1, 1, 1}}},
                  {{{1, 1}, tfsc::tosa::DataType::int32_t, {2}},
                   {{1, 1}, tfsc::tosa::DataType::int32_t, {2}},
                   {{0, 0, 0, 0}, tfsc::tosa::DataType::int32_t, {4}},
                   {{kAccTypeFp32}, tfsc::tosa::DataType::int32_t, {1}}});

    TosaMaxPool2dAttribute maxPoolAttribute({1, 1}, {1, 1}, {0, 0, 0, 0}, NanPropagationMode_PROPAGATE);
    RunParserCase("fp8e4m3_max_pool2d",
                  Op_MAX_POOL2D,
                  Attribute_MaxPool2dAttribute,
                  &maxPoolAttribute,
                  {{"input", {1, 1, 1, 1}, DType_FP8E4M3, {}, false, true},
                   {"output", {1, 1, 1, 1}, DType_FP8E4M3}},
                  {"input"},
                  {"output"},
                  TOSAMAX_POOL2D,
                  {{std::initializer_list<uint32_t>{}, tfsc::tosa::DataType::fp8e4m3_t, {1, 1, 1, 1}}},
                  {{tfsc::tosa::DataType::fp8e4m3_t, {1, 1, 1, 1}}},
                  {{{1, 1}, tfsc::tosa::DataType::int32_t, {2}},
                   {{1, 1}, tfsc::tosa::DataType::int32_t, {2}},
                   {{0, 0, 0, 0}, tfsc::tosa::DataType::int32_t, {4}},
                   {{static_cast<uint32_t>(NanPropagationMode_PROPAGATE)}, tfsc::tosa::DataType::int32_t, {1}}});
}

TEST(TOSA_FOR_SPIRV_CODEGEN_PARSER_FP8E4M3, ConvolutionLikeOps)
{
    TosaConv2dAttribute conv2dAttribute({0, 0, 0, 0}, {1, 1}, {1, 1}, true, DType_FP16);
    RunParserCase("fp8e4m3_conv2d",
                  Op_CONV2D,
                  Attribute_Conv2dAttribute,
                  &conv2dAttribute,
                  {{"input", {1, 1, 1, 1}, DType_FP8E4M3, {}, false, true},
                   {"weight", {1, 1, 1, 1}, DType_FP8E4M3, {}, false, true},
                   {"bias", {1}, DType_FP16, {}, false, true},
                   {"input_zp", {1}, DType_FP8E4M3, {0}, true, false},
                   {"weight_zp", {1}, DType_FP8E4M3, {0}, true, false},
                   {"output", {1, 1, 1, 1}, DType_FP16}},
                  {"input", "weight", "bias", "input_zp", "weight_zp"},
                  {"output"},
                  TOSACONV2D,
                  {{std::initializer_list<uint32_t>{}, tfsc::tosa::DataType::fp8e4m3_t, {1, 1, 1, 1}},
                   {std::initializer_list<uint32_t>{}, tfsc::tosa::DataType::fp8e4m3_t, {1, 1, 1, 1}},
                   {std::initializer_list<uint32_t>{}, tfsc::tosa::DataType::float16_t, {1}},
                   {{0}, tfsc::tosa::DataType::fp8e4m3_t, {1}},
                   {{0}, tfsc::tosa::DataType::fp8e4m3_t, {1}}},
                  {{tfsc::tosa::DataType::float16_t, {1, 1, 1, 1}}},
                  {{{0, 0, 0, 0}, tfsc::tosa::DataType::int32_t, {4}},
                   {{1, 1}, tfsc::tosa::DataType::int32_t, {2}},
                   {{1, 1}, tfsc::tosa::DataType::int32_t, {2}},
                   {{kAccTypeFp16}, tfsc::tosa::DataType::int32_t, {1}},
                   {{1}, tfsc::tosa::DataType::bool_t, {1}}});

    TosaConv3dAttribute conv3dAttribute({0, 0, 0, 0, 0, 0}, {1, 1, 1}, {1, 1, 1}, true, DType_FP16);
    RunParserCase("fp8e4m3_conv3d",
                  Op_CONV3D,
                  Attribute_Conv3dAttribute,
                  &conv3dAttribute,
                  {{"input", {1, 1, 1, 1, 1}, DType_FP8E4M3, {}, false, true},
                   {"weight", {1, 1, 1, 1, 1}, DType_FP8E4M3, {}, false, true},
                   {"bias", {1}, DType_FP16, {}, false, true},
                   {"input_zp", {1}, DType_FP8E4M3, {0}, true, false},
                   {"weight_zp", {1}, DType_FP8E4M3, {0}, true, false},
                   {"output", {1, 1, 1, 1, 1}, DType_FP16}},
                  {"input", "weight", "bias", "input_zp", "weight_zp"},
                  {"output"},
                  TOSACONV3D,
                  {{std::initializer_list<uint32_t>{}, tfsc::tosa::DataType::fp8e4m3_t, {1, 1, 1, 1, 1}},
                   {std::initializer_list<uint32_t>{}, tfsc::tosa::DataType::fp8e4m3_t, {1, 1, 1, 1, 1}},
                   {std::initializer_list<uint32_t>{}, tfsc::tosa::DataType::float16_t, {1}},
                   {{0}, tfsc::tosa::DataType::fp8e4m3_t, {1}},
                   {{0}, tfsc::tosa::DataType::fp8e4m3_t, {1}}},
                  {{tfsc::tosa::DataType::float16_t, {1, 1, 1, 1, 1}}},
                  {{{0, 0, 0, 0, 0, 0}, tfsc::tosa::DataType::int32_t, {6}},
                   {{1, 1, 1}, tfsc::tosa::DataType::int32_t, {3}},
                   {{1, 1, 1}, tfsc::tosa::DataType::int32_t, {3}},
                   {{kAccTypeFp16}, tfsc::tosa::DataType::int32_t, {1}},
                   {{1}, tfsc::tosa::DataType::bool_t, {1}}});

    TosaDepthwiseConv2dAttribute depthwiseAttribute({0, 0, 0, 0}, {1, 1}, {1, 1}, true, DType_FP16);
    RunParserCase("fp8e4m3_depthwise_conv2d",
                  Op_DEPTHWISE_CONV2D,
                  Attribute_DepthwiseConv2dAttribute,
                  &depthwiseAttribute,
                  {{"input", {1, 1, 1, 1}, DType_FP8E4M3, {}, false, true},
                   {"weight", {1, 1, 1, 1}, DType_FP8E4M3, {}, false, true},
                   {"bias", {1}, DType_FP16, {}, false, true},
                   {"input_zp", {1}, DType_FP8E4M3, {0}, true, false},
                   {"weight_zp", {1}, DType_FP8E4M3, {0}, true, false},
                   {"output", {1, 1, 1, 1}, DType_FP16}},
                  {"input", "weight", "bias", "input_zp", "weight_zp"},
                  {"output"},
                  TOSADEPTHWISE_CONV2D,
                  {{std::initializer_list<uint32_t>{}, tfsc::tosa::DataType::fp8e4m3_t, {1, 1, 1, 1}},
                   {std::initializer_list<uint32_t>{}, tfsc::tosa::DataType::fp8e4m3_t, {1, 1, 1, 1}},
                   {std::initializer_list<uint32_t>{}, tfsc::tosa::DataType::float16_t, {1}},
                   {{0}, tfsc::tosa::DataType::fp8e4m3_t, {1}},
                   {{0}, tfsc::tosa::DataType::fp8e4m3_t, {1}}},
                  {{tfsc::tosa::DataType::float16_t, {1, 1, 1, 1}}},
                  {{{0, 0, 0, 0}, tfsc::tosa::DataType::int32_t, {4}},
                   {{1, 1}, tfsc::tosa::DataType::int32_t, {2}},
                   {{1, 1}, tfsc::tosa::DataType::int32_t, {2}},
                   {{kAccTypeFp16}, tfsc::tosa::DataType::int32_t, {1}},
                   {{1}, tfsc::tosa::DataType::bool_t, {1}}});

    TosaTransposeConv2dAttribute transposeConvAttribute({0, 0, 0, 0}, {1, 1}, true, DType_FP16);
    RunParserCase("fp8e4m3_transpose_conv2d",
                  Op_TRANSPOSE_CONV2D,
                  Attribute_TransposeConv2dAttribute,
                  &transposeConvAttribute,
                  {{"input", {1, 1, 1, 1}, DType_FP8E4M3, {}, false, true},
                   {"weight", {1, 1, 1, 1}, DType_FP8E4M3, {}, false, true},
                   {"bias", {1}, DType_FP16, {}, false, true},
                   {"input_zp", {1}, DType_FP8E4M3, {0}, true, false},
                   {"weight_zp", {1}, DType_FP8E4M3, {0}, true, false},
                   {"output", {1, 1, 1, 1}, DType_FP16}},
                  {"input", "weight", "bias", "input_zp", "weight_zp"},
                  {"output"},
                  TOSATRANSPOSE_CONV2D,
                  {{std::initializer_list<uint32_t>{}, tfsc::tosa::DataType::fp8e4m3_t, {1, 1, 1, 1}},
                   {std::initializer_list<uint32_t>{}, tfsc::tosa::DataType::fp8e4m3_t, {1, 1, 1, 1}},
                   {std::initializer_list<uint32_t>{}, tfsc::tosa::DataType::float16_t, {1}},
                   {{0}, tfsc::tosa::DataType::fp8e4m3_t, {1}},
                   {{0}, tfsc::tosa::DataType::fp8e4m3_t, {1}}},
                  {{tfsc::tosa::DataType::float16_t, {1, 1, 1, 1}}},
                  {{{0, 0, 0, 0}, tfsc::tosa::DataType::int32_t, {4}},
                   {{1, 1}, tfsc::tosa::DataType::int32_t, {2}},
                   {{kAccTypeFp16}, tfsc::tosa::DataType::int32_t, {1}},
                   {{1}, tfsc::tosa::DataType::bool_t, {1}}});
}

TEST(TOSA_FOR_SPIRV_CODEGEN_PARSER_FP8E4M3, MatMul)
{
    RunParserCase("fp8e4m3_matmul",
                  Op_MATMUL,
                  Attribute_NONE,
                  nullptr,
                  {{"A", {1, 1, 1}, DType_FP8E4M3, {}, false, true},
                   {"B", {1, 1, 1}, DType_FP8E4M3, {}, false, true},
                   {"A_zp", {1}, DType_FP8E4M3, {0}, true, false},
                   {"B_zp", {1}, DType_FP8E4M3, {0}, true, false},
                   {"output", {1, 1, 1}, DType_FP16}},
                  {"A", "B", "A_zp", "B_zp"},
                  {"output"},
                  TOSAMATMUL,
                  {{std::initializer_list<uint32_t>{}, tfsc::tosa::DataType::fp8e4m3_t, {1, 1, 1}},
                   {std::initializer_list<uint32_t>{}, tfsc::tosa::DataType::fp8e4m3_t, {1, 1, 1}},
                   {{0}, tfsc::tosa::DataType::fp8e4m3_t, {1}},
                   {{0}, tfsc::tosa::DataType::fp8e4m3_t, {1}}},
                  {{tfsc::tosa::DataType::float16_t, {1, 1, 1}}});
}

TEST(TOSA_FOR_SPIRV_CODEGEN_PARSER_FP8E4M3, DataLayoutOps)
{
    TosaConcatAttribute concatAttribute(0);
    RunParserCase("fp8e4m3_concat",
                  Op_CONCAT,
                  Attribute_ConcatAttribute,
                  &concatAttribute,
                  {{"input1", {1, 1, 1, 1}, DType_FP8E4M3, {}, false, true},
                   {"input2", {1, 1, 1, 1}, DType_FP8E4M3, {}, false, true},
                   {"output", {2, 1, 1, 1}, DType_FP8E4M3}},
                  {"input1", "input2"},
                  {"output"},
                  TOSACONCAT,
                  {{std::initializer_list<uint32_t>{}, tfsc::tosa::DataType::fp8e4m3_t, {1, 1, 1, 1}},
                   {std::initializer_list<uint32_t>{}, tfsc::tosa::DataType::fp8e4m3_t, {1, 1, 1, 1}}},
                  {{tfsc::tosa::DataType::fp8e4m3_t, {2, 1, 1, 1}}},
                  {{{0}, tfsc::tosa::DataType::int32_t, {1}}});

    RunParserCase("fp8e4m3_pad",
                  Op_PAD,
                  Attribute_NONE,
                  nullptr,
                  {{"input", {1, 1, 1, 1}, DType_FP8E4M3, {}, false, true},
                   {"pad_const", {1}, DType_FP8E4M3, {0}, true, false},
                   {"output", {1, 1, 1, 1}, DType_FP8E4M3}},
                  {"input", "padding", "pad_const"},
                  {"output"},
                  TOSAPAD,
                  {{std::initializer_list<uint32_t>{}, tfsc::tosa::DataType::fp8e4m3_t, {1, 1, 1, 1}},
                   {{0, 0, 0, 0}, tfsc::tosa::DataType::int32_t, {4}},
                   {{0}, tfsc::tosa::DataType::fp8e4m3_t, {1}}},
                  {{tfsc::tosa::DataType::fp8e4m3_t, {1, 1, 1, 1}}},
                  {},
                  {{"padding", {0, 0, 0, 0}}});

    RunParserCase("fp8e4m3_reshape",
                  Op_RESHAPE,
                  Attribute_NONE,
                  nullptr,
                  {{"input", {1, 1, 1, 4}, DType_FP8E4M3, {}, false, true}, {"output", {1, 4}, DType_FP8E4M3}},
                  {"input", "shape"},
                  {"output"},
                  TOSARESHAPE,
                  {{std::initializer_list<uint32_t>{}, tfsc::tosa::DataType::fp8e4m3_t, {1, 1, 1, 4}},
                   {{1, 4}, tfsc::tosa::DataType::int32_t, {2}}},
                  {{tfsc::tosa::DataType::fp8e4m3_t, {1, 4}}},
                  {},
                  {{"shape", {1, 4}}});

    TosaReverseAttribute reverseAttribute(1);
    RunParserCase("fp8e4m3_reverse",
                  Op_REVERSE,
                  Attribute_ReverseAttribute,
                  &reverseAttribute,
                  {{"input", {1, 2, 1, 1}, DType_FP8E4M3, {}, false, true},
                   {"output", {1, 2, 1, 1}, DType_FP8E4M3}},
                  {"input"},
                  {"output"},
                  TOSAREVERSE,
                  {{std::initializer_list<uint32_t>{}, tfsc::tosa::DataType::fp8e4m3_t, {1, 2, 1, 1}}},
                  {{tfsc::tosa::DataType::fp8e4m3_t, {1, 2, 1, 1}}},
                  {{{1}, tfsc::tosa::DataType::int32_t, {1}}});

    RunParserCase("fp8e4m3_slice",
                  Op_SLICE,
                  Attribute_NONE,
                  nullptr,
                  {{"input", {1, 2, 1, 1}, DType_FP8E4M3, {}, false, true},
                   {"output", {1, 1, 1, 1}, DType_FP8E4M3}},
                  {"input", "start", "size"},
                  {"output"},
                  TOSASLICE,
                  {{std::initializer_list<uint32_t>{}, tfsc::tosa::DataType::fp8e4m3_t, {1, 2, 1, 1}},
                   {{0, 0, 0, 0}, tfsc::tosa::DataType::int32_t, {4}},
                   {{1, 1, 1, 1}, tfsc::tosa::DataType::int32_t, {4}}},
                  {{tfsc::tosa::DataType::fp8e4m3_t, {1, 1, 1, 1}}},
                  {},
                  {{"start", {0, 0, 0, 0}}, {"size", {1, 1, 1, 1}}});

    RunParserCase("fp8e4m3_tile",
                  Op_TILE,
                  Attribute_NONE,
                  nullptr,
                  {{"input", {1, 1, 1, 1}, DType_FP8E4M3, {}, false, true},
                   {"output", {1, 2, 1, 1}, DType_FP8E4M3}},
                  {"input", "multiples"},
                  {"output"},
                  TOSATILE,
                  {{std::initializer_list<uint32_t>{}, tfsc::tosa::DataType::fp8e4m3_t, {1, 1, 1, 1}},
                   {{1, 2, 1, 1}, tfsc::tosa::DataType::int32_t, {4}}},
                  {{tfsc::tosa::DataType::fp8e4m3_t, {1, 2, 1, 1}}},
                  {},
                  {{"multiples", {1, 2, 1, 1}}});

    TosaTransposeAttribute transposeAttribute({0, 2, 3, 1});
    RunParserCase("fp8e4m3_transpose",
                  Op_TRANSPOSE,
                  Attribute_TransposeAttribute,
                  &transposeAttribute,
                  {{"input", {1, 2, 3, 4}, DType_FP8E4M3, {}, false, true},
                   {"output", {1, 3, 4, 2}, DType_FP8E4M3}},
                  {"input"},
                  {"output"},
                  TOSATRANSPOSE,
                  {{std::initializer_list<uint32_t>{}, tfsc::tosa::DataType::fp8e4m3_t, {1, 2, 3, 4}}},
                  {{tfsc::tosa::DataType::fp8e4m3_t, {1, 3, 4, 2}}},
                  {{{0, 2, 3, 1}, tfsc::tosa::DataType::int32_t, {4}}});
}

TEST(TOSA_FOR_SPIRV_CODEGEN_PARSER_FP8E4M3, ScatterGatherOps)
{
    RunParserCase("fp8e4m3_gather",
                  Op_GATHER,
                  Attribute_NONE,
                  nullptr,
                  {{"values", {1, 1, 1}, DType_FP8E4M3, {}, false, true},
                   {"indices", {1, 1, 1}, DType_INT32, {}, false, true},
                   {"output", {1, 1, 1}, DType_FP8E4M3}},
                  {"values", "indices"},
                  {"output"},
                  TOSAGATHER,
                  {{std::initializer_list<uint32_t>{}, tfsc::tosa::DataType::fp8e4m3_t, {1, 1, 1}},
                   {std::initializer_list<uint32_t>{}, tfsc::tosa::DataType::int32_t, {1, 1, 1}}},
                  {{tfsc::tosa::DataType::fp8e4m3_t, {1, 1, 1}}});

    RunParserCase("fp8e4m3_scatter",
                  Op_SCATTER,
                  Attribute_NONE,
                  nullptr,
                  {{"values_in", {1, 1, 1}, DType_FP8E4M3, {}, false, true},
                   {"indices", {1, 1, 1}, DType_INT32, {}, false, true},
                   {"input", {1, 1, 1}, DType_FP8E4M3, {}, false, true},
                   {"values_out", {1, 1, 1}, DType_FP8E4M3}},
                  {"values_in", "indices", "input"},
                  {"values_out"},
                  TOSASCATTER,
                  {{std::initializer_list<uint32_t>{}, tfsc::tosa::DataType::fp8e4m3_t, {1, 1, 1}},
                   {std::initializer_list<uint32_t>{}, tfsc::tosa::DataType::int32_t, {1, 1, 1}},
                   {std::initializer_list<uint32_t>{}, tfsc::tosa::DataType::fp8e4m3_t, {1, 1, 1}}},
                  {{tfsc::tosa::DataType::fp8e4m3_t, {1, 1, 1}}});
}

TEST(TOSA_FOR_SPIRV_CODEGEN_PARSER_FP8E4M3, Cast)
{
    RunParserCase("fp8e4m3_cast_to_fp16",
                  Op_CAST,
                  Attribute_NONE,
                  nullptr,
                  {{"input", {1, 1, 1, 1}, DType_FP8E4M3, {}, false, true},
                   {"output", {1, 1, 1, 1}, DType_FP16}},
                  {"input"},
                  {"output"},
                  TOSACAST,
                  {{std::initializer_list<uint32_t>{}, tfsc::tosa::DataType::fp8e4m3_t, {1, 1, 1, 1}}},
                  {{tfsc::tosa::DataType::float16_t, {1, 1, 1, 1}}});

    RunParserCase("fp8e4m3_cast_to_fp32",
                  Op_CAST,
                  Attribute_NONE,
                  nullptr,
                  {{"input", {1, 1, 1, 1}, DType_FP8E4M3, {}, false, true},
                   {"output", {1, 1, 1, 1}, DType_FP32}},
                  {"input"},
                  {"output"},
                  TOSACAST,
                  {{std::initializer_list<uint32_t>{}, tfsc::tosa::DataType::fp8e4m3_t, {1, 1, 1, 1}}},
                  {{tfsc::tosa::DataType::float32_t, {1, 1, 1, 1}}});

    RunParserCase("fp16_cast_to_fp8e4m3",
                  Op_CAST,
                  Attribute_NONE,
                  nullptr,
                  {{"input", {1, 1, 1, 1}, DType_FP16, {}, false, true},
                   {"output", {1, 1, 1, 1}, DType_FP8E4M3}},
                  {"input"},
                  {"output"},
                  TOSACAST,
                  {{std::initializer_list<uint32_t>{}, tfsc::tosa::DataType::float16_t, {1, 1, 1, 1}}},
                  {{tfsc::tosa::DataType::fp8e4m3_t, {1, 1, 1, 1}}});

    RunParserCase("fp32_cast_to_fp8e4m3",
                  Op_CAST,
                  Attribute_NONE,
                  nullptr,
                  {{"input", {1, 1, 1, 1}, DType_FP32, {}, false, true},
                   {"output", {1, 1, 1, 1}, DType_FP8E4M3}},
                  {"input"},
                  {"output"},
                  TOSACAST,
                  {{std::initializer_list<uint32_t>{}, tfsc::tosa::DataType::float32_t, {1, 1, 1, 1}}},
                  {{tfsc::tosa::DataType::fp8e4m3_t, {1, 1, 1, 1}}});
}
