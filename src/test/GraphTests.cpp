//
// Copyright © 2023-2026 Arm Ltd and Contributors. All rights reserved.
// SPDX-License-Identifier: Apache-2.0
//

#include <AssemblyUtils.hpp>
#include <Graph.hpp>
#include <Module.hpp>
#include <OperatorDefinitions.hpp>
#include <TosaForSpirvCodegen.hpp>
#include <ValidationUtils.hpp>
#include <spirv/SPIRVDefinitions.hpp>

#include <gtest/gtest.h>
#include <spirv-tools/libspirv.hpp>
#include <spirvmodels/Header.hpp>

#include <set>
#include <type_traits>

using namespace tfsc;
using namespace spv;
using namespace tosa;

// Helper method to check module header in binary is correct.
[[maybe_unused]] static void CheckHeader(const std::vector<uint32_t>& binary, const uint32_t bound)
{
    // Magic Number
    EXPECT_TRUE(binary.at(0) == 0x07230203);
    // Version
    EXPECT_TRUE(binary.at(1) == 0x00010600);
    // Vendor
    EXPECT_TRUE(binary.at(2) == 0x00050000);
    // Bounds
    // This will be 0 until WriteBounds is called.
    EXPECT_TRUE(binary[3] == bound);
    // Schema
    EXPECT_TRUE(binary.at(4) == 0);
}

static bool HasCapability(const spirv::Module& module, const Capability capability)
{
    const auto range = module.GetInstructionsOfType(Op::OpCapability);
    for (auto it = range.first; it != range.second; ++it)
    {
        if (it->m_Operands[0].m_LiteralWord == static_cast<uint32_t>(capability))
        {
            return true;
        }
    }
    return false;
}

static bool HasExtension(const spirv::Module& module, const std::string& extension)
{
    const auto range = module.GetInstructionsOfType(Op::OpExtension);
    for (auto it = range.first; it != range.second; ++it)
    {
        if (it->m_Operands[0].m_Type == spirv::LITERAL_STRING && *it->m_Operands[0].m_LiteralStr == extension)
        {
            return true;
        }
    }
    return false;
}

static bool HasFloatType(const spirv::Module& module, const uint32_t bitWidth, const FPEncoding fpEncoding)
{
    const auto range = module.GetInstructionsOfType(Op::OpTypeFloat);
    for (auto it = range.first; it != range.second; ++it)
    {
        if (it->m_Operands.size() == 3 && it->m_Operands[1].m_LiteralWord == bitWidth &&
            it->m_Operands[2].m_LiteralWord == static_cast<uint32_t>(fpEncoding))
        {
            return true;
        }
    }
    return false;
}

// Demonstrate some basic assertions.
TEST(TOSA_FOR_SPIRV_CODEGEN, BasicAssertions)
{
    // Expect two strings not to be equal.
    EXPECT_STRNE("hello", "world");
    // Expect equality.
    EXPECT_EQ(7 * 6, 42);
}

TEST(TOSA_FOR_SPIRV_CODEGEN, ModuleCreate)
{
    auto module = CreateModule();
    EXPECT_TRUE(module);
}

TEST(TOSA_FOR_SPIRV_CODEGEN, ModuleIsMoveOnly)
{
    EXPECT_FALSE(std::is_copy_constructible_v<spirv::Module>);
    EXPECT_FALSE(std::is_copy_assignable_v<spirv::Module>);
    EXPECT_TRUE(std::is_move_constructible_v<spirv::Module>);
    EXPECT_TRUE(std::is_move_assignable_v<spirv::Module>);
}

TEST(TOSA_FOR_SPIRV_CODEGEN, InitialiseSpirvTools)
{
    // Test that we can initialise the SpirvTools correctly.
    const spvtools::SpirvTools tools{SPV_ENV_UNIVERSAL_1_6};
    GTEST_EXPECT_TRUE(tools.IsValid());
}

TEST(TOSA_FOR_SPIRV_CODEGEN, TestModuleInitialization)
{
    const auto module = CreateModule();
    EXPECT_TRUE(module);

    const auto binary = WriteToBinary(module);
    const std::string outputStr(testutils::DisassembleSPIRV(binary, false));

    EXPECT_EQ(outputStr, spirvmodels::SPIRV_BASELINE_HEADER);
}

