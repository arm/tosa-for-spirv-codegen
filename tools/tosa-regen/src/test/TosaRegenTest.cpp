//
// Copyright © 2025-2026 Arm Ltd and Contributors. All rights reserved.
// SPDX-License-Identifier: Apache-2.0
//

#include <AssemblyUtils.hpp>
#include <Graph.hpp>
#include <Instruction.hpp>
#include <ModuleComparator.hpp>
#include <OpGenerator.hpp>
#include <OpTestUtils.hpp>
#include <Operand.hpp>
#include <OperatorEnum.hpp>
#include <StringUtils.hpp>
#include <Tensor.hpp>
#include <TosaForSpirvCodegen.hpp>
#include <TosaOperator.hpp>
#include <TosaRegen.hpp>
#include <TosaSerializationParser.hpp>

#include <algorithm>
#include <cstdio>
#include <functional>
#include <stdexcept>
#include <string>

#include <gtest/gtest.h>

#include <attribute.h>
#include <tosa_generated.h>
#include <tosa_serialization_handler.h>

using namespace tosaregen;

namespace tosaregen
{
::tosa::DType GetTosaSerializationType(tfsc::tosa::DataType type);
::tosa::DType GetTosaAccType(uint32_t idx);
std::unique_ptr<::tosa::TosaAttributeBase> GetTosaAttribute(tfsc::tosa::OperatorEnum op,
                                                            std::vector<tfsc::tosa::Attribute> attributes);
std::string GetTosaSerializationTensorName(const uint32_t& tensorId,
                                           const uint8_t& tensorIdx,
                                           const std::map<uint32_t, std::string>& tensorNameMap,
                                           const std::string& tensorNamePrefix);
void SortTosaSerializationOperators(std::vector<std::unique_ptr<::tosa::TosaSerializationOperator>>& operators,
                                    std::vector<std::string>& graphInputNames);
} // namespace tosaregen

bool Spirv2tosaTest(const std::vector<TosaOperator> ops, const std::vector<std::string> opDeclarations)
{
    std::shared_ptr<tfsc::spirv::Module> module = tfsc::CreateModule();
    tfsc::tosa::Graph graph{module};

    // Generate graph with multiple operators
    for (const auto& op : ops)
    {
        std::vector<tfsc::tosa::ResId> inputIds;
        for (size_t inputIdx = 0; inputIdx < op.inputs.size(); ++inputIdx)
        {
            switch (op.inputs[inputIdx].type)
            {
                case TosaInputType::Dynamic:
                    inputIds.push_back(
                        graph.AddInput(op.inputs[inputIdx].GetTensor(), static_cast<unsigned int>(inputIdx)));
                    break;
                case TosaInputType::GraphConstant:
                    inputIds.push_back(graph.AddGraphConstant(op.inputs[inputIdx].GetTensor()));
                    break;
                case TosaInputType::TensorConstant:
                    inputIds.push_back(graph.AddTensorConstant(op.inputs[inputIdx].GetAttribute()));
                    break;
            }
        }
        std::vector<tfsc::tosa::Tensor> outputTensors;
        for (const auto& output : op.outputs)
        {
            outputTensors.push_back(output.GetTensor());
        }
        graph.AddOperator(op.op, inputIds, outputTensors, op.attributes);
    }
    graph.FinalizeGraph();

    std::vector<std::string> declarations = opDeclarations;
    std::vector<std::string> generated = Spirv2tosa(module, defaultOpComparator);
    std::sort(declarations.begin(), declarations.end());
    std::sort(generated.begin(), generated.end());
    return declarations == generated;
}

bool Spirv2operatorsTest(const std::vector<TosaOperator>& ops,
                         std::vector<TosaOperator> expectedOps,
                         OperatorComparator comparator,
                         bool ignoreBindingId = false)
{
    std::shared_ptr<tfsc::spirv::Module> module = tfsc::CreateModule();
    tfsc::tosa::Graph graph{module};

    // Generate graph with multiple operators
    for (const auto& op : ops)
    {
        std::vector<tfsc::tosa::ResId> inputIds;
        for (const auto& currentOp : op.inputs)
        {
            switch (currentOp.type)
            {
                case TosaInputType::Dynamic:
                    inputIds.push_back(graph.AddInput(currentOp.GetTensor(), currentOp.bindingId));
                    break;
                case TosaInputType::GraphConstant:
                    inputIds.push_back(graph.AddGraphConstant(currentOp.GetTensor()));
                    break;
                case TosaInputType::TensorConstant:
                    inputIds.push_back(graph.AddTensorConstant(currentOp.GetAttribute()));
                    break;
            }
        }
        std::vector<tfsc::tosa::Tensor> outputTensors;
        for (const auto& output : op.outputs)
        {
            outputTensors.push_back(output.GetTensor());
        }
        graph.AddOperator(op.op, inputIds, outputTensors, op.attributes);
    }

    auto generatedOps = Spirv2operators(module, comparator);

    if (expectedOps.size() != generatedOps.size())
    {
        return false;
    }
    // Check that the generated vector contains the same elements as the input vector, allowing for different order
    std::sort(expectedOps.begin(), expectedOps.end(), comparator);
    std::sort(generatedOps.begin(), generatedOps.end(), comparator);
    auto generatedIt = generatedOps.begin();
    for (auto expectedIt = expectedOps.begin(); expectedIt != expectedOps.end(); ++expectedIt, ++generatedIt)
    {
        if (ignoreBindingId)
        {
            for (auto& input : generatedIt->inputs)
            {
                input.bindingId = 0;
            }
            for (auto& input : expectedIt->inputs)
            {
                input.bindingId = 0;
            }
        }
        if (!CompareTosaOperatorData(*generatedIt, *expectedIt))
        {
            return false;
        }
    }
    return true;
}

template <typename T> bool CompareVectors(const std::vector<T>& lhs, const std::vector<T>& rhs)
{
    if (lhs.size() != rhs.size())
    {
        return false;
    }

    std::vector<T> comparator;
    for (const T& element : lhs)
    {
        comparator.push_back(element);
    }
    for (const T& element : rhs)
    {
        for (auto iterator = comparator.begin(); iterator != comparator.end(); ++iterator)
        {
            if (*iterator == element)
            {
                comparator.erase(iterator);
                break;
            }
        }
    }

    return comparator.empty();
}

TEST(Spirv2TosaTest, Spirv2OperatorsBasicTest)
{
    std::vector<TosaOperator> ops;
    uint32_t bindingId = 0;
    for (size_t i = 0; i < 9; ++i)
    {
        TosaOperator op;
        op.op = static_cast<tfsc::tosa::OperatorEnum>(static_cast<size_t>(tfsc::tosa::OperatorEnum::BitwiseAnd) + i);
        op.inputs.emplace_back(tfsc::tosa::Tensor{tfsc::tosa::DataType::uint32_t, tfsc::tosa::Tensor::TensorShape{1}},
                               TosaInputType::Dynamic,
                               0,
                               0,
                               bindingId++);
        op.inputs.emplace_back(tfsc::tosa::Tensor{tfsc::tosa::DataType::uint32_t, tfsc::tosa::Tensor::TensorShape{1}},
                               TosaInputType::Dynamic,
                               0,
                               0,
                               bindingId++);
        op.outputs.emplace_back(tfsc::tosa::Tensor{tfsc::tosa::DataType::uint32_t, tfsc::tosa::Tensor::TensorShape{1}});
        ops.push_back(op);
    }
    EXPECT_TRUE(Spirv2operatorsTest(ops, ops, defaultOpComparator));
}

TEST(Spirv2TosaTest, Spirv2operatorsGraphTest)
{
    // Creating graph
    const auto& module = tfsc::CreateModule();
    tfsc::tosa::Graph graph{module};

    const auto& input1 = graph.AddInput(tfsc::tosa::Tensor{tfsc::tosa::DataType::uint32_t, {2}}, 0);
    const auto& input2 = graph.AddGraphConstant(tfsc::tosa::Tensor{tfsc::tosa::DataType::uint32_t, {2}});
    const auto& shift = graph.AddTensorConstant(tfsc::tosa::Attribute{{1}, tfsc::tosa::DataType::uint32_t, {1}});

    const auto& output =
        graph.AddMulOperator(input1, input2, shift, tfsc::tosa::Tensor{tfsc::tosa::DataType::uint32_t, {2}});
    graph.AddOutput(output, 0);

    graph.FinalizeGraph();

    const auto generatedOp = Spirv2operators(module, defaultOpComparator);

    EXPECT_EQ(generatedOp.size(), 1);

    TosaOperator op;
    op.op = tfsc::tosa::OperatorEnum::Mul;
    op.inputs.emplace_back(tfsc::tosa::Tensor{tfsc::tosa::DataType::uint32_t, tfsc::tosa::Tensor::TensorShape{2}});
    op.inputs.emplace_back(tfsc::tosa::Attribute{std::initializer_list<uint32_t>{},
                                                 tfsc::tosa::DataType::uint32_t,
                                                 tfsc::tosa::Tensor::TensorShape{2}},
                           TosaInputType::GraphConstant);
    op.inputs.emplace_back(tfsc::tosa::Attribute{std::initializer_list<uint32_t>{1},
                                                 tfsc::tosa::DataType::uint32_t,
                                                 tfsc::tosa::Tensor::TensorShape{1}},
                           TosaInputType::TensorConstant);
    op.outputs.emplace_back(tfsc::tosa::Tensor{tfsc::tosa::DataType::uint32_t, tfsc::tosa::Tensor::TensorShape{2}});

    EXPECT_TRUE(CompareTosaOperatorData(op, generatedOp[0]));
}

