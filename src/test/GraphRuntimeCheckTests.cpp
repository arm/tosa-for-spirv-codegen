//
// Copyright © 2025-2026 Arm Ltd and Contributors. All rights reserved.
// SPDX-License-Identifier: Apache-2.0
//

#include <Graph.hpp>
#include <InstructionPlacement.hpp>
#include <Module.hpp>
#include <TosaForSpirvCodegen.hpp>

#include <gtest/gtest.h>

namespace tfsc
{
using namespace tosa;

// ---------- Helper: create a module + graph with one valid input ----------

struct GraphErrorFixture
{
    std::shared_ptr<spirv::Module> module;
    std::unique_ptr<Graph> graph;
    ResId validInput;

    GraphErrorFixture()
        : module(CreateModule())
        , graph(std::make_unique<Graph>(module, "ErrorTestGraph"))
    {
        validInput = graph->AddInput(Tensor{DataType::int32_t, {1, 2, 3}}, 0);
    }
};

// ==================== AddOperator: null input ====================

TEST(GraphRuntimeChecks, AddOperatorNullInput)
{
    GraphErrorFixture f;

    auto result = f.graph->AddOperator(OperatorEnum::Abs, {nullptr}, {Tensor{DataType::int32_t, {1, 2, 3}}});

    ASSERT_EQ(result.size(), 1u);
    EXPECT_TRUE(IsError(result[0]));
    EXPECT_EQ(CheckError(result[0]), TFSCError::InvalidTensor);
    EXPECT_NE(GetErrorMsg(result[0]).find("null"), std::string::npos);
}

// ==================== AddOperator: error propagation ====================

TEST(GraphRuntimeChecks, AddOperatorPropagatesError)
{
    GraphErrorFixture f;

    // Manually create an error ResId
    const auto* errInput = f.module->EmplaceError(static_cast<uint8_t>(TFSCError::UnsupportedOp), "upstream error");

    auto result = f.graph->AddOperator(OperatorEnum::Abs, {errInput}, {Tensor{DataType::int32_t, {1, 2, 3}}});

    ASSERT_EQ(result.size(), 1u);
    // The propagated error should be the same pointer
    EXPECT_EQ(result[0], errInput);
    EXPECT_TRUE(IsError(result[0]));
    EXPECT_EQ(CheckError(result[0]), TFSCError::UnsupportedOp);
}

// ==================== AddOperator: too few inputs ====================

TEST(GraphRuntimeChecks, AddOperatorTooFewInputs)
{
    GraphErrorFixture f;

    // Add requires 2 inputs; pass only 1
    auto result = f.graph->AddOperator(OperatorEnum::Add, {f.validInput}, {Tensor{DataType::int32_t, {1, 2, 3}}});

    ASSERT_EQ(result.size(), 1u);
    EXPECT_TRUE(IsError(result[0]));
    EXPECT_EQ(CheckError(result[0]), TFSCError::InvalidTensor);
    EXPECT_NE(GetErrorMsg(result[0]).find("inputs"), std::string::npos);
}

TEST(GraphRuntimeChecks, AddOperatorTooManyInputsForFixedArityOp)
{
    GraphErrorFixture f;

    auto result =
        f.graph->AddOperator(OperatorEnum::Abs, {f.validInput, f.validInput}, {Tensor{DataType::int32_t, {1, 2, 3}}});

    ASSERT_EQ(result.size(), 1u);
    EXPECT_TRUE(IsError(result[0]));
    EXPECT_EQ(CheckError(result[0]), TFSCError::InvalidTensor);
    EXPECT_NE(GetErrorMsg(result[0]).find("inputs"), std::string::npos);
}

TEST(GraphRuntimeChecks, AddOperatorWrongOutputCount)
{
    GraphErrorFixture f;

    auto result = f.graph->AddOperator(OperatorEnum::Rfft2d,
                                       {f.validInput},
                                       {Tensor{DataType::int32_t, {1, 2, 3}}},
                                       {Attribute{0}});

    ASSERT_EQ(result.size(), 1u);
    EXPECT_TRUE(IsError(result[0]));
    EXPECT_EQ(CheckError(result[0]), TFSCError::InvalidTensor);
    EXPECT_NE(GetErrorMsg(result[0]).find("outputs"), std::string::npos);
}

TEST(GraphRuntimeChecks, AddOperatorUnsupportedEnum)
{
    GraphErrorFixture f;

    auto result =
        f.graph->AddOperator(static_cast<OperatorEnum>(9999), {f.validInput}, {Tensor{DataType::int32_t, {1, 2, 3}}});

    ASSERT_EQ(result.size(), 1u);
    EXPECT_TRUE(IsError(result[0]));
    EXPECT_EQ(CheckError(result[0]), TFSCError::UnsupportedOp);
}

// ==================== AddOperator: wrong attribute count ====================

TEST(GraphRuntimeChecks, AddOperatorWrongAttributeCount)
{
    GraphErrorFixture f;

    // Abs expects 0 attributes; pass 1
    auto result =
        f.graph->AddOperator(OperatorEnum::Abs, {f.validInput}, {Tensor{DataType::int32_t, {1, 2, 3}}}, {Attribute{0}});

    ASSERT_EQ(result.size(), 1u);
    EXPECT_TRUE(IsError(result[0]));
    EXPECT_EQ(CheckError(result[0]), TFSCError::MissingAttribute);
    EXPECT_NE(GetErrorMsg(result[0]).find("attributes"), std::string::npos);
}

TEST(GraphRuntimeChecks, AddOperatorRejectsEmptyScalarAttributeData)
{
    GraphErrorFixture f;

    const Attribute emptyAxis(std::vector<uint32_t>{}, DataType::uint32_t, {1});
    auto result = f.graph->AddOperator(OperatorEnum::Reverse,
                                       {f.validInput},
                                       {Tensor{DataType::int32_t, {1, 2, 3}}},
                                       {emptyAxis});

    ASSERT_EQ(result.size(), 1u);
    EXPECT_TRUE(IsError(result[0]));
    EXPECT_EQ(CheckError(result[0]), TFSCError::InvalidAttribute);
    EXPECT_NE(GetErrorMsg(result[0]).find("word count"), std::string::npos);
}

// ==================== AddOperator: empty outputs ====================

TEST(GraphRuntimeChecks, AddOperatorEmptyOutputs)
{
    GraphErrorFixture f;

    auto result = f.graph->AddOperator(OperatorEnum::Abs, {f.validInput}, {});

    ASSERT_EQ(result.size(), 1u);
    EXPECT_TRUE(IsError(result[0]));
    EXPECT_EQ(CheckError(result[0]), TFSCError::InvalidTensor);
    EXPECT_NE(GetErrorMsg(result[0]).find("output"), std::string::npos);
}

// ==================== AddOutput: null ResId ====================

TEST(GraphRuntimeChecks, AddOutputNullResId)
{
    GraphErrorFixture f;

    // Should not crash — error is recorded in module
    f.graph->AddOutput(nullptr, 0);

    const auto errors = f.module->GetInstructionsOfType(spirv::OpError);
    EXPECT_NE(errors.first, errors.second);

    // WriteToBinary should return empty
    f.graph->FinalizeGraph();
    auto binary = WriteToBinary(f.module);
    EXPECT_TRUE(binary.empty());
}

// ==================== AddOutput: error ResId ====================

TEST(GraphRuntimeChecks, AddOutputErrorResId)
{
    GraphErrorFixture f;

    const auto* errResId = f.module->EmplaceError(static_cast<uint8_t>(TFSCError::InternalError), "broken op");

    // Should not crash — error already in module, just returns early
    f.graph->AddOutput(errResId, 0);

    f.graph->FinalizeGraph();
    auto binary = WriteToBinary(f.module);
    EXPECT_TRUE(binary.empty());
}

// ==================== FinalizeGraph: double call ====================

TEST(GraphRuntimeChecks, FinalizeGraphDoubleCall)
{
    auto module = CreateModule();
    Graph graph(module, "DoubleFinalize");

    Tensor t{DataType::int32_t, {1}};
    auto input = graph.AddInput(t, 0);
    graph.AddOutput(input, 0);

    graph.FinalizeGraph();

    // Second call should be a no-op, not crash
    EXPECT_NO_THROW(graph.FinalizeGraph());

    // Module should still be valid
    auto binary = WriteToBinary(module);
    EXPECT_FALSE(binary.empty());
}

// ==================== Error chain: operator error → AddOutput → WriteToBinary ====================

TEST(GraphRuntimeChecks, ErrorChainOperatorToOutput)
{
    auto module = CreateModule();
    Graph graph(module, "ErrorChain");

    auto input = graph.AddInput(Tensor{DataType::int32_t, {1, 2, 3}}, 0);

    // Create an error by passing wrong attribute count to Abs (expects 0)
    auto result = graph.AddOperator(OperatorEnum::Abs, {input}, {Tensor{DataType::int32_t, {1, 2, 3}}}, {Attribute{0}});

    ASSERT_EQ(result.size(), 1u);
    EXPECT_TRUE(IsError(result[0]));

    // Passing the error to AddOutput should not crash
    graph.AddOutput(result[0], 0);
    graph.FinalizeGraph();

    // WriteToBinary returns empty because error exists
    auto binary = WriteToBinary(module);
    EXPECT_TRUE(binary.empty());
}

// ==================== Error propagation through chained operators ====================

TEST(GraphRuntimeChecks, ErrorPropagatesThroughChain)
{
    auto module = CreateModule();
    Graph graph(module, "PropagationChain");

    // Null input → error
    auto firstResult = graph.AddOperator(OperatorEnum::Abs, {nullptr}, {Tensor{DataType::int32_t, {1, 2, 3}}});
    ASSERT_TRUE(IsError(firstResult[0]));

    // Feed error into second operator — should propagate, not crash
    auto secondResult = graph.AddOperator(OperatorEnum::Abs, {firstResult[0]}, {Tensor{DataType::int32_t, {1, 2, 3}}});
    ASSERT_EQ(secondResult.size(), 1u);
    EXPECT_TRUE(IsError(secondResult[0]));
    // Should be the original error (propagated, not a new one)
    EXPECT_EQ(CheckError(secondResult[0]), TFSCError::InvalidTensor);
}

// ==================== Valid operator still works ====================

TEST(GraphRuntimeChecks, ValidOperatorStillWorks)
{
    auto module = CreateModule();
    Graph graph(module, "ValidOp");

    auto input = graph.AddInput(Tensor{DataType::int32_t, {1, 2, 3}}, 0);

    auto result = graph.AddOperator(OperatorEnum::Abs, {input}, {Tensor{DataType::int32_t, {1, 2, 3}}});

    ASSERT_EQ(result.size(), 1u);
    EXPECT_FALSE(IsError(result[0]));
    EXPECT_NE(result[0], nullptr);

    graph.AddOutput(result[0], 0);
    graph.FinalizeGraph();

    auto binary = WriteToBinary(module);
    EXPECT_FALSE(binary.empty());
}

// ==================== Post-finalize: AddInput ====================

TEST(GraphRuntimeChecks, AddInputAfterFinalize)
{
    auto module = CreateModule();
    Graph graph(module, "PostFinalize");
    graph.FinalizeGraph();

    auto res = graph.AddInput(Tensor{DataType::int32_t, {1}}, 0);
    EXPECT_TRUE(IsError(res));
    EXPECT_EQ(CheckError(res), TFSCError::InternalError);
    EXPECT_NE(GetErrorMsg(res).find("finalized"), std::string::npos);
}

// ==================== Post-finalize: AddOutput ====================

TEST(GraphRuntimeChecks, AddOutputAfterFinalize)
{
    auto module = CreateModule();
    Graph graph(module, "PostFinalize");

    auto input = graph.AddInput(Tensor{DataType::int32_t, {1}}, 0);
    graph.FinalizeGraph();

    // Should not crash — error recorded in module
    graph.AddOutput(input, 0);

    const auto errors = module->GetInstructionsOfType(spirv::OpError);
    EXPECT_NE(errors.first, errors.second);
}

// ==================== Post-finalize: AddOperator ====================

TEST(GraphRuntimeChecks, AddOperatorAfterFinalize)
{
    auto module = CreateModule();
    Graph graph(module, "PostFinalize");

    auto input = graph.AddInput(Tensor{DataType::int32_t, {1, 2, 3}}, 0);
    graph.FinalizeGraph();

    auto result = graph.AddOperator(OperatorEnum::Abs, {input}, {Tensor{DataType::int32_t, {1, 2, 3}}});

    ASSERT_EQ(result.size(), 1u);
    EXPECT_TRUE(IsError(result[0]));
    EXPECT_EQ(CheckError(result[0]), TFSCError::InternalError);
    EXPECT_NE(GetErrorMsg(result[0]).find("finalized"), std::string::npos);
}

// ==================== Post-finalize: AddGraphConstant ====================

TEST(GraphRuntimeChecks, AddGraphConstantAfterFinalize)
{
    auto module = CreateModule();
    Graph graph(module, "PostFinalize");
    graph.FinalizeGraph();

    auto res = graph.AddGraphConstant(Tensor{DataType::int32_t, {2, 2}});
    EXPECT_TRUE(IsError(res));
    EXPECT_EQ(CheckError(res), TFSCError::InternalError);
}

// ==================== Post-finalize: AddTensorConstant ====================

TEST(GraphRuntimeChecks, AddTensorConstantAfterFinalize)
{
    auto module = CreateModule();
    Graph graph(module, "PostFinalize");
    graph.FinalizeGraph();

    auto res = graph.AddTensorConstant(Attribute{std::vector<uint32_t>{1, 2}});
    EXPECT_TRUE(IsError(res));
    EXPECT_EQ(CheckError(res), TFSCError::InternalError);
}

} // namespace tfsc
