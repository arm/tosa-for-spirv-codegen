//
// Copyright © 2025-2026 Arm Ltd and Contributors. All rights reserved.
// SPDX-License-Identifier: Apache-2.0
//

// Generated automatically by tosa-regen for TOSA 1.0

#include <OpTestUtils.hpp>
#include <TosaForSpirvCodegen.hpp>

#include <gtest/gtest.h>

using namespace tfsc::tosa;
using namespace testutils;

// TEST HASH 15709244863145797117
TEST(TOSA_FOR_SPIRV_CODEGEN_OPERATOR, MatmulOperatorTest0)
{
    // Operator Definition, separated for reuse in the test fixture
    const OperatorEnum op = OperatorEnum::Matmul;
    const std::vector<Attribute> inputs{{std::initializer_list<uint32_t>{}, DataType::uint8_t, {3, 197, 64}},
                                        {std::initializer_list<uint32_t>{}, DataType::uint8_t, {3, 64, 197}},
                                        {std::initializer_list<uint32_t>{255}, DataType::uint8_t, {1}},
                                        {std::initializer_list<uint32_t>{0}, DataType::uint8_t, {1}}};
    const std::vector<Tensor> outputs{{DataType::uint32_t, {3, 197, 197}}};
    const std::vector<Attribute> attributes{};

    // Adding operator using Graph API
    std::shared_ptr<tfsc::spirv::Module> module = tfsc::CreateModule();
    Graph graph{module};

    const auto& input1 = graph.AddInput(inputs[0].GetTensor(), 0);
    const auto& input2 = graph.AddInput(inputs[1].GetTensor(), 1);
    const auto& input3 = graph.AddTensorConstant(inputs[2]);
    const auto& input4 = graph.AddTensorConstant(inputs[3]);

    const auto& output1 = outputs[0];
    const auto& graphRes = graph.AddMatmulOperator(input1, input2, input3, input4, output1);
    graph.AddOutput(graphRes, 0);
    graph.FinalizeGraph();

    // Validating generated SPIR-V Module
    testutils::CheckModule(module, op, inputs, outputs, attributes);
}