TEST(Spirv2TosaTest, Spirv2operatorsGraphInputOrderTest)
{
    // Creating graph
    const auto& module = tfsc::CreateModule();
    tfsc::tosa::Graph graph{module};

    const auto& input1 = graph.AddGraphConstant(tfsc::tosa::Tensor{tfsc::tosa::DataType::uint32_t, {2}});
    const auto& input2 = graph.AddTensorConstant(tfsc::tosa::Attribute{{2, 3}, tfsc::tosa::DataType::uint32_t, {2}});
    const auto& shift = graph.AddInput(tfsc::tosa::Tensor{tfsc::tosa::DataType::uint32_t, {1}}, 0);

    const auto& output =
        graph.AddMulOperator(input1, input2, shift, tfsc::tosa::Tensor{tfsc::tosa::DataType::uint32_t, {2}});
    graph.AddOutput(output, 0);

    graph.FinalizeGraph();

    const auto generatedOp = Spirv2operators(module, defaultOpComparator);

    EXPECT_EQ(generatedOp.size(), 1);

    const auto& module2 = tfsc::CreateModule();
    tfsc::tosa::Graph graph2{module2};

    std::vector<tfsc::tosa::ResId> inputIds;
    for (size_t idx = 0; idx < generatedOp[0].inputs.size(); ++idx)
    {
        switch (generatedOp[0].inputs[idx].type)
        {
            case TosaInputType::Dynamic:
            {
                const auto& inputId =
                    graph2.AddInput(generatedOp[0].inputs[idx].GetTensor(), static_cast<unsigned int>(idx));
                inputIds.push_back(inputId);
            }
            break;
            case TosaInputType::GraphConstant:
            {
                const auto& graphConstId = graph2.AddGraphConstant(generatedOp[0].inputs[idx].GetTensor());
                inputIds.push_back(graphConstId);
            }
            break;
            case TosaInputType::TensorConstant:
            {
                const auto& tensorConstId = graph2.AddTensorConstant(generatedOp[0].inputs[idx].GetAttribute());
                inputIds.push_back(tensorConstId);
            }
            break;
        }
    }
    std::vector<tfsc::tosa::Tensor> outputTensors;
    for (const auto& output : generatedOp[0].outputs)
    {
        outputTensors.push_back(output.GetTensor());
    }
    const auto& output2 = graph2.AddOperator(generatedOp[0].op, inputIds, outputTensors, generatedOp[0].attributes);
    graph2.AddOutput(output2[0], 0);
    graph2.FinalizeGraph();

    const auto diff = testutils::CompareModules(module, module2);
    EXPECT_TRUE(diff.empty());
}

TEST(Spirv2TosaTest, Spirv2OperatorsGraphMultiOutputTest)
{
    // Creating graph
    const auto& module = tfsc::CreateModule();
    tfsc::tosa::Graph graph{module};

    // Adding FFT2D
    const auto& input1 = graph.AddInput(tfsc::tosa::Tensor{tfsc::tosa::DataType::float32_t, {2, 2, 2}}, 0);
    const auto& input2 = graph.AddInput(tfsc::tosa::Tensor{tfsc::tosa::DataType::float32_t, {2, 2, 2}}, 1);
    const auto& fft2dOutput = graph.AddFft2dOperator(input1,
                                                     input2,
                                                     tfsc::tosa::Attribute{{0}, tfsc::tosa::DataType::bool_t, {1}},
                                                     tfsc::tosa::Attribute{{0}, tfsc::tosa::DataType::bool_t, {1}},
                                                     tfsc::tosa::Tensor{tfsc::tosa::DataType::float32_t, {2, 2, 2}},
                                                     tfsc::tosa::Tensor{tfsc::tosa::DataType::float32_t, {2, 2, 2}});
    // Adding ADD connected to the two FFT2D outputs
    const auto& graphOutput = graph.AddAddOperator(fft2dOutput[0],
                                                   fft2dOutput[1],
                                                   tfsc::tosa::Tensor{tfsc::tosa::DataType::float32_t, {2, 2, 2}});
    graph.AddOutput(graphOutput, 0);
    graph.FinalizeGraph();

    // Getting and validating regenerated TOSA Operators
    const auto& generatedOps = Spirv2operators(module, defaultOpComparator);
    EXPECT_EQ(generatedOps.size(), 2);

    TosaOperator fft2dExpected = TosaOperator{
        tfsc::tosa::OperatorEnum::Fft2d,
        {{tfsc::tosa::Tensor{tfsc::tosa::DataType::float32_t, {2, 2, 2}}, TosaInputType::Dynamic, 0, 0, 0},
         {tfsc::tosa::Tensor{tfsc::tosa::DataType::float32_t, {2, 2, 2}}, TosaInputType::Dynamic, 0, 0, 1}},
        {tfsc::tosa::Tensor{tfsc::tosa::DataType::float32_t, {2, 2, 2}},
         tfsc::tosa::Tensor{tfsc::tosa::DataType::float32_t, {2, 2, 2}}},
        {tfsc::tosa::Attribute{{0}, tfsc::tosa::DataType::bool_t, {1}},
         tfsc::tosa::Attribute{{0}, tfsc::tosa::DataType::bool_t, {1}}}};
    EXPECT_TRUE(CompareTosaOperatorData(generatedOps[0], fft2dExpected));

    TosaOperator addExpected =
        TosaOperator{tfsc::tosa::OperatorEnum::Add,
                     {{tfsc::tosa::Tensor{tfsc::tosa::DataType::float32_t, {2, 2, 2}}, TosaInputType::Dynamic},
                      {tfsc::tosa::Tensor{tfsc::tosa::DataType::float32_t, {2, 2, 2}}, TosaInputType::Dynamic}},
                     {tfsc::tosa::Tensor{tfsc::tosa::DataType::float32_t, {2, 2, 2}}},
                     {}};
    EXPECT_TRUE(CompareTosaOperatorData(generatedOps[1], addExpected));
}

TEST(Spirv2TosaTest, Spirv2OperatorsComparatorTest)
{
    std::vector<TosaOperator> ops;
    std::vector<TosaOperator> expectedOps;
    for (size_t i = 0; i < 9; ++i)
    {
        TosaOperator op;
        op.op = static_cast<tfsc::tosa::OperatorEnum>(static_cast<size_t>(tfsc::tosa::OperatorEnum::BitwiseAnd) + i);
        op.inputs.emplace_back(tfsc::tosa::Tensor{tfsc::tosa::DataType::uint32_t,
                                                  tfsc::tosa::Tensor::TensorShape{1, static_cast<uint32_t>(i)}});
        op.inputs.emplace_back(tfsc::tosa::Tensor{tfsc::tosa::DataType::uint32_t,
                                                  tfsc::tosa::Tensor::TensorShape{1, static_cast<uint32_t>(i)}});
        op.outputs.emplace_back(tfsc::tosa::Tensor{tfsc::tosa::DataType::uint32_t,
                                                   tfsc::tosa::Tensor::TensorShape{1, static_cast<uint32_t>(i)}});

        ops.push_back(op);
        ops.push_back(op);
        expectedOps.push_back(op);
    }

    EXPECT_TRUE(Spirv2operatorsTest(
        ops,
        expectedOps,
        [](const TosaOperator& lhs, const TosaOperator& rhs) { return lhs.op < rhs.op; },
        true));
}

TEST(Spirv2TosaTest, Spirv2TosaTest)
{
    std::vector<std::string> strings = {
        "const OperatorEnum op = OperatorEnum::Add;\n"
        "const std::vector<Attribute> inputs {{std::initializer_list<uint32_t>{}, DataType::uint32_t, {1}}, "
        "{std::initializer_list<uint32_t>{}, DataType::uint32_t, {1}}};\n"
        "const std::vector<Tensor> outputs {{DataType::uint32_t, {1}}};\n"
        "const std::vector<Attribute> attributes {};",
        "const OperatorEnum op = OperatorEnum::Sub;\n"
        "const std::vector<Attribute> inputs {{std::initializer_list<uint32_t>{}, DataType::uint32_t, {1}}, "
        "{std::initializer_list<uint32_t>{}, DataType::uint32_t, {1}}};\n"
        "const std::vector<Tensor> outputs {{DataType::uint32_t, {1}}};\n"
        "const std::vector<Attribute> attributes {};",
        "const OperatorEnum op = OperatorEnum::ArithmeticRightShift;\n"
        "const std::vector<Attribute> inputs {{std::initializer_list<uint32_t>{}, DataType::uint32_t, {1}}, "
        "{std::initializer_list<uint32_t>{}, DataType::uint32_t, {1}}};\n"
        "const std::vector<Tensor> outputs {{DataType::uint32_t, {1}}};\n"
        "const std::vector<Attribute> attributes {{std::initializer_list<uint32_t>{1}, DataType::uint32_t, {1}}};",
    };
    std::vector<TosaOperator> ops = {
        {tfsc::tosa::OperatorEnum::Add,
         {tfsc::tosa::Tensor{tfsc::tosa::DataType::uint32_t, tfsc::tosa::Tensor::TensorShape{1}},
          tfsc::tosa::Tensor{tfsc::tosa::DataType::uint32_t, tfsc::tosa::Tensor::TensorShape{1}}},
         {tfsc::tosa::Tensor{tfsc::tosa::DataType::uint32_t, tfsc::tosa::Tensor::TensorShape{1}}},
         {}},
        {tfsc::tosa::OperatorEnum::Sub,
         {tfsc::tosa::Tensor{tfsc::tosa::DataType::uint32_t, tfsc::tosa::Tensor::TensorShape{1}},
          {tfsc::tosa::Tensor{tfsc::tosa::DataType::uint32_t, tfsc::tosa::Tensor::TensorShape{1}},
           TosaInputType::GraphConstant}},
         {tfsc::tosa::Tensor{tfsc::tosa::DataType::uint32_t, tfsc::tosa::Tensor::TensorShape{1}}},
         {}},
        {tfsc::tosa::OperatorEnum::ArithmeticRightShift,
         {tfsc::tosa::Tensor{tfsc::tosa::DataType::uint32_t, tfsc::tosa::Tensor::TensorShape{1}},
          tfsc::tosa::Tensor{tfsc::tosa::DataType::uint32_t, tfsc::tosa::Tensor::TensorShape{1}}},
         {tfsc::tosa::Tensor{tfsc::tosa::DataType::uint32_t, tfsc::tosa::Tensor::TensorShape{1}}},
         {tfsc::tosa::Attribute{{1}, tfsc::tosa::DataType::uint32_t, {1}}}}};

    EXPECT_TRUE(Spirv2tosaTest(ops, strings));
}

TEST(Spirv2TosaTest, GetResIdNumberTest)
{
    uint32_t idNumber = 12345;

    tfsc::spirv::Instruction instr0{spv::Op::OpTypeInt, {tfsc::spirv::Operand{idNumber, tfsc::spirv::RES_ID}}};
    tfsc::tosa::ResId resId0{&instr0};
    EXPECT_EQ(GetResIdNumber(resId0), idNumber);

    tfsc::spirv::Instruction instr1{spv::Op::OpExtInst,
                                    {tfsc::spirv::Operand{0u, tfsc::spirv::INSTRUCTION_POINTER},
                                     tfsc::spirv::Operand{idNumber, tfsc::spirv::RES_ID}}};
    tfsc::tosa::ResId resId1{&instr1};
    EXPECT_EQ(GetResIdNumber(resId1), idNumber);

    tfsc::spirv::Instruction instr2{spv::Op::OpAny, {}};
    tfsc::tosa::ResId resId2{&instr2};

    EXPECT_THROW(GetResIdNumber(resId2), std::runtime_error);
}