TEST(TOSA_FOR_SPIRV_CODEGEN, LiteralStringSerializationPacksHighBitBytes)
{
    const auto module = CreateModule();
    ASSERT_TRUE(module);

    module->EmplaceInstruction(Op::OpExtension, spirv::Operand{std::string{"\xC3\xA9", 2u}});

    const auto binary = WriteToBinary(module);
    EXPECT_NE(std::find(binary.begin(), binary.end(), 0x0000A9C3u), binary.end());
    EXPECT_EQ(std::find(binary.begin(), binary.end(), 0xFFFFFFC3u), binary.end());
}

TEST(TOSA_FOR_SPIRV_CODEGEN, FinalizeGraphAutoDetectsCapabilities)
{
    const auto module = CreateModule();
    ASSERT_TRUE(module);

    EXPECT_TRUE(HasCapability(*module, Capability::CapabilityShader));
    EXPECT_TRUE(HasCapability(*module, Capability::CapabilityVulkanMemoryModel));
    EXPECT_FALSE(HasCapability(*module, Capability::CapabilityInt8));
    EXPECT_FALSE(HasCapability(*module, Capability::CapabilityGraphARM));
    EXPECT_FALSE(HasExtension(*module, "SPV_ARM_graph"));

    CreateDataType(DataType::int8_t, *module);
    CreateDataType(DataType::int16_t, *module);
    CreateDataType(DataType::int64_t, *module);
    CreateDataType(DataType::float16_t, *module);
    CreateDataType(DataType::bfloat16_t, *module);

    const auto tensorType = CreateTensor(Tensor(DataType::int32_t, {3}), *module);
    CreateConstantComposite({7u, 7u, 7u}, tensorType, *module, DataType::int32_t, true);

    Graph graph(module, "CapabilityGraph");
    EXPECT_TRUE(HasCapability(*module, Capability::CapabilityGraphARM));
    EXPECT_TRUE(HasExtension(*module, "SPV_ARM_graph"));

    graph.FinalizeGraph();

    EXPECT_TRUE(HasCapability(*module, Capability::CapabilityInt8));
    EXPECT_TRUE(HasCapability(*module, Capability::CapabilityInt16));
    EXPECT_TRUE(HasCapability(*module, Capability::CapabilityInt64));
    EXPECT_TRUE(HasCapability(*module, Capability::CapabilityFloat16));
    EXPECT_TRUE(HasCapability(*module, Capability::CapabilityBFloat16TypeKHR));
    EXPECT_TRUE(HasCapability(*module, Capability::CapabilityTensorsARM));
    EXPECT_TRUE(HasCapability(*module, Capability::CapabilityGraphARM));
    EXPECT_TRUE(HasCapability(*module, Capability::CapabilityReplicatedCompositesEXT));

    EXPECT_TRUE(HasExtension(*module, "SPV_ARM_graph"));
    EXPECT_TRUE(HasExtension(*module, "SPV_ARM_tensors"));
    EXPECT_TRUE(HasExtension(*module, "SPV_EXT_replicated_composites"));
    EXPECT_TRUE(HasExtension(*module, "SPV_KHR_bfloat16"));
}

TEST(TOSA_FOR_SPIRV_CODEGEN, FinalizeGraphAutoDetectsFP8CapabilityAndExtension)
{
    struct FP8TypeCase
    {
        const char* graphName;
        DataType dataType;
        FPEncoding fpEncoding;
    };

    for (const auto& type : {FP8TypeCase{"FP8E4M3CapabilityGraph",
                                          DataType::fp8e4m3_t,
                                          FPEncoding::FPEncodingFloat8E4M3EXT},
                             FP8TypeCase{"FP8E5M2CapabilityGraph",
                                          DataType::fp8e5m2_t,
                                          FPEncoding::FPEncodingFloat8E5M2EXT}})
    {
        SCOPED_TRACE(type.graphName);
        const auto module = CreateModule();
        ASSERT_TRUE(module);

        Graph graph(module, type.graphName);
        const auto input = graph.AddInput(Tensor(type.dataType, {1}), 0);
        graph.AddOutput(input, 1);
        graph.FinalizeGraph();

        EXPECT_TRUE(HasCapability(*module, Capability::CapabilityFloat8EXT));
        EXPECT_TRUE(HasExtension(*module, "SPV_EXT_float8"));
        EXPECT_TRUE(HasFloatType(*module, 8U, type.fpEncoding));
    }
}

