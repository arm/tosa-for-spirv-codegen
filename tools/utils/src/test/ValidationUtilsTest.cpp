//
// Copyright © 2026 Arm Ltd and Contributors. All rights reserved.
// SPDX-License-Identifier: Apache-2.0
//

#include <Instruction.hpp>
#include <Operand.hpp>
#include <Tensor.hpp>
#include <ValidationUtils.hpp>

#include <gtest/gtest.h>

namespace
{

using namespace tfsc;
using namespace tfsc::spirv;

Instruction MakeIntType(uint32_t width)
{
    return {spv::Op::OpTypeInt, {Operand{1u, RES_ID}, Operand{width}, Operand{0u}}};
}

Instruction MakeFloatType(uint32_t width) { return {spv::Op::OpTypeFloat, {Operand{1u, RES_ID}, Operand{width}}}; }

Instruction MakeFloatType(uint32_t width, spv::FPEncoding encoding)
{
    auto instruction = MakeFloatType(width);
    instruction.m_Operands.emplace_back(static_cast<uint32_t>(encoding));
    return instruction;
}

Instruction MakeBoolType() { return {spv::Op::OpTypeBool, {Operand{1u, RES_ID}}}; }

Instruction MakeScalarConstant(const Instruction& typeInstruction, uint32_t resultId, uint32_t value)
{
    return {spv::Op::OpConstant, {Operand{&typeInstruction}, Operand{resultId, RES_ID}, Operand{value}}};
}

Instruction
MakeInt48Constant(const Instruction& typeInstruction, uint32_t resultId, uint32_t lowWord, uint32_t highWord)
{
    return {spv::Op::OpConstant,
            {Operand{&typeInstruction}, Operand{resultId, RES_ID}, Operand{lowWord}, Operand{highWord}}};
}

Instruction MakeBoolConstant(const Instruction& typeInstruction, uint32_t resultId, bool value)
{
    return {value ? spv::Op::OpConstantTrue : spv::Op::OpConstantFalse,
            {Operand{&typeInstruction}, Operand{resultId, RES_ID}}};
}

Instruction MakeArrayType(const Instruction& elementTypeInstruction, const Instruction& lengthInstruction)
{
    return {spv::Op::OpTypeArray, {Operand{7u, RES_ID}, Operand{&elementTypeInstruction}, Operand{&lengthInstruction}}};
}

Instruction MakeTensorType(const Instruction& dataTypeInstruction,
                           const Instruction& rankInstruction,
                           const Instruction& shapeInstruction)
{
    return {
        spv::Op::OpTypeTensorARM,
        {Operand{8u, RES_ID}, Operand{&dataTypeInstruction}, Operand{&rankInstruction}, Operand{&shapeInstruction}}};
}

} // namespace

TEST(ValidationUtilsTest, CheckDataTypeAcceptsSupportedTypes)
{
    const Instruction int32Type = MakeIntType(32);
    const Instruction float32Type = MakeFloatType(32);
    const Instruction boolType = MakeBoolType();

    EXPECT_NO_THROW(CheckDataType(&int32Type, tosa::DataType::uint32_t));
    EXPECT_NO_THROW(CheckDataType(&float32Type, tosa::DataType::float32_t));
    EXPECT_NO_THROW(CheckDataType(&boolType, tosa::DataType::bool_t));
}

TEST(ValidationUtilsTest, CheckDataTypeRejectsInvalidOperandsAndMismatchedTypes)
{
    const Instruction malformedFloat = {spv::Op::OpTypeFloat, {Operand{1u, RES_ID}}};
    const Instruction int16Type = MakeIntType(16);

    EXPECT_THROW(CheckDataType(&malformedFloat, tosa::DataType::float32_t), std::invalid_argument);
    EXPECT_THROW(CheckDataType(&int16Type, tosa::DataType::float32_t), std::invalid_argument);
}