TEST(Spirv2TosaTest, GetTosaSerializationTypeAndAccumulatorMappings)
{
    EXPECT_EQ(GetTosaSerializationType(tfsc::tosa::DataType::int4_t), ::tosa::DType_INT4);
    EXPECT_EQ(GetTosaSerializationType(tfsc::tosa::DataType::uint8_t), ::tosa::DType_INT8);
    EXPECT_EQ(GetTosaSerializationType(tfsc::tosa::DataType::int8_t), ::tosa::DType_INT8);
    EXPECT_EQ(GetTosaSerializationType(tfsc::tosa::DataType::uint16_t), ::tosa::DType_INT16);
    EXPECT_EQ(GetTosaSerializationType(tfsc::tosa::DataType::int16_t), ::tosa::DType_INT16);
    EXPECT_EQ(GetTosaSerializationType(tfsc::tosa::DataType::uint32_t), ::tosa::DType_INT32);
    EXPECT_EQ(GetTosaSerializationType(tfsc::tosa::DataType::int32_t), ::tosa::DType_INT32);
    EXPECT_EQ(GetTosaSerializationType(tfsc::tosa::DataType::int48_t), ::tosa::DType_INT48);
    EXPECT_EQ(GetTosaSerializationType(tfsc::tosa::DataType::fp8e4m3_t), ::tosa::DType_FP8E4M3);
    EXPECT_EQ(GetTosaSerializationType(tfsc::tosa::DataType::fp8e5m2_t), ::tosa::DType_FP8E5M2);
    EXPECT_EQ(GetTosaSerializationType(tfsc::tosa::DataType::float16_t), ::tosa::DType_FP16);
    EXPECT_EQ(GetTosaSerializationType(tfsc::tosa::DataType::float32_t), ::tosa::DType_FP32);
    EXPECT_EQ(GetTosaSerializationType(tfsc::tosa::DataType::bfloat16_t), ::tosa::DType_BF16);
    EXPECT_EQ(GetTosaSerializationType(tfsc::tosa::DataType::bool_t), ::tosa::DType_BOOL);
    EXPECT_EQ(GetTosaSerializationType(tfsc::tosa::DataType::int64_t), ::tosa::DType_UNKNOWN);
    EXPECT_EQ(GetTosaSerializationType(tfsc::tosa::DataType::null_t), ::tosa::DType_UNKNOWN);

    EXPECT_EQ(GetTosaAccType(1), ::tosa::DType_INT32);
    EXPECT_EQ(GetTosaAccType(2), ::tosa::DType_FP16);
    EXPECT_EQ(GetTosaAccType(3), ::tosa::DType_FP32);
    EXPECT_EQ(GetTosaAccType(4), ::tosa::DType_INT48);
    EXPECT_EQ(GetTosaAccType(0), ::tosa::DType_UNKNOWN);
    EXPECT_EQ(GetTosaAccType(99), ::tosa::DType_UNKNOWN);
}

TEST(Spirv2TosaTest, OpGeneratorParsesFP8E4M3Type)
{
    tfsc::spirv::Instruction fp8e4m3Type{
        spv::Op::OpTypeFloat,
        {tfsc::spirv::Operand{},
         tfsc::spirv::Operand{8u},
         tfsc::spirv::Operand{static_cast<uint32_t>(spv::FPEncoding::FPEncodingFloat8E4M3EXT)}}};

    EXPECT_EQ(testutils::GetDataTypeFromInstruction(fp8e4m3Type), tfsc::tosa::DataType::fp8e4m3_t);
}

TEST(Spirv2TosaTest, OpGeneratorParsesFP8E5M2Type)
{
    tfsc::spirv::Instruction fp8e5m2Type{
        spv::Op::OpTypeFloat,
        {tfsc::spirv::Operand{},
         tfsc::spirv::Operand{8u},
         tfsc::spirv::Operand{static_cast<uint32_t>(spv::FPEncoding::FPEncodingFloat8E5M2EXT)}}};

    EXPECT_EQ(testutils::GetDataTypeFromInstruction(fp8e5m2Type), tfsc::tosa::DataType::fp8e5m2_t);
}

TEST(Spirv2TosaTest, OpGeneratorExtractsFP8E4M3MaxPool2d)
{
    const auto module = tfsc::CreateModule();
    tfsc::tosa::Graph graph{module};

    const auto input =
        graph.AddInput(tfsc::tosa::Tensor{tfsc::tosa::DataType::fp8e4m3_t, {1, 1, 4, 4}}, 0);
    const auto kernel = tfsc::tosa::Attribute{{2, 2}, tfsc::tosa::DataType::uint32_t, {2}};
    const auto stride = tfsc::tosa::Attribute{{2, 2}, tfsc::tosa::DataType::uint32_t, {2}};
    const auto pad = tfsc::tosa::Attribute{{0, 0, 0, 0}, tfsc::tosa::DataType::uint32_t, {4}};
    const auto nanMode = tfsc::tosa::Attribute{
        {static_cast<uint32_t>(::tosa::NanPropagationMode_PROPAGATE)}, tfsc::tosa::DataType::uint32_t, {1}};
    const auto output = graph.AddMaxPool2dOperator(input,
                                                   kernel,
                                                   stride,
                                                   pad,
                                                   nanMode,
                                                   tfsc::tosa::Tensor{tfsc::tosa::DataType::fp8e4m3_t, {1, 1, 2, 2}});
    graph.AddOutput(output, 0);
    graph.FinalizeGraph();

    const auto generatedOps = testutils::Spirv2operators(module, testutils::defaultOpComparator);

    ASSERT_EQ(generatedOps.size(), 1);
    const auto& op = generatedOps[0];
    EXPECT_EQ(op.op, tfsc::tosa::OperatorEnum::MaxPool2d);
    ASSERT_EQ(op.inputs.size(), 1);
    EXPECT_EQ(op.inputs[0], (tfsc::tosa::Tensor{tfsc::tosa::DataType::fp8e4m3_t, {1, 1, 4, 4}}));
    ASSERT_EQ(op.outputs.size(), 1);
    EXPECT_EQ(op.outputs[0], (tfsc::tosa::Tensor{tfsc::tosa::DataType::fp8e4m3_t, {1, 1, 2, 2}}));
    ASSERT_EQ(op.attributes.size(), 4);
    EXPECT_EQ(op.attributes[0], kernel);
    EXPECT_EQ(op.attributes[1], stride);
    EXPECT_EQ(op.attributes[2], pad);
    EXPECT_EQ(op.attributes[3], nanMode);

    const auto opString = testutils::OperatorToString(op);
    EXPECT_NE(opString.find("DataType::fp8e4m3_t"), std::string::npos);
    EXPECT_NE(opString.find("OperatorEnum::MaxPool2d"), std::string::npos);

    const auto graphDefinition = testutils::OperatorToGraphDefinition(op);
    EXPECT_NE(graphDefinition.find("AddMaxPool2dOperator"), std::string::npos);
    EXPECT_NE(graphDefinition.find("DataType::fp8e4m3_t"), std::string::npos);
}

TEST(Spirv2TosaTest, OpGeneratorExtractsFP8E5M2MaxPool2d)
{
    const auto module = tfsc::CreateModule();
    tfsc::tosa::Graph graph{module};

    const auto input =
        graph.AddInput(tfsc::tosa::Tensor{tfsc::tosa::DataType::fp8e5m2_t, {1, 1, 4, 4}}, 0);
    const auto kernel = tfsc::tosa::Attribute{{2, 2}, tfsc::tosa::DataType::uint32_t, {2}};
    const auto stride = tfsc::tosa::Attribute{{2, 2}, tfsc::tosa::DataType::uint32_t, {2}};
    const auto pad = tfsc::tosa::Attribute{{0, 0, 0, 0}, tfsc::tosa::DataType::uint32_t, {4}};
    const auto nanMode = tfsc::tosa::Attribute{
        {static_cast<uint32_t>(::tosa::NanPropagationMode_PROPAGATE)}, tfsc::tosa::DataType::uint32_t, {1}};
    const auto output = graph.AddMaxPool2dOperator(input,
                                                   kernel,
                                                   stride,
                                                   pad,
                                                   nanMode,
                                                   tfsc::tosa::Tensor{tfsc::tosa::DataType::fp8e5m2_t, {1, 1, 2, 2}});
    graph.AddOutput(output, 0);
    graph.FinalizeGraph();

    const auto generatedOps = testutils::Spirv2operators(module, testutils::defaultOpComparator);

    ASSERT_EQ(generatedOps.size(), 1);
    const auto& op = generatedOps[0];
    EXPECT_EQ(op.op, tfsc::tosa::OperatorEnum::MaxPool2d);
    ASSERT_EQ(op.inputs.size(), 1);
    EXPECT_EQ(op.inputs[0], (tfsc::tosa::Tensor{tfsc::tosa::DataType::fp8e5m2_t, {1, 1, 4, 4}}));
    ASSERT_EQ(op.outputs.size(), 1);
    EXPECT_EQ(op.outputs[0], (tfsc::tosa::Tensor{tfsc::tosa::DataType::fp8e5m2_t, {1, 1, 2, 2}}));
    ASSERT_EQ(op.attributes.size(), 4);
    EXPECT_EQ(op.attributes[0], kernel);
    EXPECT_EQ(op.attributes[1], stride);
    EXPECT_EQ(op.attributes[2], pad);
    EXPECT_EQ(op.attributes[3], nanMode);

    const auto opString = testutils::OperatorToString(op);
    EXPECT_NE(opString.find("DataType::fp8e5m2_t"), std::string::npos);
    EXPECT_NE(opString.find("OperatorEnum::MaxPool2d"), std::string::npos);

    const auto graphDefinition = testutils::OperatorToGraphDefinition(op);
    EXPECT_NE(graphDefinition.find("AddMaxPool2dOperator"), std::string::npos);
    EXPECT_NE(graphDefinition.find("DataType::fp8e5m2_t"), std::string::npos);
}