std::vector<int64_t> ExtractShapeFromTensor(const spirv::Instruction* tensorInstruction)
{
    const auto tensorShape = tensorInstruction->m_Operands[3].m_InstructionPtr;

    if (tensorShape->m_Opcode == spv::Op::OpConstantCompositeReplicateEXT)
    {
        const unsigned int value = tensorShape->m_Operands[2].m_InstructionPtr->m_Operands[2].m_LiteralWord;
        const auto array = tensorShape->m_Operands[0].m_InstructionPtr;
        const unsigned int size = array->m_Operands[2].m_InstructionPtr->m_Operands[2].m_LiteralWord;
        return std::vector<int64_t>(size, value);
    }
    std::vector<int64_t> shapeVector;
    for (auto operandIt = std::next(tensorShape->m_Operands.begin(), 2); operandIt != tensorShape->m_Operands.end();
         ++operandIt)
    {
        shapeVector.push_back(operandIt->m_InstructionPtr->m_Operands[2].m_LiteralWord);
    }
    return shapeVector;
}

TEST(TOSA_FOR_SPIRV_CODEGEN, TestInputOutputOrder)
{
    const auto module = CreateModule();
    EXPECT_TRUE(module);

    tosa::Graph graph(module);

    const auto input1 = graph.AddInput(tosa::Tensor{tosa::DataType::int32_t, {1}}, 0);
    graph.AddOutput(input1, 5);

    const auto input2 = graph.AddInput(tosa::Tensor{tosa::DataType::int32_t, {2}}, 1);
    const auto input3 = graph.AddInput(tosa::Tensor{tosa::DataType::int32_t, {3}}, 2);
    graph.AddOutput(input2, 6);
    graph.AddOutput(input3, 7);

    const auto input4 = graph.AddInput(tosa::Tensor{tosa::DataType::int32_t, {4}}, 3);
    const auto input5 = graph.AddInput(tosa::Tensor{tosa::DataType::int32_t, {5}}, 4);
    graph.AddOutput(input5, 8);
    graph.AddOutput(input4, 9);
    graph.AddOutput(input4, 10);

    graph.FinalizeGraph();

    const auto [graphTypeBegin, graphTypeEnd] = module->GetInstructionsOfType(spv::Op::OpTypeGraphARM);
    EXPECT_EQ(std::distance(graphTypeBegin, graphTypeEnd), 1);

    const auto [entryPointBegin, entryPointEnd] = module->GetInstructionsOfType(spv::Op::OpGraphEntryPointARM);
    EXPECT_EQ(std::distance(entryPointBegin, entryPointEnd), 1);
    const auto entryPointInstruction = *entryPointBegin;

    const auto graphTypeInstruction = *graphTypeBegin;
    EXPECT_EQ(graphTypeInstruction.m_Operands.size(), entryPointInstruction.m_Operands.size());
    constexpr unsigned int inputSize = 5;
    constexpr unsigned int outputSize = 6;
    EXPECT_EQ(graphTypeInstruction.m_Operands.size(), inputSize + outputSize + 2);
    EXPECT_EQ(graphTypeInstruction.m_Operands[1].m_LiteralWord, inputSize);

    // map the bindings in the module to the opVariables that will be the operands of GraphEntryPoint
    std::unordered_map<const spirv::Instruction*, unsigned int> opVariableToBindingId;
    auto [decorateBegin, decorateEnd] = module->GetInstructionsOfType(spv::Op::OpDecorate);
    for (auto it = decorateBegin; it != decorateEnd; ++it)
    {
        if (it->m_Operands[1].m_LiteralWord != static_cast<uint32_t>(spv::Decoration::DecorationBinding))
        {
            continue;
        }

        const auto opVariable = it->m_Operands[0].m_InstructionPtr;
        opVariableToBindingId.emplace(opVariable, it->m_Operands[2].m_LiteralWord);
    }

    // binding ids of entry points should now be in order
    unsigned int expectedBindingId = 0;
    for (auto opVariable = entryPointInstruction.m_Operands.begin() + 2;
         opVariable != entryPointInstruction.m_Operands.end();
         ++opVariable)
    {
        const unsigned int bindingId = opVariableToBindingId.at(opVariable->m_InstructionPtr);
        EXPECT_EQ(bindingId, expectedBindingId++);
    }

    // verify tensor type instructions are in order using their shapes
    unsigned int expectedShape = 1;
    auto graphTypeInputEnd = graphTypeInstruction.m_Operands.begin() + inputSize + 2;
    for (auto tensor = graphTypeInstruction.m_Operands.begin() + 2;
         tensor != graphTypeInstruction.m_Operands.begin() + inputSize + 2;
         ++tensor)
    {
        const auto tensorShape = ExtractShapeFromTensor(tensor->m_InstructionPtr);
        EXPECT_EQ(tensorShape[0], expectedShape++);
    }

    unsigned int index = 0;
    std::array<unsigned int, 6> expectedOutputShapes = {1, 2, 3, 5, 4, 4};
    for (auto tensor = graphTypeInputEnd; tensor != graphTypeInstruction.m_Operands.end(); ++tensor)
    {
        const auto tensorShape = ExtractShapeFromTensor(tensor->m_InstructionPtr);
        EXPECT_EQ(tensorShape[0], expectedOutputShapes[index++]);
    }
}

