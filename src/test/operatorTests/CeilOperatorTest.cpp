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

// TEST HASH 4057296569036426902
TEST(TOSA_FOR_SPIRV_CODEGEN_OPERATOR, CeilOperatorTest0)
{
    // Operator Definition, separated for reuse in the test fixture
    const OperatorEnum op = OperatorEnum::Ceil;
    const std::vector<Attribute> inputs{{std::initializer_list<uint32_t>{}, DataType::float32_t, {28}}};
    const std::vector<Tensor> outputs{{DataType::float32_t, {28}}};
    const std::vector<Attribute> attributes{};

    // Adding operator using Graph API
    std::shared_ptr<tfsc::spirv::Module> module = tfsc::CreateModule();
    Graph graph{module};

    const auto& input1 = graph.AddInput(inputs[0].GetTensor(), 0);

    const auto& output1 = outputs[0];
    const auto& graphRes = graph.AddCeilOperator(input1, output1);
    graph.AddOutput(graphRes, 0);
    graph.FinalizeGraph();

    // Validating generated SPIR-V Module
    testutils::CheckModule(module, op, inputs, outputs, attributes);
}