TEST(ValidationUtilsTest, CheckDataTypeRequiresFP8Encoding)
{
    struct FP8EncodingCase
    {
        tosa::DataType dataType;
        spv::FPEncoding matchingEncoding;
        spv::FPEncoding mismatchedEncoding;
    };

    const auto unencodedFp8Type = MakeFloatType(8u);
    for (const auto& type : {FP8EncodingCase{tosa::DataType::fp8e4m3_t,
                                             spv::FPEncoding::FPEncodingFloat8E4M3EXT,
                                             spv::FPEncoding::FPEncodingFloat8E5M2EXT},
                             FP8EncodingCase{tosa::DataType::fp8e5m2_t,
                                             spv::FPEncoding::FPEncodingFloat8E5M2EXT,
                                             spv::FPEncoding::FPEncodingFloat8E4M3EXT}})
    {
        const auto matchingType = MakeFloatType(8u, type.matchingEncoding);
        const auto mismatchedType = MakeFloatType(8u, type.mismatchedEncoding);

        EXPECT_NO_THROW(CheckDataType(&matchingType, type.dataType));
        EXPECT_THROW(CheckDataType(&mismatchedType, type.dataType), std::invalid_argument);
        EXPECT_THROW(CheckDataType(&unencodedFp8Type, type.dataType), std::invalid_argument);
    }
}

TEST(ValidationUtilsTest, CheckResIdRejectsBadOperands)
{
    EXPECT_NO_THROW(CheckResID(Operand{42u, RES_ID}));
    EXPECT_THROW(CheckResID(Operand{0u, RES_ID}), std::invalid_argument);
    EXPECT_THROW(CheckResID(Operand{42u, LITERAL_WORD}), std::invalid_argument);
}

TEST(ValidationUtilsTest, CheckConstantValidatesIntegerBoolAndInt48Forms)
{
    const Instruction int32Type = MakeIntType(32);
    const Instruction int48Type = MakeIntType(64);
    const Instruction boolType = MakeBoolType();

    const Instruction intConstant = MakeScalarConstant(int32Type, 10u, 7u);
    const Instruction int48Constant = MakeInt48Constant(int48Type, 11u, 123u, 456u);
    const Instruction trueConstant = MakeBoolConstant(boolType, 12u, true);

    EXPECT_NO_THROW(CheckConstant(&intConstant, tosa::DataType::uint32_t, 7u));
    EXPECT_NO_THROW(CheckConstant(&int48Constant, tosa::DataType::int48_t, 123u, 456u));
    EXPECT_NO_THROW(CheckConstant(&trueConstant, tosa::DataType::bool_t, 1u));

    EXPECT_THROW(CheckConstant(&int48Constant, tosa::DataType::int48_t, 123u, 999u), std::invalid_argument);
    EXPECT_THROW(CheckConstant(&trueConstant, tosa::DataType::bool_t, 0u), std::invalid_argument);

    const Instruction wrongOpcode = {spv::Op::OpAny, {Operand{&int32Type}, Operand{13u, RES_ID}, Operand{1u}}};
    EXPECT_THROW(CheckConstant(&wrongOpcode, tosa::DataType::uint32_t, 1u), std::invalid_argument);
}

TEST(ValidationUtilsTest, CheckConstantCompositeSupportsCompositeReplicateAndNull)
{
    const Instruction uintType = MakeIntType(32);
    const Instruction shapeLength = MakeScalarConstant(uintType, 20u, 2u);
    const Instruction firstValue = MakeScalarConstant(uintType, 21u, 3u);
    const Instruction secondValue = MakeScalarConstant(uintType, 22u, 4u);
    const Instruction arrayType = MakeArrayType(uintType, shapeLength);

    const Instruction composite = {
        spv::Op::OpConstantComposite,
        {Operand{&arrayType}, Operand{30u, RES_ID}, Operand{&firstValue}, Operand{&secondValue}}};
    const Instruction replicate = {spv::Op::OpConstantCompositeReplicateEXT,
                                   {Operand{&arrayType}, Operand{31u, RES_ID}, Operand{&firstValue}}};
    const Instruction nullComposite = {spv::Op::OpConstantNull, {Operand{&arrayType}, Operand{32u, RES_ID}}};

    EXPECT_NO_THROW(CheckConstantComposite(&composite, {3u, 4u}, tosa::DataType::uint32_t, tosa::DataType::uint32_t));
    EXPECT_NO_THROW(CheckConstantComposite(&replicate, {}, tosa::DataType::uint32_t, tosa::DataType::uint32_t));
    EXPECT_NO_THROW(CheckConstantComposite(&nullComposite, {}, tosa::DataType::uint32_t, tosa::DataType::uint32_t));

    const Instruction malformedComposite = {spv::Op::OpConstantComposite,
                                            {Operand{&arrayType}, Operand{33u, RES_ID}, Operand{9u}}};
    EXPECT_THROW(CheckConstantComposite(&malformedComposite, {9u}, tosa::DataType::uint32_t, tosa::DataType::uint32_t),
                 std::invalid_argument);
}