// Test CreateDataType Function
TEST(GraphTests, CreateDataType)
{

    const auto sharedModule = CreateModule();

    auto int4 = CreateDataType(DataType::int4_t, *sharedModule);
    auto int16 = CreateDataType(DataType::int16_t, *sharedModule);
    auto int32 = CreateDataType(DataType::int32_t, *sharedModule);
    auto float16 = CreateDataType(DataType::float16_t, *sharedModule);
    auto float32 = CreateDataType(DataType::float32_t, *sharedModule);
    auto bfloat16 = CreateDataType(DataType::bfloat16_t, *sharedModule);
    auto fp8e4m3 = CreateDataType(DataType::fp8e4m3_t, *sharedModule);
    auto fp8e5m2 = CreateDataType(DataType::fp8e5m2_t, *sharedModule);
    auto boolType = CreateDataType(DataType::bool_t, *sharedModule);

    CheckDataType(int4.m_InstructionPtr, DataType::int4_t);
    CheckDataType(int16.m_InstructionPtr, DataType::int16_t);
    CheckDataType(int32.m_InstructionPtr, DataType::int32_t);
    CheckDataType(float16.m_InstructionPtr, DataType::float16_t);
    CheckDataType(float32.m_InstructionPtr, DataType::float32_t);
    CheckDataType(bfloat16.m_InstructionPtr, DataType::bfloat16_t);
    CheckDataType(fp8e4m3.m_InstructionPtr, DataType::fp8e4m3_t);
    CheckDataType(fp8e5m2.m_InstructionPtr, DataType::fp8e5m2_t);
    CheckDataType(boolType.m_InstructionPtr, DataType::bool_t);
}

TEST(GraphTests, BFloat16SpirvEncoding)
{
    const auto sharedModule = CreateModule();

    const auto bfloat16 = CreateDataType(DataType::bfloat16_t, *sharedModule);

    ASSERT_EQ(bfloat16.m_InstructionPtr->GetOpCode(), Op::OpTypeFloat);
    ASSERT_EQ(bfloat16.m_InstructionPtr->m_Operands.size(), 3);
    EXPECT_EQ(bfloat16.m_InstructionPtr->m_Operands[1].m_LiteralWord, 16);
    EXPECT_EQ(bfloat16.m_InstructionPtr->m_Operands[2].m_LiteralWord,
              static_cast<uint32_t>(FPEncoding::FPEncodingBFloat16KHR));
}

TEST(GraphTests, FP8SpirvEncoding)
{
    struct FP8TypeCase
    {
        DataType dataType;
        FPEncoding fpEncoding;
    };

    for (const auto& type : {FP8TypeCase{DataType::fp8e4m3_t, FPEncoding::FPEncodingFloat8E4M3EXT},
                             FP8TypeCase{DataType::fp8e5m2_t, FPEncoding::FPEncodingFloat8E5M2EXT}})
    {
        const auto sharedModule = CreateModule();

        const auto fp8Type = CreateDataType(type.dataType, *sharedModule);

        ASSERT_EQ(fp8Type.m_InstructionPtr->GetOpCode(), Op::OpTypeFloat);
        ASSERT_EQ(fp8Type.m_InstructionPtr->m_Operands.size(), 3);
        EXPECT_EQ(fp8Type.m_InstructionPtr->m_Operands[1].m_LiteralWord, 8);
        EXPECT_EQ(fp8Type.m_InstructionPtr->m_Operands[2].m_LiteralWord,
                  static_cast<uint32_t>(type.fpEncoding));
    }
}