TEST(Spirv2TosaTest, GetTosaAttributeCreatesStructuredAttributes)
{
    {
        const auto attribute = GetTosaAttribute(
            tfsc::tosa::OperatorEnum::ArgMax,
            {tfsc::tosa::Attribute{{3}, tfsc::tosa::DataType::int32_t, {1}},
             tfsc::tosa::Attribute{std::vector<uint32_t>{static_cast<uint32_t>(::tosa::NanPropagationMode_IGNORE)},
                                   tfsc::tosa::DataType::int32_t,
                                   {1}}});
        const auto* typed = dynamic_cast<::tosa::TosaArgMaxAttribute*>(attribute.get());
        ASSERT_NE(typed, nullptr);
        EXPECT_EQ(typed->axis(), 3);
        EXPECT_EQ(typed->nan_mode(), ::tosa::NanPropagationMode_IGNORE);
    }
    {
        const auto attribute =
            GetTosaAttribute(tfsc::tosa::OperatorEnum::AvgPool2d,
                             {tfsc::tosa::Attribute{{2, 3}, tfsc::tosa::DataType::int32_t, {2}},
                              tfsc::tosa::Attribute{{4, 5}, tfsc::tosa::DataType::int32_t, {2}},
                              tfsc::tosa::Attribute{{6, 7, 8, 9}, tfsc::tosa::DataType::int32_t, {4}},
                              tfsc::tosa::Attribute{{2}, tfsc::tosa::DataType::int32_t, {1}}});
        const auto* typed = dynamic_cast<::tosa::TosaAvgPool2dAttribute*>(attribute.get());
        ASSERT_NE(typed, nullptr);
        EXPECT_EQ(typed->kernel(), std::vector<int32_t>({2, 3}));
        EXPECT_EQ(typed->stride(), std::vector<int32_t>({4, 5}));
        EXPECT_EQ(typed->pad(), std::vector<int32_t>({6, 7, 8, 9}));
        EXPECT_EQ(typed->acc_type(), ::tosa::DType_FP16);
    }
    {
        const auto attribute =
            GetTosaAttribute(tfsc::tosa::OperatorEnum::Conv2d,
                             {tfsc::tosa::Attribute{{1, 1, 2, 2}, tfsc::tosa::DataType::int32_t, {4}},
                              tfsc::tosa::Attribute{{3, 4}, tfsc::tosa::DataType::int32_t, {2}},
                              tfsc::tosa::Attribute{{5, 6}, tfsc::tosa::DataType::int32_t, {2}},
                              tfsc::tosa::Attribute{{4}, tfsc::tosa::DataType::int32_t, {1}},
                              tfsc::tosa::Attribute{{1}, tfsc::tosa::DataType::bool_t, {1}}});
        const auto* typed = dynamic_cast<::tosa::TosaConv2dAttribute*>(attribute.get());
        ASSERT_NE(typed, nullptr);
        EXPECT_EQ(typed->pad(), std::vector<int32_t>({1, 1, 2, 2}));
        EXPECT_EQ(typed->stride(), std::vector<int32_t>({3, 4}));
        EXPECT_EQ(typed->dilation(), std::vector<int32_t>({5, 6}));
        EXPECT_TRUE(typed->local_bound());
        EXPECT_EQ(typed->acc_type(), ::tosa::DType_INT48);
    }
    {
        const auto attribute = GetTosaAttribute(tfsc::tosa::OperatorEnum::Fft2d,
                                                {tfsc::tosa::Attribute{{1}, tfsc::tosa::DataType::bool_t, {1}},
                                                 tfsc::tosa::Attribute{{0}, tfsc::tosa::DataType::bool_t, {1}}});
        const auto* typed = dynamic_cast<::tosa::TosaFFT2dAttribute*>(attribute.get());
        ASSERT_NE(typed, nullptr);
        EXPECT_TRUE(typed->inverse());
        EXPECT_FALSE(typed->local_bound());
    }
    {
        const auto attribute = GetTosaAttribute(tfsc::tosa::OperatorEnum::TransposeConv2d,
                                                {tfsc::tosa::Attribute{{7, 8}, tfsc::tosa::DataType::int32_t, {2}},
                                                 tfsc::tosa::Attribute{{9, 10}, tfsc::tosa::DataType::int32_t, {2}},
                                                 tfsc::tosa::Attribute{{3}, tfsc::tosa::DataType::int32_t, {1}},
                                                 tfsc::tosa::Attribute{{1}, tfsc::tosa::DataType::bool_t, {1}}});
        const auto* typed = dynamic_cast<::tosa::TosaTransposeConv2dAttribute*>(attribute.get());
        ASSERT_NE(typed, nullptr);
        EXPECT_EQ(typed->out_pad(), std::vector<int32_t>({7, 8}));
        EXPECT_EQ(typed->stride(), std::vector<int32_t>({9, 10}));
        EXPECT_TRUE(typed->local_bound());
        EXPECT_EQ(typed->acc_type(), ::tosa::DType_FP32);
    }
    {
        const auto attribute = GetTosaAttribute(
            tfsc::tosa::OperatorEnum::Clamp,
            {tfsc::tosa::Attribute{{1, 2}, tfsc::tosa::DataType::uint8_t, {2}},
             tfsc::tosa::Attribute{{3, 4}, tfsc::tosa::DataType::uint8_t, {2}},
             tfsc::tosa::Attribute{std::vector<uint32_t>{static_cast<uint32_t>(::tosa::NanPropagationMode_PROPAGATE)},
                                   tfsc::tosa::DataType::int32_t,
                                   {1}}});
        const auto* typed = dynamic_cast<::tosa::TosaClampAttribute*>(attribute.get());
        ASSERT_NE(typed, nullptr);
        EXPECT_EQ(typed->min_val(), std::vector<uint8_t>({1, 2}));
        EXPECT_EQ(typed->max_val(), std::vector<uint8_t>({3, 4}));
        EXPECT_EQ(typed->nan_mode(), ::tosa::NanPropagationMode_PROPAGATE);
    }
    {
        const auto attribute = GetTosaAttribute(
            tfsc::tosa::OperatorEnum::Clamp,
            {tfsc::tosa::Attribute{std::vector<uint32_t>{0x00001234}, tfsc::tosa::DataType::bfloat16_t, {1}},
             tfsc::tosa::Attribute{std::vector<uint32_t>{0x00005678}, tfsc::tosa::DataType::bfloat16_t, {1}},
             tfsc::tosa::Attribute{std::vector<uint32_t>{static_cast<uint32_t>(::tosa::NanPropagationMode_PROPAGATE)},
                                   tfsc::tosa::DataType::int32_t,
                                   {1}}});
        const auto* typed = dynamic_cast<::tosa::TosaClampAttribute*>(attribute.get());
        ASSERT_NE(typed, nullptr);
        EXPECT_EQ(typed->min_val(), std::vector<uint8_t>({0x34, 0x12}));
        EXPECT_EQ(typed->max_val(), std::vector<uint8_t>({0x78, 0x56}));
        EXPECT_EQ(typed->nan_mode(), ::tosa::NanPropagationMode_PROPAGATE);
    }
}

TEST(Spirv2TosaTest, GetTosaAttributeCreatesScalarAndFallbackAttributes)
{
    {
        const auto attribute = GetTosaAttribute(tfsc::tosa::OperatorEnum::ArithmeticRightShift,
                                                {tfsc::tosa::Attribute{{1}, tfsc::tosa::DataType::bool_t, {1}}});
        const auto* typed = dynamic_cast<::tosa::TosaArithmeticRightShiftAttribute*>(attribute.get());
        ASSERT_NE(typed, nullptr);
        EXPECT_TRUE(typed->round());
    }
    {
        const auto attribute = GetTosaAttribute(
            tfsc::tosa::OperatorEnum::Maximum,
            {tfsc::tosa::Attribute{std::vector<uint32_t>{static_cast<uint32_t>(::tosa::NanPropagationMode_IGNORE)},
                                   tfsc::tosa::DataType::int32_t,
                                   {1}}});
        const auto* typed = dynamic_cast<::tosa::TosaMaximumAttribute*>(attribute.get());
        ASSERT_NE(typed, nullptr);
        EXPECT_EQ(typed->nan_mode(), ::tosa::NanPropagationMode_IGNORE);
    }
    {
        const auto attribute = GetTosaAttribute(
            tfsc::tosa::OperatorEnum::ReduceMax,
            {tfsc::tosa::Attribute{{5}, tfsc::tosa::DataType::int32_t, {1}},
             tfsc::tosa::Attribute{std::vector<uint32_t>{static_cast<uint32_t>(::tosa::NanPropagationMode_PROPAGATE)},
                                   tfsc::tosa::DataType::int32_t,
                                   {1}}});
        const auto* typed = dynamic_cast<::tosa::TosaReduceMaxAttribute*>(attribute.get());
        ASSERT_NE(typed, nullptr);
        EXPECT_EQ(typed->axis(), 5);
        EXPECT_EQ(typed->nan_mode(), ::tosa::NanPropagationMode_PROPAGATE);
    }
    {
        const auto attribute = GetTosaAttribute(tfsc::tosa::OperatorEnum::Reverse,
                                                {tfsc::tosa::Attribute{{2}, tfsc::tosa::DataType::int32_t, {1}}});
        const auto* typed = dynamic_cast<::tosa::TosaReverseAttribute*>(attribute.get());
        ASSERT_NE(typed, nullptr);
        EXPECT_EQ(typed->axis(), 2);
    }
    {
        const auto attribute = GetTosaAttribute(tfsc::tosa::OperatorEnum::Transpose,
                                                {tfsc::tosa::Attribute{{2, 0, 1}, tfsc::tosa::DataType::int32_t, {3}}});
        const auto* typed = dynamic_cast<::tosa::TosaTransposeAttribute*>(attribute.get());
        ASSERT_NE(typed, nullptr);
        EXPECT_EQ(typed->perms(), std::vector<int32_t>({2, 0, 1}));
    }
    {
        const auto attribute = GetTosaAttribute(
            tfsc::tosa::OperatorEnum::Resize,
            {tfsc::tosa::Attribute{std::vector<uint32_t>{static_cast<uint32_t>(::tosa::ResizeMode_BILINEAR)},
                                   tfsc::tosa::DataType::int32_t,
                                   {1}}});
        const auto* typed = dynamic_cast<::tosa::TosaResizeAttribute*>(attribute.get());
        ASSERT_NE(typed, nullptr);
        EXPECT_EQ(typed->mode(), ::tosa::ResizeMode_BILINEAR);
    }
    {
        const auto attribute = GetTosaAttribute(
            tfsc::tosa::OperatorEnum::Rescale,
            {tfsc::tosa::Attribute{{1}, tfsc::tosa::DataType::bool_t, {1}},
             tfsc::tosa::Attribute{std::vector<uint32_t>{static_cast<uint32_t>(::tosa::RoundingMode_DOUBLE_ROUND)},
                                   tfsc::tosa::DataType::int32_t,
                                   {1}},
             tfsc::tosa::Attribute{{0}, tfsc::tosa::DataType::bool_t, {1}},
             tfsc::tosa::Attribute{{1}, tfsc::tosa::DataType::bool_t, {1}},
             tfsc::tosa::Attribute{{0}, tfsc::tosa::DataType::bool_t, {1}}});
        const auto* typed = dynamic_cast<::tosa::TosaRescaleAttribute*>(attribute.get());
        ASSERT_NE(typed, nullptr);
        EXPECT_TRUE(typed->scale32());
        EXPECT_EQ(typed->rounding_mode(), ::tosa::RoundingMode_DOUBLE_ROUND);
        EXPECT_FALSE(typed->per_channel());
        EXPECT_TRUE(typed->input_unsigned());
        EXPECT_FALSE(typed->output_unsigned());
    }
    {
        const auto attribute = GetTosaAttribute(static_cast<tfsc::tosa::OperatorEnum>(999), {});
        EXPECT_NE(dynamic_cast<::tosa::TosaNoneAttribute*>(attribute.get()), nullptr);
    }
}

