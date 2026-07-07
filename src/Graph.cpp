//
// Copyright © 2023-2026 Arm Ltd and Contributors. All rights reserved.
// SPDX-License-Identifier: Apache-2.0
//

#include <Graph.hpp>
#include <InstructionPlacement.hpp>
#include <OperatorDefinitions.hpp>
#include <TosaForSpirvCodegen.hpp>
#include <spirv/SPIRVDefinitions.hpp>

#include <algorithm>
#include <string>

namespace tfsc::tosa
{

using namespace spirv;
using namespace spv;
using namespace tfsc::spirv;

static void AddCapability(Module& module, Capability capability);
static void AddExtension(Module& module, const char* extension);

Graph::Graph(std::shared_ptr<Module> module, std::string name)
    : m_Name(std::move(name))
    , m_Module(std::move(module))
{
    AddCapability(*m_Module, Capability::CapabilityGraphARM);
    AddExtension(*m_Module, "SPV_ARM_graph");
}

ResId Graph::AddInput(const Tensor& input, const unsigned int bindingId)
{
    if (m_Finalized)
    {
        return m_Module->EmplaceError(static_cast<uint8_t>(TFSCError::InternalError),
                                      "AddInput: graph already finalized");
    }

    const auto inputId = CreateConstant(static_cast<uint32_t>(m_Inputs.size()), DataType::uint32_t, *m_Module);

    auto tensor = CreateTensor(input, *m_Module);
    auto uniformConstantPtr = m_Module->EmplaceInstruction(
        Op::OpTypePointer, RESID, Operand{static_cast<uint32_t>(StorageClass::StorageClassUniformConstant)}, tensor);

    const auto opVariable =
        m_Module->EmplaceInstructionNonUnique(Op::OpVariable,
                                              uniformConstantPtr,
                                              RESID,
                                              Operand{static_cast<uint32_t>(
                                                  StorageClass::StorageClassUniformConstant)});

    m_Module->EmplaceInstruction(Op::OpDecorate,
                                  opVariable,
                                  Operand{static_cast<uint32_t>(Decoration::DecorationDescriptorSet)},
                                  Operand{0u});

    m_Module->EmplaceInstruction(Op::OpDecorate,
                                  opVariable,
                                  Operand{static_cast<uint32_t>(Decoration::DecorationBinding)},
                                  Operand{bindingId});

    m_Inputs.emplace_back(opVariable.m_InstructionPtr);
    return m_Module->EmplaceInstruction(Op::OpGraphInputARM, tensor, RESID, inputId).m_InstructionPtr;
}

void Graph::AddOutput(const ResId outputTensor, const unsigned int bindingId)
{
    if (m_Finalized)
    {
        m_Module->EmplaceError(static_cast<uint8_t>(TFSCError::InternalError), "AddOutput: graph already finalized");
        return;
    }
    if (outputTensor == nullptr)
    {
        m_Module->EmplaceError(static_cast<uint8_t>(TFSCError::InvalidTensor), "AddOutput: outputTensor is null");
        return;
    }
    if (IsError(outputTensor))
    {
        // Error already recorded in the module — nothing more to do.
        return;
    }

    const auto tensor = outputTensor->m_Operands[0];
    const auto outputIdOperand = CreateConstant(static_cast<uint32_t>(m_Outputs.size()), DataType::int32_t, *m_Module);

    m_Module->EmplaceInstruction(Op::OpGraphSetOutputARM, Operand{outputTensor}, outputIdOperand);

    auto uniformConstantPtr = m_Module->EmplaceInstruction(
        Op::OpTypePointer, RESID, Operand{static_cast<uint32_t>(StorageClass::StorageClassUniformConstant)}, tensor);

    const auto opVariable =
        m_Module->EmplaceInstructionNonUnique(Op::OpVariable,
                                              uniformConstantPtr,
                                              RESID,
                                              Operand{static_cast<uint32_t>(
                                                  StorageClass::StorageClassUniformConstant)});

    m_Module->EmplaceInstruction(Op::OpDecorate,
                                  opVariable,
                                  Operand{static_cast<uint32_t>(Decoration::DecorationDescriptorSet)},
                                  Operand{0u});

    m_Module->EmplaceInstruction(Op::OpDecorate,
                                  opVariable,
                                  Operand{static_cast<uint32_t>(Decoration::DecorationBinding)},
                                  Operand{bindingId});

    m_Outputs.emplace_back(opVariable.m_InstructionPtr);
}

ResId Graph::AddGraphConstant(const Tensor& tensor)
{
    if (m_Finalized)
    {
        return m_Module->EmplaceError(static_cast<uint8_t>(TFSCError::InternalError),
                                      "AddGraphConstant: graph already finalized");
    }

    const auto tensorOperand = CreateTensor(tensor, *m_Module);
    return m_Module->EmplaceInstruction(Op::OpGraphConstantARM, tensorOperand, RESID, Operand{m_GraphConstantId++})
        .m_InstructionPtr;
}

ResId Graph::AddExternalGraphConstant(const Tensor& tensor)
{
    if (m_Finalized)
    {
        return m_Module->EmplaceError(static_cast<uint8_t>(TFSCError::InternalError),
                                      "AddExternalGraphConstant: graph already finalized");
    }

    const auto tensorOperand = CreateTensor(tensor, *m_Module);
    return m_Module->EmplaceInstruction(Op::OpGraphConstantARM, tensorOperand, RESID, Operand{m_GraphConstantId++})
        .m_InstructionPtr;
}

ResId Graph::AddTensorConstant(const Attribute& attribute)
{
    if (m_Finalized)
    {
        return m_Module->EmplaceError(static_cast<uint8_t>(TFSCError::InternalError),
                                      "AddTensorConstant: graph already finalized");
    }

    return CreateAttribute(attribute, *m_Module).m_InstructionPtr;
}

// Forward declaration of the static helper function ChainConcat.
static Operand ChainConcat(Module& spirvModule,
                           const std::vector<Operand>& operands,
                           const std::vector<unsigned int>& oShape,
                           const uint16_t& maxOperands);

static bool HasInstructionOfType(const Module& module, const Op opCode)
{
    const auto range = module.GetInstructionsOfType(opCode);
    return range.first != range.second;
}

static bool HasCapability(const Module& module, const Capability capability)
{
    const auto range = module.GetInstructionsOfType(Op::OpCapability);
    for (auto it = range.first; it != range.second; ++it)
    {
        if (!it->m_Operands.empty() && it->m_Operands[0].m_LiteralWord == static_cast<uint32_t>(capability))
        {
            return true;
        }
    }
    return false;
}

static void AddCapability(Module& module, const Capability capability)
{
    if (HasCapability(module, capability))
    {
        return;
    }
    module.EmplaceInstruction(Op::OpCapability, Operand{static_cast<uint32_t>(capability)});
}

static bool HasExtension(const Module& module, const char* extension)
{
    const auto range = module.GetInstructionsOfType(Op::OpExtension);
    for (auto it = range.first; it != range.second; ++it)
    {
        if (!it->m_Operands.empty() && it->m_Operands[0].m_Type == spirv::LITERAL_STRING &&
            *it->m_Operands[0].m_LiteralStr == extension)
        {
            return true;
        }
    }
    return false;
}

static void AddExtension(Module& module, const char* extension)
{
    if (HasExtension(module, extension))
    {
        return;
    }
    module.EmplaceInstruction(Op::OpExtension, Operand{extension});
}

static void AddAutoDetectedCapabilities(Module& module)
{
    if (HasInstructionOfType(module, Op::OpTypeTensorARM))
    {
        AddCapability(module, Capability::CapabilityTensorsARM);
        AddExtension(module, "SPV_ARM_tensors");
    }

    if (HasInstructionOfType(module, Op::OpConstantCompositeReplicateEXT))
    {
        AddCapability(module, Capability::CapabilityReplicatedCompositesEXT);
        AddExtension(module, "SPV_EXT_replicated_composites");
    }

    const auto intTypes = module.GetInstructionsOfType(Op::OpTypeInt);
    for (auto it = intTypes.first; it != intTypes.second; ++it)
    {
        if (it->m_Operands.size() < 2)
        {
            continue;
        }

        switch (it->m_Operands[1].m_LiteralWord)
        {
            case 8u: AddCapability(module, Capability::CapabilityInt8); break;
            case 16u: AddCapability(module, Capability::CapabilityInt16); break;
            case 64u: AddCapability(module, Capability::CapabilityInt64); break;
            default: break;
        }
    }

    const auto floatTypes = module.GetInstructionsOfType(Op::OpTypeFloat);
    for (auto it = floatTypes.first; it != floatTypes.second; ++it)
    {
        if (it->m_Operands.size() < 2 || it->m_Operands[1].m_LiteralWord != 16u)
        {
            continue;
        }

        if (it->m_Operands.size() > 2 &&
            it->m_Operands[2].m_LiteralWord == static_cast<uint32_t>(FPEncoding::FPEncodingBFloat16KHR))
        {
            AddCapability(module, Capability::CapabilityBFloat16TypeKHR);
            AddExtension(module, "SPV_KHR_bfloat16");
            continue;
        }

        AddCapability(module, Capability::CapabilityFloat16);
    }
}

std::vector<ResId> Graph::AddOperator(const OperatorEnum operatorType,
                                      const std::vector<ResId>& inputs,
                                      const std::vector<Tensor>& outputs,
                                      const std::vector<Attribute>& attributes) const
{
    if (m_Finalized)
    {
        return {m_Module->EmplaceError(static_cast<uint8_t>(TFSCError::InternalError),
                                       "AddOperator: graph already finalized")};
    }

    // --- Propagate incoming errors ---
    for (const auto& input : inputs)
    {
        if (input == nullptr)
        {
            return {m_Module->EmplaceError(static_cast<uint8_t>(TFSCError::InvalidTensor),
                                           "AddOperator: null input ResId")};
        }
        if (IsError(input))
        {
            // Propagate: the caller already has an error; don't build more instructions.
            return {input};
        }
    }

    // --- Validate output count ---
    if (outputs.empty() || outputs.size() > 2)
    {
        return {m_Module->EmplaceError(static_cast<uint8_t>(TFSCError::InvalidTensor),
                                       "AddOperator: expected 1 or 2 outputs, got " + std::to_string(outputs.size()))};
    }

    // --- Validate counts against the operator schema ---
    const auto definition = GetOperatorDefinition(operatorType);
    if (definition.m_InputSize != 0 && inputs.size() < definition.m_InputSize)
    {
        return {m_Module->EmplaceError(static_cast<uint8_t>(TFSCError::InvalidTensor),
                                       "AddOperator: expected at least " + std::to_string(definition.m_InputSize) +
                                           " inputs, got " + std::to_string(inputs.size()))};
    }
    if (definition.m_AttributeSize != attributes.size())
    {
        return {m_Module->EmplaceError(static_cast<uint8_t>(TFSCError::MissingAttribute),
                                       "AddOperator: expected " + std::to_string(definition.m_AttributeSize) +
                                           " attributes, got " + std::to_string(attributes.size()))};
    }

    std::vector<Operand> operands;
    operands.reserve(inputs.size() + outputs.size() + attributes.size() + 3);

    std::vector<Operand> postOperands;
    Operand output0TensorTypeOp;
    Operand output1TensorTypeOp;

    if (outputs.size() == 2)
    {
        output0TensorTypeOp = CreateTensor(outputs[0], *m_Module);
        output1TensorTypeOp = CreateTensor(outputs[1], *m_Module);

        const auto outputTypeStructOp =
            m_Module->EmplaceInstruction(Op::OpTypeStruct, RESID, output0TensorTypeOp, output1TensorTypeOp);
        operands.push_back(outputTypeStructOp);
    }
    else
    {
        operands.emplace_back(CreateTensor(outputs[0], *m_Module));
    }

    operands.emplace_back(RESID);

    const std::string versionStr = "TOSA.001000.1";
    const auto tosaVersion = m_Module->EmplaceInstruction(Op::OpExtInstImport, RESID, Operand{versionStr});
    operands.push_back(tosaVersion);
    const Operand operatorOperand(GetTOSAInstructions(operatorType));
    operands.push_back(operatorOperand);

    auto expectedIt = GetOperatorDefinition(operatorType).m_AttributeDefinitions;
    for (const auto& attribute : attributes)
    {
        if (expectedIt->m_Metadata == Metadata::Shape)
        {
            postOperands.push_back(CreateAttribute(attribute, *m_Module));
            expectedIt++;
            continue;
        }

        if (expectedIt->m_Category == Category::Scalar || expectedIt->m_Category == Category::Enum)
        {
            const auto dataType = attribute.GetTensor().GetDataType();
            if (dataType == DataType::int48_t)
            {
                operands.push_back(CreateConstantDouble(attribute.GetData()[0], attribute.GetData()[0], *m_Module));
            }
            else
            {
                operands.push_back(CreateConstant(attribute.GetData()[0], dataType, *m_Module));
            }
        }
        else
        {
            operands.push_back(CreateAttribute(attribute, *m_Module));
        }
        expectedIt++;
    }

    for (const auto& input : inputs)
    {
        operands.emplace_back(input);
    }

    operands.insert(std::end(operands), std::begin(postOperands), std::end(postOperands));

    Operand operatorResId;
    constexpr uint16_t maxSpirvOperands = 250;
    if (operatorType == OperatorEnum::Concat && operands.size() > maxSpirvOperands)
    {
        operatorResId = ChainConcat(*m_Module, operands, outputs[0].GetTensorShape(), maxSpirvOperands);
    }
    else
    {
        operatorResId = m_Module->EmplaceInstruction(Op::OpExtInst, std::move(operands));
    }

    if (outputs.size() == 2)
    {
        auto output0CompositeExtractInst0 = m_Module->EmplaceInstruction(Op::OpCompositeExtract,
                                                                          output0TensorTypeOp,
                                                                          RESID,
                                                                          operatorResId,
                                                                          Operand{0u});

        auto output0CompositeExtractInst1 = m_Module->EmplaceInstruction(Op::OpCompositeExtract,
                                                                          output1TensorTypeOp,
                                                                          RESID,
                                                                          operatorResId,
                                                                          Operand{1u});

        return {output0CompositeExtractInst0.m_InstructionPtr, output0CompositeExtractInst1.m_InstructionPtr};
    }

    return {operatorResId.m_InstructionPtr};
}

void Graph::FinalizeGraph()
{
    if (m_Finalized)
    {
        return; // Already finalized — nothing to do.
    }

    const auto IOSize = m_Inputs.size() + m_Outputs.size();

    std::vector<Operand> graphTypeOperands(2 + IOSize);
    std::vector<Operand> entryPointOperands(2 + IOSize);

    auto entryPointOperandsIOBegin = entryPointOperands.begin() + 2;
    auto graphTypeOperandsIOBegin = graphTypeOperands.begin() + 2;

    for (const auto& input : m_Inputs)
    {
        *entryPointOperandsIOBegin++ = Operand{input};
        const auto tensor = input->m_Operands[0].m_InstructionPtr->m_Operands[2];
        *graphTypeOperandsIOBegin++ = tensor;
    }
    for (const auto& output : m_Outputs)
    {
        *entryPointOperandsIOBegin++ = Operand{output};
        const auto tensor = output->m_Operands[0].m_InstructionPtr->m_Operands[2];
        *graphTypeOperandsIOBegin++ = tensor;
    }

    graphTypeOperands[0] = RESID;
    graphTypeOperands[1] = Operand{static_cast<uint32_t>(m_Inputs.size())};
    auto graphTypeInstruction = m_Module->EmplaceInstruction(Op::OpTypeGraphARM, std::move(graphTypeOperands));
    const auto graphArm = m_Module->EmplaceInstruction(Op::OpGraphARM, graphTypeInstruction, RESID);

    entryPointOperands[0] = graphArm;
    entryPointOperands[1] = Operand{m_Name};

    m_Module->EmplaceInstruction(Op::OpGraphEntryPointARM, std::move(entryPointOperands));
    m_Module->EmplaceInstruction(Op::OpGraphEndARM);
    AddAutoDetectedCapabilities(*m_Module);
    // Graph is complete — no more instructions should be added.
    m_Finalized = true;
}

/// Function made to handle Concats with > 255 Operands which is the limit.
static Operand ChainConcat(Module& spirvModule,
                           const std::vector<Operand>& operands,
                           const std::vector<unsigned int>& oShape,
                           const uint16_t& maxOperands)
{
    std::vector<unsigned int> shape = oShape;

    const Operand& version = operands[2];
    const Operand& opEnum = operands[3];
    const Operand& concatAxis = operands[4];

    // Store final output shape
    uint16_t outputAxisShape = static_cast<uint16_t>(shape.back());

    std::vector<Operand> concatInputs(operands.begin() + 4, operands.end());
    auto it = concatInputs.begin();
    auto end = concatInputs.end();

    shape.back() = maxOperands;
    Operand previousConcat;
    uint16_t isFirst = 1;

    // Following chunks so we can chain Concats together.
    for (int16_t i = -1; i < (outputAxisShape / maxOperands); ++i)
    {
        // First iteration needs a size of 2 more for the previous concat + concatAxis
        // If this is the first iteration value will be 251 otherwise 249.
        unsigned int allowed = static_cast<unsigned int>(maxOperands - 1) + static_cast<unsigned int>(isFirst) * 2u;
        unsigned int count = std::min(allowed, static_cast<unsigned int>(end - it));

        shape.back() += count * (1 - isFirst);
        Tensor chunkTensor = Tensor(DataType::uint8_t, shape);
        Operand chunkType = CreateTensor(chunkTensor, spirvModule);

        // If not first iteration then concat the axis + previous concat
        std::vector<Operand> chunk;
        chunk.reserve(count + 6U);
        chunk.push_back(chunkType);
        chunk.emplace_back(0U, RES_ID);
        chunk.push_back(version);
        chunk.push_back(opEnum);
        chunk.emplace_back(isFirst ? Operand{} : concatAxis);
        chunk.emplace_back(isFirst ? Operand{} : previousConcat);

        chunk.insert(chunk.end(), it, it + count);
        it += count;

        previousConcat = spirvModule.EmplaceInstruction(Op::OpExtInst, std::move(chunk));
        isFirst = 0;
    }
    return previousConcat;
}

} // namespace tfsc::tosa