TEST(GraphTests, CreateConstant)
{
    using namespace tosa;
    const auto sharedModule = CreateModule();

    auto int4 = CreateConstant(123, DataType::int4_t, *sharedModule);
    auto int16 = CreateConstant(123, DataType::int16_t, *sharedModule);
    auto int32 = CreateConstant(123, DataType::int32_t, *sharedModule);
    auto int48 = CreateConstantDouble(123, 123, *sharedModule);
    auto float16 = CreateConstant(123, DataType::float16_t, *sharedModule);
    auto float32 = CreateConstant(123, DataType::float32_t, *sharedModule);
    auto bfloat16 = CreateConstant(123, DataType::bfloat16_t, *sharedModule);

    CheckConstant(int4.m_InstructionPtr, DataType::int4_t, 123);
    CheckConstant(int16.m_InstructionPtr, DataType::int16_t, 123);
    CheckConstant(int32.m_InstructionPtr, DataType::int32_t, 123);
    CheckConstant(int48.m_InstructionPtr, DataType::int48_t, 123, 123);
    CheckConstant(float16.m_InstructionPtr, DataType::float16_t, 123);
    CheckConstant(float32.m_InstructionPtr, DataType::float32_t, 123);
    CheckConstant(bfloat16.m_InstructionPtr, DataType::bfloat16_t, 123);

    auto boolTrue = CreateConstant(1, DataType::bool_t, *sharedModule);
    auto boolFalse = CreateConstant(0, DataType::bool_t, *sharedModule);

    EXPECT_EQ(boolTrue.m_InstructionPtr->GetOpCode(), spv::Op::OpConstantTrue);
    EXPECT_EQ(boolFalse.m_InstructionPtr->GetOpCode(), spv::Op::OpConstantFalse);
}

TEST(GraphTests, CreateConstantCompositeBasic)
{
    using namespace tosa;
    const auto sharedModule = CreateModule();

    std::vector<uint32_t> values = {2, 2};
    std::vector<DataType> types = {DataType::int4_t,
                                   DataType::int8_t,
                                   DataType::int16_t,
                                   DataType::int32_t,
                                   DataType::uint8_t,
                                   DataType::uint16_t,
                                   DataType::uint32_t,
                                   DataType::float16_t,
                                   DataType::float32_t,
                                   DataType::bfloat16_t,
                                   DataType::bool_t};

    for (auto dt : types)
    {
        auto typeId = CreateDataType(dt, *sharedModule);
        auto result = CreateConstantComposite(values, typeId, *sharedModule);

        CheckConstantComposite(result.m_InstructionPtr, values, DataType::uint32_t, dt);
    }
}

TEST(GraphTests, CreateCreateConstantCompositeDouble)
{
    using namespace tosa;
    const auto sharedModule = CreateModule();

    const std::vector<uint32_t> values = {2, 2};

    const auto typeId = CreateDataType(DataType::int48_t, *sharedModule);
    const auto result = CreateConstantComposite(values, typeId, *sharedModule, DataType::int48_t);

    CheckConstantComposite(result.m_InstructionPtr, values, DataType::int48_t, DataType::int48_t);
}

TEST(GraphTests, CreateConstantCompositeInt48RejectsOddWordCount)
{
    const auto sharedModule = CreateModule();

    const auto typeId = CreateTensor(Tensor(DataType::int48_t, {1}), *sharedModule);
    const auto result = CreateConstantComposite({1u}, typeId, *sharedModule, DataType::int48_t);

    ASSERT_NE(result.m_InstructionPtr, nullptr);
    EXPECT_TRUE(IsError(result.m_InstructionPtr));
    EXPECT_EQ(CheckError(result.m_InstructionPtr), TFSCError::InvalidAttribute);
    EXPECT_TRUE(WriteToBinary(sharedModule).empty());
}

TEST(GraphTests, CreateConstantCompositeInt64UsesTwoLiteralWords)
{
    const auto sharedModule = CreateModule();

    const auto typeId = CreateTensor(Tensor(DataType::int64_t, {1}), *sharedModule);
    const std::vector<uint32_t> values = {0x33445566u, 0x00001122u};
    const auto result = CreateConstantComposite(values, typeId, *sharedModule, DataType::int64_t);

    ASSERT_NE(result.m_InstructionPtr, nullptr);
    ASSERT_EQ(result.m_InstructionPtr->GetOpCode(), Op::OpConstantComposite);
    ASSERT_EQ(result.m_InstructionPtr->m_Operands.size(), 3u);

    const auto* constant = result.m_InstructionPtr->m_Operands[2].m_InstructionPtr;
    ASSERT_NE(constant, nullptr);
    ASSERT_EQ(constant->GetOpCode(), Op::OpConstant);
    ASSERT_EQ(constant->m_Operands.size(), 4u);
    EXPECT_EQ(constant->m_Operands[2].m_LiteralWord, values[0]);
    EXPECT_EQ(constant->m_Operands[3].m_LiteralWord, values[1]);
}