TEST(Spirv2TosaTest, TensorNamingAndSerializationOperatorSorting)
{
    EXPECT_EQ(GetTosaSerializationTensorName(7, 2, {{7, "named_tensor"}}, "tensor_"), "named_tensor");
    EXPECT_EQ(GetTosaSerializationTensorName(8, 1, {}, "tensor_"), "tensor_8_1");

    ::tosa::TosaAddAttribute addAttribute;
    ::tosa::TosaAbsAttribute absAttribute;
    std::vector<std::unique_ptr<::tosa::TosaSerializationOperator>> operators;
    operators.push_back(std::make_unique<::tosa::TosaSerializationOperator>(::tosa::Op_ABS,
                                                                            ::tosa::Attribute_AbsAttribute,
                                                                            &absAttribute,
                                                                            std::vector<std::string>{"mid"},
                                                                            std::vector<std::string>{"out"},
                                                                            ::tosa::TosaOpLocation{}));
    operators.push_back(std::make_unique<::tosa::TosaSerializationOperator>(::tosa::Op_CONST,
                                                                            ::tosa::TosaNoneAttribute{},
                                                                            std::vector<std::string>{},
                                                                            std::vector<std::string>{"const0"},
                                                                            ::tosa::TosaOpLocation{}));
    operators.push_back(
        std::make_unique<::tosa::TosaSerializationOperator>(::tosa::Op_ADD,
                                                            ::tosa::Attribute_AddAttribute,
                                                            &addAttribute,
                                                            std::vector<std::string>{"input0", "const0"},
                                                            std::vector<std::string>{"mid"},
                                                            ::tosa::TosaOpLocation{}));

    std::vector<std::string> graphInputNames{"input0"};
    SortTosaSerializationOperators(operators, graphInputNames);

    ASSERT_EQ(operators.size(), 3U);
    EXPECT_EQ(operators[0]->GetOp(), ::tosa::Op_CONST);
    EXPECT_EQ(operators[1]->GetOp(), ::tosa::Op_ADD);
    EXPECT_EQ(operators[2]->GetOp(), ::tosa::Op_ABS);
}

TEST(Spirv2TosaTest, GetTosaSerializationOperatorBasicTest)
{
    TosaOperator op{tfsc::tosa::OperatorEnum::Add,
                    {{{tfsc::tosa::DataType::uint32_t, {1, 2, 3, 4}}, TosaInputType::Dynamic, 1, 0},
                     {{tfsc::tosa::DataType::uint32_t, {1, 2, 3, 4}}, TosaInputType::Dynamic, 2, 0}},
                    {{{tfsc::tosa::DataType::uint32_t, {1, 2, 3, 4}}, 3, 0}},
                    {}};

    std::vector<std::unique_ptr<::tosa::TosaSerializationOperator>> operators;
    std::map<std::string, std::unique_ptr<::tosa::TosaSerializationTensor>> tensors;
    std::vector<std::unique_ptr<::tosa::TosaSerializationShape>> shapes;
    std::set<std::string> dynamicInputNames, dynamicOutputNames;

    GetTosaSerializationOperator(op, operators, tensors, shapes, dynamicInputNames, dynamicOutputNames);

    EXPECT_EQ(operators.size(), 1);
    EXPECT_EQ(tensors.size(), 3);

    // Checking generated operator
    EXPECT_EQ(operators[0]->GetOp(), ::tosa::Op_ADD);
    EXPECT_EQ(operators[0]->GetAttributeType(), ::tosa::Attribute_AddAttribute);
    EXPECT_NE(dynamic_cast<tosa::TosaAddAttribute*>(operators[0]->GetAttribute()), nullptr);
    EXPECT_TRUE(CompareVectors(operators[0]->GetInputNames(), {dynamicInputNames.begin(), dynamicInputNames.end()}));
    EXPECT_TRUE(CompareVectors(operators[0]->GetOutputNames(), {dynamicOutputNames.begin(), dynamicOutputNames.end()}));

    // Checking generated tensors
    for (const auto& tensor : tensors)
    {
        EXPECT_EQ(tensor.second->GetName(), tensor.first);
        EXPECT_EQ(tensor.second->GetShape(), std::vector<int32_t>({1, 2, 3, 4}));
        EXPECT_EQ(tensor.second->GetDtype(), ::tosa::DType::DType_INT32);
        EXPECT_EQ(tensor.second->GetVariable(), false);
        const auto& data = tensor.second->GetData();
        for (uint8_t byte : data)
        {
            EXPECT_EQ(byte, 0);
        }
        EXPECT_EQ(tensor.second->GetIsUnranked(), false);
        EXPECT_EQ(tensor.second->GetVariableName(), "");
    }
}

TEST(Spirv2TosaTest, GetTosaSerializationOperatorMultipleTest)
{
    TosaOperator op1{tfsc::tosa::OperatorEnum::Add,
                     {{{tfsc::tosa::DataType::uint32_t, {1, 2, 3, 4}}, TosaInputType::Dynamic, 1, 0},
                      {{tfsc::tosa::DataType::uint32_t, {1, 2, 3, 4}}, TosaInputType::Dynamic, 2, 0}},
                     {{{tfsc::tosa::DataType::uint32_t, {1, 2, 3, 4}}, 4, 0}},
                     {}};
    TosaOperator op2{tfsc::tosa::OperatorEnum::Sub,
                     {{{tfsc::tosa::DataType::uint32_t, {1, 2, 3, 4}}, TosaInputType::Dynamic, 2, 0},
                      {{tfsc::tosa::DataType::uint32_t, {1, 2, 3, 4}}, TosaInputType::Dynamic, 3, 0}},
                     {{{tfsc::tosa::DataType::uint32_t, {1, 2, 3, 4}}, 5, 0}},
                     {}};
    TosaOperator op3{tfsc::tosa::OperatorEnum::Concat,
                     {{{tfsc::tosa::DataType::uint32_t, {1, 2, 3, 4}}, TosaInputType::Dynamic, 4, 0},
                      {{tfsc::tosa::DataType::uint32_t, {1, 2, 3, 4}}, TosaInputType::Dynamic, 5, 0}},
                     {{{tfsc::tosa::DataType::uint32_t, {2, 2, 3, 4}}, 6, 0}},
                     {tfsc::tosa::Attribute{{0}, tfsc::tosa::DataType::int32_t, {1}}}};
    TosaOperator op4{tfsc::tosa::OperatorEnum::Abs,
                     {{{tfsc::tosa::DataType::uint32_t, {1, 2, 3, 4}}, TosaInputType::Dynamic, 5, 0}},
                     {{{tfsc::tosa::DataType::uint32_t, {1, 2, 3, 4}}, 7, 0}},
                     {}};

    std::vector<std::unique_ptr<::tosa::TosaSerializationOperator>> operators;
    std::map<std::string, std::unique_ptr<::tosa::TosaSerializationTensor>> tensors;
    std::vector<std::unique_ptr<::tosa::TosaSerializationShape>> shapes;
    std::set<std::string> dynamicInputNames, dynamicOutputNames;

    GetTosaSerializationOperator(op1, operators, tensors, shapes, dynamicInputNames, dynamicOutputNames);
    GetTosaSerializationOperator(op2, operators, tensors, shapes, dynamicInputNames, dynamicOutputNames);
    GetTosaSerializationOperator(op3, operators, tensors, shapes, dynamicInputNames, dynamicOutputNames);
    GetTosaSerializationOperator(op4, operators, tensors, shapes, dynamicInputNames, dynamicOutputNames);

    EXPECT_EQ(operators.size(), 4);
    EXPECT_EQ(tensors.size(), 7);

    // Checking generated operators
    EXPECT_EQ(operators[0]->GetOp(), ::tosa::Op_ADD);
    EXPECT_EQ(operators[1]->GetOp(), ::tosa::Op_SUB);
    EXPECT_EQ(operators[2]->GetOp(), ::tosa::Op_CONCAT);
    EXPECT_EQ(operators[3]->GetOp(), ::tosa::Op_ABS);

    EXPECT_EQ(operators[0]->GetAttributeType(), ::tosa::Attribute_AddAttribute);
    EXPECT_EQ(operators[1]->GetAttributeType(), ::tosa::Attribute_SubAttribute);
    EXPECT_EQ(operators[2]->GetAttributeType(), ::tosa::Attribute_ConcatAttribute);
    EXPECT_EQ(operators[3]->GetAttributeType(), ::tosa::Attribute_AbsAttribute);

    EXPECT_NE(dynamic_cast<tosa::TosaAddAttribute*>(operators[0]->GetAttribute()), nullptr);
    EXPECT_NE(dynamic_cast<tosa::TosaSubAttribute*>(operators[1]->GetAttribute()), nullptr);
    EXPECT_NE(dynamic_cast<tosa::TosaConcatAttribute*>(operators[2]->GetAttribute()), nullptr);
    EXPECT_NE(dynamic_cast<tosa::TosaAbsAttribute*>(operators[3]->GetAttribute()), nullptr);

    EXPECT_EQ(dynamic_cast<tosa::TosaConcatAttribute*>(operators[2]->GetAttribute())->axis(), 0);

    EXPECT_TRUE(CompareVectors(operators[0]->GetInputNames(), {"tensor_1_0", "tensor_2_0"}));
    EXPECT_TRUE(CompareVectors(operators[0]->GetOutputNames(), {"tensor_4_0"}));
    EXPECT_TRUE(CompareVectors(operators[1]->GetInputNames(), {"tensor_2_0", "tensor_3_0"}));
    EXPECT_TRUE(CompareVectors(operators[1]->GetOutputNames(), {"tensor_5_0"}));
    EXPECT_TRUE(CompareVectors(operators[2]->GetInputNames(), {"tensor_4_0", "tensor_5_0"}));
    EXPECT_TRUE(CompareVectors(operators[2]->GetOutputNames(), {"tensor_6_0"}));
    EXPECT_TRUE(CompareVectors(operators[3]->GetInputNames(), {"tensor_5_0"}));
    EXPECT_TRUE(CompareVectors(operators[3]->GetOutputNames(), {"tensor_7_0"}));

    std::vector<std::vector<int32_t>> expectedShapes{{1, 2, 3, 4},
                                                     {1, 2, 3, 4},
                                                     {1, 2, 3, 4},
                                                     {1, 2, 3, 4},
                                                     {1, 2, 3, 4},
                                                     {2, 2, 3, 4},
                                                     {1, 2, 3, 4}};
    EXPECT_EQ(expectedShapes.size(), tensors.size());
    for (size_t i = 0; i < expectedShapes.size(); ++i)
    {
        std::string tensorName = "tensor_" + std::to_string(i + 1) + "_0";
        EXPECT_TRUE(tensors.find(tensorName) != tensors.end());
        EXPECT_EQ(tensors[tensorName]->GetName(), tensorName);
        EXPECT_EQ(tensors[tensorName]->GetShape(), expectedShapes[i]);
        EXPECT_EQ(tensors[tensorName]->GetDtype(), ::tosa::DType::DType_INT32);
        EXPECT_EQ(tensors[tensorName]->GetVariable(), false);
        const auto& data = tensors[tensorName]->GetData();
        for (uint8_t byte : data)
        {
            EXPECT_EQ(byte, 0);
        }
        EXPECT_EQ(tensors[tensorName]->GetIsUnranked(), false);
        EXPECT_EQ(tensors[tensorName]->GetVariableName(), "");
    }
}

