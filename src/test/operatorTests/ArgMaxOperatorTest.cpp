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

// TEST HASH 11865836332715615614
TEST(TOSA_FOR_SPIRV_CODEGEN_OPERATOR, ArgMaxOperatorTest0)
{
    // Operator Definition, separated for reuse in the test fixture
    const OperatorEnum op = OperatorEnum::ArgMax;
    const std::vector<Attribute> inputs{{std::initializer_list<uint32_t>{}, DataType::uint16_t, {8, 9, 10, 11}}};
    const std::vector<Tensor> outputs{{DataType::uint32_t, {8, 10, 11}}};
    const std::vector<Attribute> attributes{{std::initializer_list<uint32_t>{1}, DataType::uint32_t, {1}},
                                            {std::initializer_list<uint32_t>{1}, DataType::uint32_t, {1}}};

    // Adding operator using Graph API
    std::shared_ptr<tfsc::spirv::Module> module = tfsc::CreateModule();
    Graph graph{module};

    const auto& input1 = graph.AddInput(inputs[0].GetTensor(), 0);

    const auto& attribute1 = attributes[0];
    const auto& attribute2 = attributes[1];

    const auto& output1 = outputs[0];
    const auto& graphRes = graph.AddArgMaxOperator(input1, attribute1, attribute2, output1);
    graph.AddOutput(graphRes, 0);
    graph.FinalizeGraph();

    // Validating generated SPIR-V Module
    testutils::CheckModule(module, op, inputs, outputs, attributes);
}
