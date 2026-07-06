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

// TEST HASH 15148599771570786194
TEST(TOSA_FOR_SPIRV_CODEGEN_OPERATOR, NegateOperatorTest0)
{
    // Operator Definition, separated for reuse in the test fixture
    const OperatorEnum op = OperatorEnum::Negate;
    const std::vector<Attribute> inputs{{std::initializer_list<uint32_t>{}, DataType::uint16_t, {1, 8, 8, 8}},
                                        {std::initializer_list<uint32_t>{0}, DataType::uint16_t, {1}},
                                        {std::initializer_list<uint32_t>{0}, DataType::uint16_t, {1}}};
    const std::vector<Tensor> outputs{{DataType::uint16_t, {1, 8, 8, 8}}};
    const std::vector<Attribute> attributes{};

    // Adding operator using Graph API
    std::shared_ptr<tfsc::spirv::Module> module = tfsc::CreateModule();
    Graph graph{module};

    const auto& input1 = graph.AddInput(inputs[0].GetTensor(), 0);
    const auto& input2 = graph.AddTensorConstant(inputs[1]);
    const auto& input3 = graph.AddTensorConstant(inputs[2]);

    const auto& output1 = outputs[0];
    const auto& graphRes = graph.AddNegateOperator(input1, input2, input3, output1);
    graph.AddOutput(graphRes, 0);
    graph.FinalizeGraph();

    // Validating generated SPIR-V Module
    testutils::CheckModule(module, op, inputs, outputs, attributes);
}