TEST(GraphTests, CreateConstantCompositeTypedBool)
{
    const auto sharedModule = CreateModule();
    ASSERT_TRUE(sharedModule);

    // Construct a bool tensor type to use as the typeId
    Tensor boolTensor(tosa::DataType::bool_t, {3});
    const auto typeId = CreateTensor(boolTensor, *sharedModule);

    const std::vector<uint32_t> boolData = {1, 0, 1};

    const auto result = CreateConstantComposite(boolData, typeId, *sharedModule, tosa::DataType::bool_t);

    ASSERT_EQ(result.m_InstructionPtr->GetOpCode(), spv::Op::OpConstantComposite);
    ASSERT_EQ(result.m_InstructionPtr->m_Operands.size(), boolData.size() + 2);

    // Verify each element is a bool constant
    for (size_t i = 0; i < boolData.size(); ++i)
    {
        const auto constant = result.m_InstructionPtr->m_Operands[i + 2].m_InstructionPtr;
        if (boolData[i] == 1)
        {
            EXPECT_EQ(constant->GetOpCode(), spv::Op::OpConstantTrue) << "Expected OpConstantTrue for index " << i;
        }
        else
        {
            EXPECT_EQ(constant->GetOpCode(), spv::Op::OpConstantFalse) << "Expected OpConstantFalse for index " << i;
        }
    }
}

TEST(GraphTests, CreateTensor)
{
    const auto sharedModule = CreateModule();

    Tensor tensor(DataType::float32_t, {1, 3, 3, 1});
    auto result = CreateTensor(tensor, *sharedModule);
    CheckTensorType(result.m_InstructionPtr, DataType::float32_t, 4, {1, 3, 3, 1});

    Tensor emptyTensor(DataType::float32_t, {});
    auto emptyResult = CreateTensor(emptyTensor, *sharedModule);
    CheckTensorType(emptyResult.m_InstructionPtr, DataType::float32_t, 1, {});

    Tensor int32Tensor(DataType::int32_t, {2, 3, 4, 5});
    result = CreateTensor(int32Tensor, *sharedModule);
    CheckTensorType(result.m_InstructionPtr, DataType::int32_t, 4, {2, 3, 4, 5});

    Tensor int16Tensor(DataType::int16_t, {2, 3, 4, 5});
    result = CreateTensor(int16Tensor, *sharedModule);
    CheckTensorType(result.m_InstructionPtr, DataType::int16_t, 4, {2, 3, 4, 5});

    Tensor int8Tensor(DataType::int8_t, {2, 3, 4, 5});
    result = CreateTensor(int8Tensor, *sharedModule);
    CheckTensorType(result.m_InstructionPtr, DataType::int8_t, 4, {2, 3, 4, 5});
}

// Test Graph Constructor
TEST(GraphTests, Constructor)
{
    const auto sharedModule = CreateModule();
    Graph graph(sharedModule, "TestGraph");

    EXPECT_EQ(graph.GetName(), "TestGraph");
}

// Test AddOperator
TEST(GraphTests, AddOperator)
{
    const auto sharedModule = CreateModule();
    Graph graph(sharedModule, "TestGraph");

    Tensor inputTensor(DataType::int32_t, {2, 3, 4});
    ResId input1 = graph.AddInput(inputTensor, 0);
    ResId input2 = graph.AddInput(inputTensor, 1);

    Tensor outputTensor(DataType::int32_t, {2, 3, 4});
    std::vector<Tensor> outputs = {outputTensor};
    std::vector<Attribute> attributes = {};

    auto result = graph.AddOperator(OperatorEnum::Add, {input1, input2}, outputs, attributes);

    EXPECT_FALSE(result.empty());
    EXPECT_FALSE(tfsc::IsError(result[0]));
}