TEST(Spirv2TosaTest, GetTosaSerializationOperatorTensorNameTest)
{
    TosaOperator op1{tfsc::tosa::OperatorEnum::Add,
                     {{{tfsc::tosa::DataType::uint32_t, {1, 2, 3, 4}}, TosaInputType::Dynamic, 1, 0},
                      {{tfsc::tosa::DataType::uint32_t, {1, 2, 3, 4}}, TosaInputType::Dynamic, 2, 0}},
                     {{{tfsc::tosa::DataType::uint32_t, {1, 2, 3, 4}}, 3, 0}},
                     {}};
    TosaOperator op2{tfsc::tosa::OperatorEnum::Sub,
                     {{{tfsc::tosa::DataType::uint32_t, {1, 2, 3, 4}}, TosaInputType::Dynamic, 3, 0},
                      {{tfsc::tosa::DataType::uint32_t, {1, 2, 3, 4}}, TosaInputType::Dynamic, 4, 0}},
                     {{{tfsc::tosa::DataType::uint32_t, {1, 2, 3, 4}}, 5, 0}},
                     {}};

    std::vector<std::unique_ptr<::tosa::TosaSerializationOperator>> operators;
    std::map<std::string, std::unique_ptr<::tosa::TosaSerializationTensor>> tensors;
    std::vector<std::unique_ptr<::tosa::TosaSerializationShape>> shapes;
    std::set<std::string> dynamicInputNames, dynamicOutputNames;

    std::map<uint32_t, std::string> tensorNameMap;
    tensorNameMap[1] = "input0";
    tensorNameMap[2] = "input1";
    tensorNameMap[4] = "input2";
    tensorNameMap[5] = "output0";

    GetTosaSerializationOperator(op1,
                                 operators,
                                 tensors,
                                 shapes,
                                 dynamicInputNames,
                                 dynamicOutputNames,
                                 {},
                                 tensorNameMap,
                                 "TENSOR:");
    GetTosaSerializationOperator(op2,
                                 operators,
                                 tensors,
                                 shapes,
                                 dynamicInputNames,
                                 dynamicOutputNames,
                                 {},
                                 tensorNameMap,
                                 "TENSOR:");

    EXPECT_EQ(operators.size(), 2);
    EXPECT_EQ(tensors.size(), 5);

    // Checking generated operators
    EXPECT_EQ(operators[0]->GetOp(), ::tosa::Op_ADD);
    EXPECT_EQ(operators[1]->GetOp(), ::tosa::Op_SUB);
    EXPECT_EQ(operators[0]->GetAttributeType(), ::tosa::Attribute_AddAttribute);
    EXPECT_EQ(operators[1]->GetAttributeType(), ::tosa::Attribute_SubAttribute);
    EXPECT_NE(dynamic_cast<tosa::TosaAddAttribute*>(operators[0]->GetAttribute()), nullptr);
    EXPECT_NE(dynamic_cast<tosa::TosaSubAttribute*>(operators[1]->GetAttribute()), nullptr);

    // Checking tensor names
    EXPECT_TRUE(CompareVectors(operators[0]->GetInputNames(), {"input0", "input1"}));
    EXPECT_TRUE(CompareVectors(operators[0]->GetOutputNames(), {"TENSOR:3_0"}));
    EXPECT_TRUE(CompareVectors(operators[1]->GetInputNames(), {"input2", "TENSOR:3_0"}));
    EXPECT_TRUE(CompareVectors(operators[1]->GetOutputNames(), {"output0"}));
}

TEST(Spirv2TosaTest, GetTosaSerializationOperatorConstantTest)
{
    std::vector<uint32_t> tensorConstData{1, 2, 3, 4, 5, 6, 7, 8, 1, 2, 3, 4, 5, 6, 7, 8, 1, 2, 3, 4, 5, 6,
                                          7, 8, 1, 2, 3, 4, 5, 6, 7, 8, 1, 2, 3, 4, 5, 6, 7, 8, 1, 2, 3, 4,
                                          5, 6, 7, 8, 1, 2, 3, 4, 5, 6, 7, 8, 1, 2, 3, 4, 5, 6, 7, 8};
    TosaOperator op1{tfsc::tosa::OperatorEnum::Add,
                     {{{tfsc::tosa::DataType::uint32_t, {1, 1, 8, 8}}, TosaInputType::Dynamic, 1, 0},
                      {tfsc::tosa::Attribute{tensorConstData, tfsc::tosa::DataType::uint32_t, {1, 1, 8, 8}},
                       TosaInputType::TensorConstant,
                       2,
                       0}},
                     {{{tfsc::tosa::DataType::uint32_t, {1, 1, 8, 8}}, 3, 0}},
                     {}};
    TosaOperator op2{tfsc::tosa::OperatorEnum::Conv2d,
                     {{{tfsc::tosa::DataType::uint32_t, {1, 1, 8, 8}}, TosaInputType::Dynamic, 3, 0},
                      {{tfsc::tosa::DataType::uint32_t, {1, 1, 4, 4}}, TosaInputType::GraphConstant, 4, 0, 0},
                      {{tfsc::tosa::DataType::uint32_t, {16}}, TosaInputType::GraphConstant, 5, 0, 1},
                      {{{0}, tfsc::tosa::DataType::uint32_t, {1}}, TosaInputType::TensorConstant, 6, 0},
                      {{{0}, tfsc::tosa::DataType::uint32_t, {1}}, TosaInputType::TensorConstant, 7, 0}},
                     {{{tfsc::tosa::DataType::uint32_t, {1, 1, 8, 8}}, 8, 0}},
                     {tfsc::tosa::Attribute{{1, 1, 1, 1}},
                      tfsc::tosa::Attribute{{8, 8}},
                      tfsc::tosa::Attribute{{0, 0}},
                      tfsc::tosa::Attribute{{1}},
                      tfsc::tosa::Attribute{{0}, tfsc::tosa::DataType::bool_t}}};

    std::vector<std::vector<uint32_t>> graphConstants;
    graphConstants.push_back({1, 2, 3, 4, 1, 2, 3, 4, 1, 2, 3, 4, 1, 2, 3, 4});
    graphConstants.push_back({1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16});

    std::vector<std::unique_ptr<::tosa::TosaSerializationOperator>> operators;
    std::map<std::string, std::unique_ptr<::tosa::TosaSerializationTensor>> tensors;
    std::vector<std::unique_ptr<::tosa::TosaSerializationShape>> shapes;
    std::set<std::string> dynamicInputNames, dynamicOutputNames;

    GetTosaSerializationOperator(op1,
                                 operators,
                                 tensors,
                                 shapes,
                                 dynamicInputNames,
                                 dynamicOutputNames,
                                 graphConstants);
    GetTosaSerializationOperator(op2,
                                 operators,
                                 tensors,
                                 shapes,
                                 dynamicInputNames,
                                 dynamicOutputNames,
                                 graphConstants);

    EXPECT_EQ(operators.size(), 7);
    EXPECT_EQ(tensors.size(), 8);

    EXPECT_EQ(operators[0]->GetOp(), ::tosa::Op_CONST);
    EXPECT_EQ(operators[1]->GetOp(), ::tosa::Op_ADD);
    EXPECT_EQ(operators[2]->GetOp(), ::tosa::Op_CONST);
    EXPECT_EQ(operators[3]->GetOp(), ::tosa::Op_CONST);
    EXPECT_EQ(operators[4]->GetOp(), ::tosa::Op_CONST);
    EXPECT_EQ(operators[5]->GetOp(), ::tosa::Op_CONST);
    EXPECT_EQ(operators[6]->GetOp(), ::tosa::Op_CONV2D);

    // Validating constant data
    for (const auto& data : {std::pair{"tensor_2_0", tensorConstData},
                             std::pair{"tensor_4_0", graphConstants[0]},
                             {"tensor_5_0", graphConstants[1]},
                             {"tensor_6_0", {0}},
                             {"tensor_7_0", {0}}})
    {
        std::vector<int32_t> constDataI32{data.second.begin(), data.second.end()};
        std::vector<uint8_t> constDataU8;
        ::tosa::TosaSerializationHandler::ConvertI32toU8(constDataI32, constDataU8);
        EXPECT_TRUE(CompareVectors(tensors[data.first]->GetData(), constDataU8));
    }
}

