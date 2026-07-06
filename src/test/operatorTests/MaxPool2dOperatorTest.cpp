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

// TEST HASH 9211165521232917411
TEST(TOSA_FOR_SPIRV_CODEGEN_OPERATOR, MaxPool2dOperatorTest0)
{
    // Operator Definition, separated for reuse in the test fixture
    const OperatorEnum op = OperatorEnum::MaxPool2d;
    const std::vector<Attribute> inputs{{std::initializer_list<uint32_t>{}, DataType::uint8_t, {1, 540, 960, 8}}};
    const std::vector<Tensor> outputs{{DataType::uint8_t, {1, 270, 480, 8}}};
    const std::vector<Attribute> attributes{{std::initializer_list<uint32_t>{2, 2}, DataType::uint32_t, {2}},
                                            {std::initializer_list<uint32_t>{2, 2}, DataType::uint32_t, {2}},
                                            {std::initializer_list<uint32_t>{0, 0, 0, 0}, DataType::uint32_t, {4}},
                                            {std::initializer_list<uint32_t>{1}, DataType::uint32_t, {1}}};

    // Adding operator using Graph API
    std::shared_ptr<tfsc::spirv::Module> module = tfsc::CreateModule();
    Graph graph{module};

    const auto& input1 = graph.AddInput(inputs[0].GetTensor(), 0);

    const auto& attribute1 = attributes[0];
    const auto& attribute2 = attributes[1];
    const auto& attribute3 = attributes[2];
    const auto& attribute4 = attributes[3];

    const auto& output1 = outputs[0];
    const auto& graphRes = graph.AddMaxPool2dOperator(input1, attribute1, attribute2, attribute3, attribute4, output1);
    graph.AddOutput(graphRes, 0);
    graph.FinalizeGraph();

    // Validating generated SPIR-V Module
    testutils::CheckModule(module, op, inputs, outputs, attributes);
}