TEST(GraphTests, AddOperatorPreservesInt48ScalarHighWord)
{
    const auto sharedModule = CreateModule();
    Graph graph(sharedModule, "Int48ScalarAttribute");

    const Tensor tensor(DataType::int32_t, {1});
    const ResId input = graph.AddInput(tensor, 0);
    const int64_t value = 0x0000112233445566LL;
    const Attribute minValue(std::vector<int64_t>{value}, DataType::int48_t, {1});
    const Attribute maxValue(std::vector<int64_t>{value}, DataType::int48_t, {1});

    auto result = graph.AddOperator(OperatorEnum::Clamp, {input}, {tensor}, {minValue, maxValue, Attribute{0u}});

    ASSERT_EQ(result.size(), 1u);
    ASSERT_FALSE(IsError(result[0]));
    ASSERT_GE(result[0]->m_Operands.size(), 5u);

    const auto* minConstant = result[0]->m_Operands[4].m_InstructionPtr;
    ASSERT_NE(minConstant, nullptr);
    ASSERT_EQ(minConstant->GetOpCode(), Op::OpConstant);
    ASSERT_EQ(minConstant->m_Operands.size(), 4u);
    EXPECT_EQ(minConstant->m_Operands[2].m_LiteralWord, 0x33445566u);
    EXPECT_EQ(minConstant->m_Operands[3].m_LiteralWord, 0x00001122u);
}

TEST(GraphTests, LargeConcatConsumesAllInputsAndKeepsOutputType)
{
    const auto sharedModule = CreateModule();
    Graph graph(sharedModule, "LargeConcat");

    std::vector<ResId> inputs;
    inputs.reserve(300u);
    for (uint32_t idx = 0; idx < 300u; ++idx)
    {
        inputs.push_back(graph.AddInput(Tensor{DataType::int32_t, {1, 2}}, idx));
    }

    const Tensor outputTensor(DataType::int32_t, {300, 2});
    const ResId graphRes = graph.AddConcatOperator(inputs, Attribute{0u}, outputTensor);
    ASSERT_NE(graphRes, nullptr);
    ASSERT_FALSE(IsError(graphRes));

    CheckTensorType(graphRes->m_Operands[0].m_InstructionPtr, DataType::int32_t, 2, outputTensor.GetTensorShape());

    const auto isConcatInstruction = [](const spirv::Instruction* instruction) {
        return instruction != nullptr && instruction->GetOpCode() == Op::OpExtInst &&
               instruction->m_Operands.size() > 3u && instruction->m_Operands[3].m_Type == spirv::LITERAL_WORD &&
               instruction->m_Operands[3].m_LiteralWord ==
                   static_cast<uint32_t>(GetTOSAInstructions(OperatorEnum::Concat));
    };

    std::set<const spirv::Instruction*> collectedInputs;
    size_t concatInstructionCount = 0u;
    const auto collectInputs = [&](const auto& self, const spirv::Instruction* instruction) -> void {
        ASSERT_TRUE(isConcatInstruction(instruction));
        ++concatInstructionCount;
        for (auto operand = instruction->m_Operands.begin() + 5; operand != instruction->m_Operands.end(); ++operand)
        {
            ASSERT_EQ(operand->m_Type, spirv::INSTRUCTION_POINTER);
            const auto* child = operand->m_InstructionPtr;
            if (isConcatInstruction(child))
            {
                self(self, child);
                continue;
            }
            collectedInputs.insert(child);
        }
    };
    collectInputs(collectInputs, graphRes);

    EXPECT_GT(concatInstructionCount, 1u);
    EXPECT_EQ(collectedInputs.size(), inputs.size());
    for (const auto* input : inputs)
    {
        EXPECT_EQ(collectedInputs.count(input), 1u);
    }
}

TEST(GraphTests, AddInput)
{
    const auto sharedModule = CreateModule();
    Graph graph(sharedModule, "TestGraph");

    Tensor inputTensor(DataType::float32_t, {4, 4});
    ResId res1 = graph.AddInput(inputTensor, 1);
    ResId res2 = graph.AddInput(inputTensor, 2);

    EXPECT_TRUE(res1 != nullptr);
    EXPECT_TRUE(res2 != nullptr);
}

// Test AddExternalGraphConstant
TEST(GraphTests, AddExternalGraphConstant)
{
    const auto sharedModule = CreateModule();
    Graph graph(sharedModule, "TestGraph");

    Tensor tensor(DataType::int32_t, {2, 2});
    ResId res = graph.AddGraphConstant(tensor);

    EXPECT_TRUE(res != nullptr);
}

// Test FinalizeGraph
TEST(GraphTests, FinalizeGraph)
{
    const auto sharedModule = CreateModule();
    Graph graph(sharedModule, "TestGraph");

    graph.FinalizeGraph();

    auto range = sharedModule->GetInstructionsOfType(spv::Op::OpGraphEndARM);
    EXPECT_NE(range.first, range.second);
}