TEST(Spirv2TosaTest, GetTosaSerializationOperatorReshapeUsesConstShape)
{
    TosaOperator op{tfsc::tosa::OperatorEnum::Reshape,
                    {{{tfsc::tosa::DataType::bfloat16_t, {1, 16, 135, 240}}, TosaInputType::Dynamic, 1, 0},
                     {tfsc::tosa::Attribute{{1, 4, 129600}, tfsc::tosa::DataType::uint32_t, {3}},
                      TosaInputType::TensorConstant,
                      2,
                      0}},
                    {{{tfsc::tosa::DataType::bfloat16_t, {1, 4, 129600}}, 3, 0}},
                    {}};

    std::vector<std::unique_ptr<::tosa::TosaSerializationOperator>> operators;
    std::map<std::string, std::unique_ptr<::tosa::TosaSerializationTensor>> tensors;
    std::vector<std::unique_ptr<::tosa::TosaSerializationShape>> shapes;
    std::set<std::string> dynamicInputNames, dynamicOutputNames;

    GetTosaSerializationOperator(op, operators, tensors, shapes, dynamicInputNames, dynamicOutputNames);

    ASSERT_EQ(operators.size(), 2);
    EXPECT_EQ(operators[0]->GetOp(), ::tosa::Op_CONST_SHAPE);
    EXPECT_EQ(operators[0]->GetAttributeType(), ::tosa::Attribute_ConstShapeAttribute);
    EXPECT_TRUE(operators[0]->GetInputNames().empty());
    EXPECT_TRUE(CompareVectors(operators[0]->GetOutputNames(), {"tensor_2_0"}));
    EXPECT_EQ(operators[1]->GetOp(), ::tosa::Op_RESHAPE);
    EXPECT_TRUE(CompareVectors(operators[1]->GetInputNames(), {"tensor_1_0", "tensor_2_0"}));
    EXPECT_TRUE(CompareVectors(operators[1]->GetOutputNames(), {"tensor_3_0"}));

    EXPECT_EQ(tensors.size(), 2);
    EXPECT_TRUE(tensors.find("tensor_1_0") != tensors.end());
    EXPECT_TRUE(tensors.find("tensor_2_0") == tensors.end());
    EXPECT_TRUE(tensors.find("tensor_3_0") != tensors.end());

    ASSERT_EQ(shapes.size(), 1);
    EXPECT_EQ(shapes[0]->GetName(), "tensor_2_0");
    EXPECT_EQ(shapes[0]->GetRank(), 3);

    std::vector<int64_t> dims;
    ASSERT_EQ(::tosa::TosaSerializationHandler::ConvertShapeValue(shapes[0].get(), dims), ::tosa::TOSA_OK);
    EXPECT_EQ(dims, std::vector<int64_t>({1, 4, 129600}));
}

TEST(Spirv2TosaTest, GetTosaSerializationHandlerBasicTest)
{
    // Setting up spirv::Graph
    auto module = tfsc::CreateModule();
    tfsc::tosa::Graph graph{module};

    const auto& input1Id = graph.AddInput({tfsc::tosa::DataType::uint32_t, {1, 2, 3, 4}}, 0);
    const auto& input2Id = graph.AddInput({tfsc::tosa::DataType::uint32_t, {1, 2, 3, 4}}, 1);
    const auto& input3Id = graph.AddInput({tfsc::tosa::DataType::uint32_t, {1, 2, 3, 4}}, 2);

    const auto& addOutputId = graph.AddAddOperator(input1Id, input2Id, {tfsc::tosa::DataType::uint32_t, {1, 2, 3, 4}});

    const auto& subOutputId =
        graph.AddSubOperator(addOutputId, input3Id, {tfsc::tosa::DataType::uint32_t, {1, 2, 3, 4}});

    const auto& absOutputId = graph.AddAbsOperator(subOutputId, {tfsc::tosa::DataType::uint32_t, {1, 2, 3, 4}});

    graph.AddOutput(absOutputId, 0);
    graph.FinalizeGraph();

    // Converting graph to TOSA Serialization structure
    const auto handler = tosaregen::GetTosaSerializationHandler(module);

    // Verifying the correctness of the generated handler using the parser and comparator
    tfsc::parsers::TosaSerializationParser parser{handler->GetMainRegion()->GetBlockByName("main")};
    // Checking that the SPIR-V generated is valid
    const auto module2 = parser.GenerateSPIRVModule("main");
    const auto binarySpirv = tfsc::WriteToBinary(module2);
    EXPECT_NE(testutils::DisassembleSPIRV(binarySpirv, true), "");
    // Checking that the modules are equal
    const auto diff = testutils::CompareModules(module, module2);
    EXPECT_TRUE(diff.empty());
}

TEST(Spirv2TosaTest, GetTosaSerializationHandlerTensorNameTest)
{
    // Test graph setup
    auto module = tfsc::CreateModule();
    tfsc::tosa::Graph graph{module};

    const auto& literal2 = graph.AddTensorConstant({{2.0f, 2.0f}, tfsc::tosa::DataType::float32_t, {2}});
    const auto& literal4 = graph.AddTensorConstant({{4.0f, 2.0f}, tfsc::tosa::DataType::float32_t, {2}});
    const auto& literalI0 = graph.AddTensorConstant({{0}, tfsc::tosa::DataType::int8_t, {1}});
    const auto& literalF0 = graph.AddTensorConstant({{0.0f}, tfsc::tosa::DataType::float32_t, {1}});

    const auto& in1 = graph.AddInput({tfsc::tosa::DataType::float32_t, {2}}, 1);
    const auto& in2 = graph.AddInput({tfsc::tosa::DataType::float32_t, {2}}, 2);
    const auto& in3 = graph.AddInput({tfsc::tosa::DataType::float32_t, {2}}, 3);

    const auto& mul1Op = graph.AddMulOperator(in1, in3, literalI0, {tfsc::tosa::DataType::float32_t, {2}});

    const auto& powOp = graph.AddPowOperator(in2, literal2, {tfsc::tosa::DataType::float32_t, {2}});
    const auto& mul2Op = graph.AddMulOperator(mul1Op, literal4, literalI0, {tfsc::tosa::DataType::float32_t, {2}});

    const auto& negativeIn2 =
        graph.AddNegateOperator(in2, literalF0, literalF0, {tfsc::tosa::DataType::float32_t, {2}});
    const auto& doubleIn1 = graph.AddMulOperator(in1, literal2, literalI0, {tfsc::tosa::DataType::float32_t, {2}});
    const auto& inverseIn1 = graph.AddReciprocalOperator(doubleIn1, {tfsc::tosa::DataType::float32_t, {2}});

    const auto& delta = graph.AddSubOperator(powOp, mul2Op, {tfsc::tosa::DataType::float32_t, {2}});
    graph.AddOutput(delta, 0);
    const auto& rsqrtOp = graph.AddRsqrtOperator(delta, {tfsc::tosa::DataType::float32_t, {2}});

    const auto& subRsqrt = graph.AddSubOperator(negativeIn2, rsqrtOp, {tfsc::tosa::DataType::float32_t, {2}});
    const auto& addRsqrt = graph.AddAddOperator(negativeIn2, rsqrtOp, {tfsc::tosa::DataType::float32_t, {2}});

    const auto& result2 = graph.AddMulOperator(subRsqrt, inverseIn1, literalI0, {tfsc::tosa::DataType::float32_t, {2}});
    const auto& result1 = graph.AddMulOperator(addRsqrt, inverseIn1, literalI0, {tfsc::tosa::DataType::float32_t, {2}});

    graph.AddOutput(result1, 1);
    graph.AddOutput(result2, 2);

    graph.FinalizeGraph();

    // Setting up tensor name map to validate names
    std::map<uint32_t, std::string> tensorNameMap;
    tensorNameMap[GetResIdNumber(in1)] = "Input_A";
    tensorNameMap[GetResIdNumber(in2)] = "Input_B";
    tensorNameMap[GetResIdNumber(in3)] = "Input_C";
    tensorNameMap[GetResIdNumber(delta)] = "Delta";
    tensorNameMap[GetResIdNumber(result1)] = "Output_1";
    tensorNameMap[GetResIdNumber(result2)] = "Output_2";

    // Converting graph to TOSA Serialization structure
    const auto handler = tosaregen::GetTosaSerializationHandler(module, {}, tensorNameMap);
    handler->SaveFileTosaFlatbuffer("tosa_demo.tosa");

    // Verifying the correctness of the generated handler using the parser and comparator
    tfsc::parsers::TosaSerializationParser parser{handler->GetMainRegion()->GetBlockByName("main")};
    // Checking that the SPIR-V generated is valid
    const auto module2 = parser.GenerateSPIRVModule("main");
    const auto spirv = tfsc::WriteToBinary(module2);

#ifndef _WIN32
    const auto binarySpirv = tfsc::WriteToBinary(module2);
    EXPECT_NE(testutils::DisassembleSPIRV(binarySpirv, true), "");
    // Checking that the modules are equal
    const auto diff = testutils::CompareModules(module, module2, {testutils::ModelView::module});
    std::cout << diff;
    EXPECT_TRUE(diff.empty());
#else
    const auto text1 = testutils::DisassembleSPIRV(spirv, false);
    EXPECT_FALSE(text1.empty());
#endif
}

TEST(Spirv2TosaTest, GraphOpsAndOutputsPreserveTopologicalAndSlotOrder)
{
    auto module = tfsc::CreateModule();
    tfsc::tosa::Graph graph{module};

    const auto& inputReal = graph.AddInput({tfsc::tosa::DataType::float32_t, {2, 2, 2}}, 0);
    const auto& inputImag = graph.AddInput({tfsc::tosa::DataType::float32_t, {2, 2, 2}}, 1);
    const auto& fftOutputs = graph.AddFft2dOperator(inputReal,
                                                    inputImag,
                                                    tfsc::tosa::Attribute{{0}, tfsc::tosa::DataType::bool_t, {1}},
                                                    tfsc::tosa::Attribute{{1}, tfsc::tosa::DataType::bool_t, {1}},
                                                    tfsc::tosa::Tensor{tfsc::tosa::DataType::float32_t, {2, 2, 2}},
                                                    tfsc::tosa::Tensor{tfsc::tosa::DataType::float32_t, {2, 2, 2}});
    graph.AddOutput(fftOutputs[1], 1);
    graph.AddOutput(fftOutputs[0], 0);
    graph.FinalizeGraph();

    const auto ops = Spirv2graphOps(module);
    ASSERT_EQ(ops.size(), 1U);
    EXPECT_EQ(ops[0].op, tfsc::tosa::OperatorEnum::Fft2d);
    ASSERT_EQ(ops[0].outputs.size(), 2U);
    EXPECT_EQ(ops[0].outputs[0].id, ops[0].outputs[1].id);
    EXPECT_EQ(ops[0].outputs[0].idx, 0);
    EXPECT_EQ(ops[0].outputs[1].idx, 1);

    const uint32_t fftOpId = ops[0].outputs[0].id;
    const std::vector<uint32_t> expectedOutputIds{fftOpId, fftOpId};
    EXPECT_EQ(GetGraphOutputResIds(module), expectedOutputIds);

    const auto handler = GetTosaSerializationHandler(module);
    auto* block = handler->GetMainRegion()->GetBlockByName("main");
    ASSERT_NE(block, nullptr);
    EXPECT_TRUE(CompareVectors(block->GetOutputs(),
                               {GetTosaSerializationTensorName(fftOpId, 0, {}, "tensor_"),
                                GetTosaSerializationTensorName(fftOpId, 1, {}, "tensor_")}));
}