TEST(ValidationUtilsTest, CheckConstantCompositeSupportsNestedTensorConstants)
{
    const Instruction uintType = MakeIntType(32);

    const Instruction rank1 = MakeScalarConstant(uintType, 40u, 1u);
    const Instruction rank2 = MakeScalarConstant(uintType, 41u, 2u);

    const Instruction shapeLen1 = MakeScalarConstant(uintType, 42u, 1u);
    const Instruction shapeLen2 = MakeScalarConstant(uintType, 43u, 2u);
    const Instruction dimRows = MakeScalarConstant(uintType, 44u, 2u);
    const Instruction dimCols = MakeScalarConstant(uintType, 45u, 2u);

    const Instruction rowShapeArrayType = MakeArrayType(uintType, shapeLen1);
    const Instruction rowShape = {spv::Op::OpConstantComposite,
                                  {Operand{&rowShapeArrayType}, Operand{46u, RES_ID}, Operand{&dimCols}}};
    const Instruction rowTensorType = MakeTensorType(uintType, rank1, rowShape);

    const Instruction parentShapeArrayType = MakeArrayType(uintType, shapeLen2);
    const Instruction parentShape = {
        spv::Op::OpConstantComposite,
        {Operand{&parentShapeArrayType}, Operand{47u, RES_ID}, Operand{&dimRows}, Operand{&dimCols}}};
    const Instruction parentTensorType = MakeTensorType(uintType, rank2, parentShape);

    const Instruction v0 = MakeScalarConstant(uintType, 48u, 10u);
    const Instruction v1 = MakeScalarConstant(uintType, 49u, 11u);
    const Instruction v2 = MakeScalarConstant(uintType, 50u, 12u);
    const Instruction v3 = MakeScalarConstant(uintType, 51u, 13u);

    const Instruction row0 = {
        spv::Op::OpConstantComposite,
        {Operand{&rowTensorType}, Operand{52u, RES_ID}, Operand{&v0}, Operand{&v1}}};
    const Instruction row1 = {
        spv::Op::OpConstantComposite,
        {Operand{&rowTensorType}, Operand{53u, RES_ID}, Operand{&v2}, Operand{&v3}}};
    const Instruction parent = {
        spv::Op::OpConstantComposite,
        {Operand{&parentTensorType}, Operand{54u, RES_ID}, Operand{&row0}, Operand{&row1}}};

    EXPECT_NO_THROW(
        CheckConstantComposite(&parent, {10u, 11u, 12u, 13u}, tosa::DataType::uint32_t, tosa::DataType::uint32_t));
}

TEST(ValidationUtilsTest, CheckTensorTypeValidatesTensorRankAndShape)
{
    const Instruction uintType = MakeIntType(32);
    const Instruction rankValue = MakeScalarConstant(uintType, 40u, 2u);
    const Instruction shapeLength = MakeScalarConstant(uintType, 41u, 2u);
    const Instruction dim0 = MakeScalarConstant(uintType, 42u, 3u);
    const Instruction dim1 = MakeScalarConstant(uintType, 43u, 4u);
    const Instruction shapeArrayType = MakeArrayType(uintType, shapeLength);
    const Instruction shapeValue = {spv::Op::OpConstantComposite,
                                    {Operand{&shapeArrayType}, Operand{44u, RES_ID}, Operand{&dim0}, Operand{&dim1}}};
    const Instruction tensorType = MakeTensorType(uintType, rankValue, shapeValue);

    EXPECT_NO_THROW(CheckTensorType(&tensorType, tosa::DataType::uint32_t, 2u, {3u, 4u}));
    EXPECT_THROW(CheckTensorType(&tensorType, tosa::DataType::uint32_t, 3u, {3u, 4u}), std::invalid_argument);

    const Instruction malformedTensorType = {
        spv::Op::OpTypeTensorARM,
        {Operand{45u, RES_ID}, Operand{&uintType}, Operand{7u}, Operand{&shapeValue}}};
    EXPECT_THROW(CheckTensorType(&malformedTensorType, tosa::DataType::uint32_t, 2u, {3u, 4u}), std::invalid_argument);
}