// Test FinalizeGraphLoop
TEST(GraphTests, FinalizeGraphLoop)
{
    const auto sharedModule = CreateModule();
    Graph graph(sharedModule, "TestGraph");

    Tensor inputTensor(DataType::int32_t, {2, 2});
    static_cast<void>(graph.AddInput(inputTensor, 0));

    Tensor outputTensor(DataType::int32_t, {2, 2});
    ResId outputRes = graph.AddGraphConstant(outputTensor);

    graph.AddOutput(outputRes, 1);

    graph.FinalizeGraph();

    auto range = sharedModule->GetInstructionsOfType(spv::Op::OpGraphEndARM);
    EXPECT_NE(range.first, range.second);
}

TEST(GraphTests, CreateAttribute)
{
    const auto sharedModule = CreateModule();

    std::vector<uint32_t> data = {12, 12};
    Attribute attribute(data, DataType::uint32_t);

    auto result = CreateAttribute(attribute, *sharedModule);
    CheckConstantComposite(result.m_InstructionPtr, data, DataType::uint32_t, DataType::uint32_t);
}

TEST(GraphTests, CreateAttributeNestedTensorConstant)
{
    const auto sharedModule = CreateModule();
    ASSERT_TRUE(sharedModule);

    std::vector<int32_t> values(32);
    for (int32_t idx = 0; idx < 32; ++idx)
    {
        values[static_cast<size_t>(idx)] = idx;
    }

    const Attribute attribute(values, DataType::int32_t, {1, 32});
    const auto result = CreateAttribute(attribute, *sharedModule);

    ASSERT_EQ(result.m_InstructionPtr->GetOpCode(), spv::Op::OpConstantComposite);
    CheckTensorType(result.m_InstructionPtr->m_Operands[0].m_InstructionPtr, DataType::int32_t, 2, {1, 32});
    ASSERT_EQ(result.m_InstructionPtr->m_Operands.size(), 3);

    const auto* rowConstant = result.m_InstructionPtr->m_Operands[2].m_InstructionPtr;
    ASSERT_NE(rowConstant, nullptr);
    ASSERT_EQ(rowConstant->GetOpCode(), spv::Op::OpConstantComposite);
    CheckTensorType(rowConstant->m_Operands[0].m_InstructionPtr, DataType::int32_t, 1, {32});
    ASSERT_EQ(rowConstant->m_Operands.size(), 34);

    for (size_t idx = 0; idx < 32; ++idx)
    {
        CheckConstant(rowConstant->m_Operands[idx + 2].m_InstructionPtr, DataType::int32_t, static_cast<uint32_t>(idx));
    }

    Graph graph(sharedModule, "TestGraph");
    graph.AddOutput(result.m_InstructionPtr, 0);
    graph.FinalizeGraph();

    std::string validationErrors;
    spvtools::SpirvTools tools{SPV_ENV_UNIVERSAL_1_6};
    tools.SetMessageConsumer([&](spv_message_level_t, const char*, const spv_position_t&, const char* message) {
        validationErrors += message;
        validationErrors.push_back('\n');
    });

    EXPECT_TRUE(tools.Validate(WriteToBinary(sharedModule))) << validationErrors;
}

TEST(GraphTests, CreateAttributeNestedTensorConstantSplatReducesWholeTensor)
{
    const auto sharedModule = CreateModule();
    ASSERT_TRUE(sharedModule);

    std::vector<int32_t> values(32, 7);
    const Attribute attribute(values, DataType::int32_t, {1, 32});
    const auto result = CreateAttribute(attribute, *sharedModule);

    ASSERT_EQ(result.m_InstructionPtr->GetOpCode(), spv::Op::OpConstantCompositeReplicateEXT);
    CheckTensorType(result.m_InstructionPtr->m_Operands[0].m_InstructionPtr, DataType::int32_t, 2, {1, 32});
    ASSERT_EQ(result.m_InstructionPtr->m_Operands.size(), 3);
    CheckConstant(result.m_InstructionPtr->m_Operands[2].m_InstructionPtr, DataType::int32_t, 7u);
}

TEST(GraphTests, AttributeConversion)
{
    int32_t negativeValue = -1;
    std::vector<int32_t> input = {negativeValue};

    // Construct Attribute using uint32_t as target type
    Attribute attr1(input, DataType::uint32_t);

    const auto& dataUint32 = attr1.GetData();
    ASSERT_EQ(dataUint32.size(), 1);
    EXPECT_EQ(dataUint32[0], static_cast<uint32_t>(negativeValue));
}