TEST(Spirv2TosaTest, GetOperatorNameTest)
{
    EXPECT_EQ(tfsc::tosa::GetOperatorName(tfsc::tosa::OperatorEnum::ArgMax), "ArgMax");
    EXPECT_EQ(tfsc::tosa::GetOperatorName(tfsc::tosa::OperatorEnum::AvgPool2d), "AvgPool2d");
    EXPECT_EQ(tfsc::tosa::GetOperatorName(tfsc::tosa::OperatorEnum::Conv2d), "Conv2d");
    EXPECT_EQ(tfsc::tosa::GetOperatorName(tfsc::tosa::OperatorEnum::Conv3d), "Conv3d");
    EXPECT_EQ(tfsc::tosa::GetOperatorName(tfsc::tosa::OperatorEnum::DepthwiseConv2d), "DepthwiseConv2d");
    EXPECT_EQ(tfsc::tosa::GetOperatorName(tfsc::tosa::OperatorEnum::Fft2d), "Fft2d");
    EXPECT_EQ(tfsc::tosa::GetOperatorName(tfsc::tosa::OperatorEnum::Matmul), "Matmul");
    EXPECT_EQ(tfsc::tosa::GetOperatorName(tfsc::tosa::OperatorEnum::MaxPool2d), "MaxPool2d");
    EXPECT_EQ(tfsc::tosa::GetOperatorName(tfsc::tosa::OperatorEnum::Rfft2d), "Rfft2d");
    EXPECT_EQ(tfsc::tosa::GetOperatorName(tfsc::tosa::OperatorEnum::TransposeConv2d), "TransposeConv2d");
    EXPECT_EQ(tfsc::tosa::GetOperatorName(tfsc::tosa::OperatorEnum::Clamp), "Clamp");
    EXPECT_EQ(tfsc::tosa::GetOperatorName(tfsc::tosa::OperatorEnum::Erf), "Erf");
    EXPECT_EQ(tfsc::tosa::GetOperatorName(tfsc::tosa::OperatorEnum::Sigmoid), "Sigmoid");
    EXPECT_EQ(tfsc::tosa::GetOperatorName(tfsc::tosa::OperatorEnum::Tanh), "Tanh");
    EXPECT_EQ(tfsc::tosa::GetOperatorName(tfsc::tosa::OperatorEnum::Add), "Add");
    EXPECT_EQ(tfsc::tosa::GetOperatorName(tfsc::tosa::OperatorEnum::ArithmeticRightShift), "ArithmeticRightShift");
    EXPECT_EQ(tfsc::tosa::GetOperatorName(tfsc::tosa::OperatorEnum::BitwiseAnd), "BitwiseAnd");
    EXPECT_EQ(tfsc::tosa::GetOperatorName(tfsc::tosa::OperatorEnum::BitwiseOr), "BitwiseOr");
    EXPECT_EQ(tfsc::tosa::GetOperatorName(tfsc::tosa::OperatorEnum::BitwiseXor), "BitwiseXor");
    EXPECT_EQ(tfsc::tosa::GetOperatorName(tfsc::tosa::OperatorEnum::IntDiv), "IntDiv");
    EXPECT_EQ(tfsc::tosa::GetOperatorName(tfsc::tosa::OperatorEnum::LogicalAnd), "LogicalAnd");
    EXPECT_EQ(tfsc::tosa::GetOperatorName(tfsc::tosa::OperatorEnum::LogicalLeftShift), "LogicalLeftShift");
    EXPECT_EQ(tfsc::tosa::GetOperatorName(tfsc::tosa::OperatorEnum::LogicalRightShift), "LogicalRightShift");
    EXPECT_EQ(tfsc::tosa::GetOperatorName(tfsc::tosa::OperatorEnum::LogicalOr), "LogicalOr");
    EXPECT_EQ(tfsc::tosa::GetOperatorName(tfsc::tosa::OperatorEnum::LogicalXor), "LogicalXor");
    EXPECT_EQ(tfsc::tosa::GetOperatorName(tfsc::tosa::OperatorEnum::Maximum), "Maximum");
    EXPECT_EQ(tfsc::tosa::GetOperatorName(tfsc::tosa::OperatorEnum::Minimum), "Minimum");
    EXPECT_EQ(tfsc::tosa::GetOperatorName(tfsc::tosa::OperatorEnum::Mul), "Mul");
    EXPECT_EQ(tfsc::tosa::GetOperatorName(tfsc::tosa::OperatorEnum::Pow), "Pow");
    EXPECT_EQ(tfsc::tosa::GetOperatorName(tfsc::tosa::OperatorEnum::Sub), "Sub");
    EXPECT_EQ(tfsc::tosa::GetOperatorName(tfsc::tosa::OperatorEnum::Table), "Table");
    EXPECT_EQ(tfsc::tosa::GetOperatorName(tfsc::tosa::OperatorEnum::Abs), "Abs");
    EXPECT_EQ(tfsc::tosa::GetOperatorName(tfsc::tosa::OperatorEnum::BitwiseNot), "BitwiseNot");
    EXPECT_EQ(tfsc::tosa::GetOperatorName(tfsc::tosa::OperatorEnum::Ceil), "Ceil");
    EXPECT_EQ(tfsc::tosa::GetOperatorName(tfsc::tosa::OperatorEnum::Clz), "Clz");
    EXPECT_EQ(tfsc::tosa::GetOperatorName(tfsc::tosa::OperatorEnum::Cos), "Cos");
    EXPECT_EQ(tfsc::tosa::GetOperatorName(tfsc::tosa::OperatorEnum::Exp), "Exp");
    EXPECT_EQ(tfsc::tosa::GetOperatorName(tfsc::tosa::OperatorEnum::Floor), "Floor");
    EXPECT_EQ(tfsc::tosa::GetOperatorName(tfsc::tosa::OperatorEnum::Log), "Log");
    EXPECT_EQ(tfsc::tosa::GetOperatorName(tfsc::tosa::OperatorEnum::LogicalNot), "LogicalNot");
    EXPECT_EQ(tfsc::tosa::GetOperatorName(tfsc::tosa::OperatorEnum::Negate), "Negate");
    EXPECT_EQ(tfsc::tosa::GetOperatorName(tfsc::tosa::OperatorEnum::Reciprocal), "Reciprocal");
    EXPECT_EQ(tfsc::tosa::GetOperatorName(tfsc::tosa::OperatorEnum::Rsqrt), "Rsqrt");
    EXPECT_EQ(tfsc::tosa::GetOperatorName(tfsc::tosa::OperatorEnum::Sin), "Sin");
    EXPECT_EQ(tfsc::tosa::GetOperatorName(tfsc::tosa::OperatorEnum::Select), "Select");
    EXPECT_EQ(tfsc::tosa::GetOperatorName(tfsc::tosa::OperatorEnum::Equal), "Equal");
    EXPECT_EQ(tfsc::tosa::GetOperatorName(tfsc::tosa::OperatorEnum::Greater), "Greater");
    EXPECT_EQ(tfsc::tosa::GetOperatorName(tfsc::tosa::OperatorEnum::GreaterEqual), "GreaterEqual");
    EXPECT_EQ(tfsc::tosa::GetOperatorName(tfsc::tosa::OperatorEnum::ReduceAll), "ReduceAll");
    EXPECT_EQ(tfsc::tosa::GetOperatorName(tfsc::tosa::OperatorEnum::ReduceAny), "ReduceAny");
    EXPECT_EQ(tfsc::tosa::GetOperatorName(tfsc::tosa::OperatorEnum::ReduceMax), "ReduceMax");
    EXPECT_EQ(tfsc::tosa::GetOperatorName(tfsc::tosa::OperatorEnum::ReduceMin), "ReduceMin");
    EXPECT_EQ(tfsc::tosa::GetOperatorName(tfsc::tosa::OperatorEnum::ReduceProduct), "ReduceProduct");
    EXPECT_EQ(tfsc::tosa::GetOperatorName(tfsc::tosa::OperatorEnum::ReduceSum), "ReduceSum");
    EXPECT_EQ(tfsc::tosa::GetOperatorName(tfsc::tosa::OperatorEnum::Concat), "Concat");
    EXPECT_EQ(tfsc::tosa::GetOperatorName(tfsc::tosa::OperatorEnum::Pad), "Pad");
    EXPECT_EQ(tfsc::tosa::GetOperatorName(tfsc::tosa::OperatorEnum::Reshape), "Reshape");
    EXPECT_EQ(tfsc::tosa::GetOperatorName(tfsc::tosa::OperatorEnum::Reverse), "Reverse");
    EXPECT_EQ(tfsc::tosa::GetOperatorName(tfsc::tosa::OperatorEnum::Slice), "Slice");
    EXPECT_EQ(tfsc::tosa::GetOperatorName(tfsc::tosa::OperatorEnum::Tile), "Tile");
    EXPECT_EQ(tfsc::tosa::GetOperatorName(tfsc::tosa::OperatorEnum::Transpose), "Transpose");
    EXPECT_EQ(tfsc::tosa::GetOperatorName(tfsc::tosa::OperatorEnum::Gather), "Gather");
    EXPECT_EQ(tfsc::tosa::GetOperatorName(tfsc::tosa::OperatorEnum::Scatter), "Scatter");
    EXPECT_EQ(tfsc::tosa::GetOperatorName(tfsc::tosa::OperatorEnum::Resize), "Resize");
    EXPECT_EQ(tfsc::tosa::GetOperatorName(tfsc::tosa::OperatorEnum::Cast), "Cast");
    EXPECT_EQ(tfsc::tosa::GetOperatorName(tfsc::tosa::OperatorEnum::Rescale), "Rescale");
}
