//
// Copyright © 2025-2026 Arm Ltd and Contributors. All rights reserved.
// SPDX-License-Identifier: Apache-2.0
//

#include <TosaOperator.hpp>
#include <limits>
#include <map>
#include <set>
#include <string>

namespace tosaregen
{
using namespace tfsc;

bool operator<(const tosa::Tensor& lhs, const tosa::Tensor& rhs)
{
    if (lhs.GetDataType() != rhs.GetDataType())
    {
        return lhs.GetDataType() < rhs.GetDataType();
    }
    if (lhs.GetNumElements() != rhs.GetNumElements())
    {
        return lhs.GetNumElements() < rhs.GetNumElements();
    }
    if (lhs.GetTensorShape().size() != rhs.GetTensorShape().size())
    {
        return lhs.GetTensorShape().size() < rhs.GetTensorShape().size();
    }
    for (size_t idx = 0; idx < lhs.GetTensorShape().size(); ++idx)
    {
        if (lhs.GetTensorShape()[idx] != rhs.GetTensorShape()[idx])
        {
            return lhs.GetTensorShape()[idx] < rhs.GetTensorShape()[idx];
        }
    }
    return false;
}

bool operator<(const tosa::Attribute& lhs, const tosa::Attribute& rhs)
{
    if (lhs.GetTensor() != rhs.GetTensor())
    {
        return lhs.GetTensor() < rhs.GetTensor();
    }
    if (lhs.GetData().size() != rhs.GetData().size())
    {
        return lhs.GetData().size() < rhs.GetData().size();
    }
    for (size_t idx = 0; idx < lhs.GetData().size(); ++idx)
    {
        if (lhs.GetData()[idx] != rhs.GetData()[idx])
        {
            return lhs.GetData()[idx] < rhs.GetData()[idx];
        }
    }
    return false;
}

std::string GetTensorString(const tosa::Tensor& tensor)
{
    std::string result;
    result += "{DataType::" + GetDataTypeName(tensor.GetDataType()) + ", {";
    for (size_t dimIdx = 0; dimIdx < tensor.GetTensorShape().size(); ++dimIdx)
    {
        const auto dim = tensor.GetTensorShape()[dimIdx];
        result += std::to_string(dim);
        if (dimIdx < tensor.GetTensorShape().size() - 1)
        {
            result += ", ";
        }
    }
    result += "}}";
    return result;
}

std::string GetAttributeString(const tosa::Attribute& attribute)
{
    const auto& data = attribute.GetData();
    const tosa::Tensor tensor = attribute.GetTensor();
    const auto& shape = tensor.GetTensorShape();
    const std::string dtName = "DataType::" + GetDataTypeName(tensor.GetDataType());

    // Always emit the full {data, DataType, shape} form.
    // Use std::initializer_list<uint32_t>{...} to keep output stable across
    // tests and append the 'u' suffix only when needed to avoid signed overflows.
    std::string result = "{std::initializer_list<uint32_t>{";
    for (size_t i = 0; i < data.size(); ++i)
    {
        result += std::to_string(data[i]);
        if (data[i] > static_cast<uint32_t>(std::numeric_limits<int32_t>::max()))
        {
            result += "u";
        }
        if (i + 1 < data.size())
            result += ", ";
    }
    result += "}, " + dtName + ", {";
    for (size_t i = 0; i < shape.size(); ++i)
    {
        result += std::to_string(shape[i]);
        if (i + 1 < shape.size())
            result += ", ";
    }
    result += "}}";
    return result;
}

bool operator==(const TosaOperator& lhs, const TosaOperator& rhs)
{
    return lhs.op == rhs.op && lhs.inputs == rhs.inputs && lhs.outputs == rhs.outputs &&
           lhs.attributes == rhs.attributes;
}
bool operator!=(const TosaOperator& lhs, const TosaOperator& rhs) { return !(lhs == rhs); }

bool CompareTosaOperatorData(const TosaOperator& lhs, const TosaOperator& rhs)
{
    if (lhs.op != rhs.op)
    {
        return false;
    }
    if (lhs.inputs.size() != rhs.inputs.size() || lhs.outputs.size() != rhs.outputs.size() ||
        lhs.attributes.size() != rhs.attributes.size())
    {
        return false;
    }
    for (size_t idx = 0; idx < lhs.inputs.size(); ++idx)
    {
        const auto& lhsInput = lhs.inputs[idx];
        const auto& rhsInput = rhs.inputs[idx];
        if (lhsInput.GetAttribute() != rhsInput.GetAttribute() || lhsInput.type != rhsInput.type ||
            lhsInput.bindingId != rhsInput.bindingId)
        {
            return false;
        }
    }
    for (size_t idx = 0; idx < lhs.outputs.size(); ++idx)
    {
        if (lhs.outputs[idx].GetTensor() != rhs.outputs[idx].GetTensor())
        {
            return false;
        }
    }
    for (size_t idx = 0; idx < lhs.attributes.size(); ++idx)
    {
        if (lhs.attributes[idx] != rhs.attributes[idx])
        {
            return false;
        }
    }
    return true;
}

bool operator<(const TosaInput& lhs, const TosaInput& rhs)
{
    if (lhs.GetAttribute() != rhs.GetAttribute())
    {
        return lhs.GetAttribute() < rhs.GetAttribute();
    }
    if (lhs.type != rhs.type)
    {
        return lhs.type < rhs.type;
    }
    if (lhs.id != rhs.id)
    {
        return lhs.id < rhs.id;
    }
    if (lhs.idx != rhs.idx)
    {
        return lhs.idx < rhs.idx;
    }
    if (lhs.bindingId != rhs.bindingId)
    {
        return lhs.bindingId < rhs.bindingId;
    }
    return false;
}
bool operator<=(const TosaInput& lhs, const TosaInput& rhs) { return (lhs < rhs) || (lhs == rhs); }
bool operator>(const TosaInput& lhs, const TosaInput& rhs) { return !(lhs <= rhs); }
bool operator>=(const TosaInput& lhs, const TosaInput& rhs) { return (lhs > rhs) || (lhs == rhs); }
bool operator==(const TosaInput& lhs, const TosaInput& rhs) { return !(lhs < rhs) && !(rhs < lhs); }
bool operator!=(const TosaInput& lhs, const TosaInput& rhs) { return !(lhs == rhs); }

bool operator<(const TosaOutput& lhs, const TosaOutput& rhs)
{
    if (lhs.GetTensor() != rhs.GetTensor())
    {
        return lhs.GetTensor() < rhs.GetTensor();
    }
    if (lhs.id != rhs.id)
    {
        return lhs.id < rhs.id;
    }
    if (lhs.idx != rhs.idx)
    {
        return lhs.idx < rhs.idx;
    }
    return false;
}
bool operator<=(const TosaOutput& lhs, const TosaOutput& rhs) { return (lhs < rhs) || (lhs == rhs); }
bool operator>(const TosaOutput& lhs, const TosaOutput& rhs) { return !(lhs <= rhs); }
bool operator>=(const TosaOutput& lhs, const TosaOutput& rhs) { return (lhs > rhs) || (lhs == rhs); }
bool operator==(const TosaOutput& lhs, const TosaOutput& rhs) { return !(lhs < rhs) && !(rhs < lhs); }
bool operator!=(const TosaOutput& lhs, const TosaOutput& rhs) { return !(lhs == rhs); }

bool defaultOpComparator(const TosaOperator& lhs, const TosaOperator& rhs)
{
    // Checking if opcodes are different
    if (lhs.op != rhs.op)
    {
        return lhs.op < rhs.op;
    }
    // Checking if operand sizes are different
    if (lhs.inputs.size() != rhs.inputs.size())
    {
        return lhs.inputs.size() < rhs.inputs.size();
    }
    if (lhs.outputs.size() != rhs.outputs.size())
    {
        return lhs.outputs.size() < rhs.outputs.size();
    }
    if (lhs.attributes.size() != rhs.attributes.size())
    {
        return lhs.attributes.size() < rhs.attributes.size();
    }
    // Checking if operands are different
    for (size_t idx = 0; idx < lhs.inputs.size(); ++idx)
    {
        if (lhs.inputs[idx] != rhs.inputs[idx])
        {
            return lhs.inputs[idx] < rhs.inputs[idx];
        }
    }
    for (size_t idx = 0; idx < lhs.outputs.size(); ++idx)
    {
        if (lhs.outputs[idx] != rhs.outputs[idx])
        {
            return lhs.outputs[idx] < rhs.outputs[idx];
        }
    }
    for (size_t idx = 0; idx < lhs.attributes.size(); ++idx)
    {
        if (lhs.attributes[idx] != rhs.attributes[idx])
        {
            return lhs.attributes[idx] != rhs.attributes[idx];
        }
    }
    return false;
};

std::string OperatorToString(const TosaOperator& op)
{
    std::string opString = "const OperatorEnum op = OperatorEnum::" + GetOperatorName(op.op) + ";\n";
    opString += "const std::vector<Attribute> inputs {";
    for (size_t inputIdx = 0; inputIdx < op.inputs.size(); ++inputIdx)
    {
        const auto& input = op.inputs[inputIdx];
        opString += GetAttributeString(input.GetAttribute());
        if (inputIdx < op.inputs.size() - 1)
        {
            opString += ", ";
        }
    }
    opString += "};\nconst std::vector<Tensor> outputs {";
    for (size_t outputIdx = 0; outputIdx < op.outputs.size(); ++outputIdx)
    {
        const auto& output = op.outputs[outputIdx];
        opString += GetTensorString(output.GetTensor());
        if (outputIdx < op.outputs.size() - 1)
        {
            opString += ", ";
        }
    }
    opString += "};\nconst std::vector<Attribute> attributes {";
    for (size_t attributeIdx = 0; attributeIdx < op.attributes.size(); ++attributeIdx)
    {
        const auto& attribute = op.attributes[attributeIdx];
        opString += GetAttributeString(attribute);
        if (attributeIdx < op.attributes.size() - 1)
        {
            opString += ", ";
        }
    }
    opString += "};";
    return opString;
}

std::string OperatorToGraphDefinition(const TosaOperator& op,
                                      std::string graphVarName,
                                      std::string inputsName,
                                      std::string outputsName,
                                      std::string attributesName)
{
    std::string operatorLine =
        "const auto& graphRes = " + graphVarName + ".Add" + tosa::GetOperatorName(op.op) + "Operator(";

    std::string opString;
    if (op.op == tosa::OperatorEnum::Concat)
    {
        operatorLine += "{";
    }
    // Adding input tensors
    for (size_t inputIdx = 0; inputIdx < op.inputs.size(); ++inputIdx)
    {
        // Adding tensor to graph
        opString += "const auto& input" + std::to_string(inputIdx + 1) + " = " + graphVarName;
        // Using separate add function based on tensor type
        switch (op.inputs[inputIdx].type)
        {
            case TosaInputType::Dynamic: opString += ".AddInput("; break;
            case TosaInputType::GraphConstant: opString += ".AddGraphConstant("; break;
            case TosaInputType::TensorConstant: opString += ".AddTensorConstant("; break;
        }
        if (inputsName != "")
        {
            opString += inputsName + "[" + std::to_string(inputIdx) + "]";
            if (op.inputs[inputIdx].type != TosaInputType::TensorConstant)
            {
                opString += ".GetTensor()";
            }
        }
        else
        {
            if (op.inputs[inputIdx].type == TosaInputType::TensorConstant)
            {
                opString += "Attribute" + GetAttributeString(op.inputs[inputIdx].GetAttribute());
            }
            else
            {
                opString += "Tensor" + GetTensorString(op.inputs[inputIdx].GetTensor());
            }
        }
        if (op.inputs[inputIdx].type == TosaInputType::Dynamic)
        {
            opString += ", " + std::to_string(inputIdx);
        }
        opString += ");\n";
        // Adding tensor name to Add*Operator
        operatorLine += "input" + std::to_string(inputIdx + 1);
        if (op.op == tosa::OperatorEnum::Concat && inputIdx + 1 == op.inputs.size())
        {
            operatorLine += "}";
        }
        operatorLine += ", ";
    }
    if (op.inputs.size() > 0)
    {
        opString += "\n";
    }

    // Adding attributes
    for (size_t attributeIdx = 0; attributeIdx < op.attributes.size(); ++attributeIdx)
    {
        // Creating attribute variable
        opString += "const auto& attribute" + std::to_string(attributeIdx + 1) + " = ";
        if (attributesName != "")
        {
            opString += attributesName + "[" + std::to_string(attributeIdx) + "];\n";
        }
        else
        {
            opString += "Attribute" + GetAttributeString(op.attributes[attributeIdx]) + ";\n";
        }
        // Adding attribute name to Add*Operator
        operatorLine += "attribute" + std::to_string(attributeIdx + 1) + ", ";
    }
    if (op.attributes.size() > 0)
    {
        opString += "\n";
    }

    // Adding outputs to the graph
    for (size_t outputIdx = 0; outputIdx < op.outputs.size(); ++outputIdx)
    {
        // Creating output variable
        opString += "const auto& output" + std::to_string(outputIdx + 1) + " = ";
        if (outputsName != "")
        {
            opString += outputsName + "[" + std::to_string(outputIdx) + "];\n";
        }
        else
        {
            opString += "Tensor" + GetTensorString(op.outputs[outputIdx].GetTensor()) + ";\n";
        }
        // Adding output name to Add*Operator
        operatorLine += "output" + std::to_string(outputIdx + 1);
        if ((outputIdx + 1) != op.outputs.size())
        {
            operatorLine += ", ";
        }
    }
    opString += operatorLine + ");\n";

    // Binding output tensors to graph outputs
    if (op.outputs.size() > 1)
    {
        for (size_t idx = 0; idx < op.outputs.size(); ++idx)
        {
            opString +=
                graphVarName + ".AddOutput(graphRes[" + std::to_string(idx) + "], " + std::to_string(idx) + ");\n";
        }
    }
    else
    {
        opString += graphVarName + ".AddOutput(graphRes, 0);\n";
    }

    opString += graphVarName + ".FinalizeGraph();";
    return opString;
}

// Returns a lowercase version of s
static std::string ToLower(std::string s)
{
    for (auto& c : s)
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

// Per-operator input role names, in parameter order.
// Index into the vector by the input position (matches Add*Operator parameter list).
static const std::map<tosa::OperatorEnum, std::vector<std::string>>& GetInputRoleNames()
{
    using OE = tosa::OperatorEnum;
    static const std::map<OE, std::vector<std::string>> table = {
        {OE::Add, {"input1", "input2"}},
        {OE::Sub, {"input1", "input2"}},
        {OE::Mul, {"input1", "input2", "shift"}},
        {OE::Maximum, {"input1", "input2"}},
        {OE::Minimum, {"input1", "input2"}},
        {OE::Conv2d, {"input", "weight", "bias", "input_zp", "weight_zp"}},
        {OE::DepthwiseConv2d, {"input", "weight", "bias", "input_zp", "weight_zp"}},
        {OE::TransposeConv2d, {"input", "weight", "bias", "input_zp", "weight_zp"}},
        {OE::Matmul, {"input_a", "input_b", "input_zp_a", "input_zp_b"}},
        {OE::Rescale, {"input", "multiplier", "shift", "input_zp", "output_zp"}},
        {OE::Reshape, {"input", "shape"}},
        {OE::Transpose, {"input", "perms"}},
        {OE::Concat, {"inputs"}},
        {OE::Pad, {"input", "pad_const"}},
        {OE::Slice, {"input", "start", "size"}},
        {OE::Tile, {"input", "multiples"}},
        {OE::Reverse, {"input"}},
        {OE::Gather, {"values", "indices"}},
        {OE::Scatter, {"values_out", "indices", "input"}},
        {OE::Resize, {"input"}},
        {OE::Cast, {"input"}},
        {OE::Abs, {"input"}},
        {OE::Ceil, {"input"}},
        {OE::Floor, {"input"}},
        {OE::Negate, {"input"}},
        {OE::Rsqrt, {"input"}},
        {OE::Reciprocal, {"input"}},
        {OE::Exp, {"input"}},
        {OE::Log, {"input"}},
        {OE::Sin, {"input"}},
        {OE::Cos, {"input"}},
        {OE::Erf, {"input"}},
        {OE::Sigmoid, {"input"}},
        {OE::Tanh, {"input"}},
        {OE::BitwiseNot, {"input"}},
        {OE::Clz, {"input"}},
        {OE::LogicalNot, {"input"}},
        {OE::ArgMax, {"input"}},
        {OE::AvgPool2d, {"input"}},
        {OE::MaxPool2d, {"input"}},
        {OE::Clamp, {"input"}},
        {OE::Select, {"condition", "input1", "input2"}},
        {OE::Equal, {"input1", "input2"}},
        {OE::Greater, {"input1", "input2"}},
        {OE::GreaterEqual, {"input1", "input2"}},
        {OE::ReduceAll, {"input"}},
        {OE::ReduceAny, {"input"}},
        {OE::ReduceMax, {"input"}},
        {OE::ReduceMin, {"input"}},
        {OE::ReduceProduct, {"input"}},
        {OE::ReduceSum, {"input"}},
        {OE::Table, {"input", "table"}},
        {OE::ArithmeticRightShift, {"input1", "input2"}},
        {OE::BitwiseAnd, {"input1", "input2"}},
        {OE::BitwiseOr, {"input1", "input2"}},
        {OE::BitwiseXor, {"input1", "input2"}},
        {OE::IntDiv, {"input1", "input2"}},
        {OE::LogicalAnd, {"input1", "input2"}},
        {OE::LogicalLeftShift, {"input1", "input2"}},
        {OE::LogicalRightShift, {"input1", "input2"}},
        {OE::LogicalOr, {"input1", "input2"}},
        {OE::LogicalXor, {"input1", "input2"}},
        {OE::Pow, {"input1", "input2"}},
        {OE::Fft2d, {"input_real", "input_imag"}},
        {OE::Rfft2d, {"input"}},
    };
    return table;
}

// Per-operator attribute role names, in parameter order.
static const std::map<tosa::OperatorEnum, std::vector<std::string>>& GetAttrRoleNames()
{
    using OE = tosa::OperatorEnum;
    static const std::map<OE, std::vector<std::string>> table = {
        {OE::Conv2d, {"pad", "stride", "dilation", "acc_type", "local_bound"}},
        {OE::DepthwiseConv2d, {"pad", "stride", "dilation", "acc_type", "local_bound"}},
        {OE::TransposeConv2d, {"out_pad", "stride", "acc_type", "local_bound"}},
        {OE::AvgPool2d, {"kernel", "stride", "pad", "acc_type", "local_bound"}},
        {OE::MaxPool2d, {"kernel", "stride", "pad", "local_bound"}},
        {OE::Rescale, {"scale32", "rounding_mode", "per_channel", "input_unsigned", "output_unsigned"}},
        {OE::Resize, {"scale", "offset", "border", "mode"}},
        {OE::Transpose, {"perms"}},
        {OE::Concat, {"axis"}},
        {OE::Pad, {"pad_const"}},
        {OE::Slice, {"start", "size"}},
        {OE::Tile, {"multiples"}},
        {OE::Reverse, {"axis"}},
        {OE::Clamp, {"min_int", "max_int", "min_fp", "max_fp"}},
        {OE::ArgMax, {"axis"}},
        {OE::ReduceAll, {"axis"}},
        {OE::ReduceAny, {"axis"}},
        {OE::ReduceMax, {"axis"}},
        {OE::ReduceMin, {"axis"}},
        {OE::ReduceProduct, {"axis"}},
        {OE::ReduceSum, {"axis"}},
        {OE::ArithmeticRightShift, {"round"}},
        {OE::Matmul, {"acc_type", "local_bound"}},
        {OE::Fft2d, {"inverse", "local_bound"}},
        {OE::Rfft2d, {"local_bound"}},
        {OE::Mul, {"shift"}},
        {OE::Table, {"mode"}},
        {OE::Select, {""}},
    };
    return table;
}

// Return a role-based name for an input at position idx in op.
// Falls back to "input_<idx>" if not found.
static std::string GetInputRoleName(tosa::OperatorEnum op, size_t idx)
{
    const auto& table = GetInputRoleNames();
    auto it = table.find(op);
    if (it != table.end() && idx < it->second.size())
        return it->second[idx];
    return "input_" + std::to_string(idx);
}

// Return a role-based name for an attribute at position idx in op.
static std::string GetAttrRoleName(tosa::OperatorEnum op, size_t idx)
{
    const auto& table = GetAttrRoleNames();
    auto it = table.find(op);
    if (it != table.end() && idx < it->second.size())
        return it->second[idx];
    return "attr_" + std::to_string(idx);
}

std::string GraphToString(const std::vector<TosaOperator>& ops,
                          const std::vector<uint32_t>& graphOutputResIds,
                          const std::string& graphVarName)
{
    std::string code;

    // ---- Build helper maps ------------------------------------------------
    // ResIds for which a variable has already been emitted
    std::set<uint32_t> emittedIds;

    // Collect all op output ResIds (chained tensors are not graph inputs)
    std::set<uint32_t> opOutputIds;
    for (const auto& op : ops)
        for (const auto& output : op.outputs)
            opOutputIds.insert(output.id);

    // Map from ResId -> variable name (populated as we emit declarations)
    std::map<uint32_t, std::string> varNames;

    // ---- Pre-pass: graph inputs in binding order --------------------------
    // True graph inputs: Dynamic inputs whose ResId is NOT produced by any op.
    // Name them using the role they play in the first op that consumes them.
    std::map<uint32_t, TosaInput> graphInputsByBinding; // bindingId -> input
    for (const auto& op : ops)
        for (const auto& input : op.inputs)
            if (input.type == TosaInputType::Dynamic && opOutputIds.find(input.id) == opOutputIds.end() &&
                graphInputsByBinding.find(input.bindingId) == graphInputsByBinding.end())
                graphInputsByBinding.emplace(input.bindingId, input);

    // Determine a nice variable name for each graph input using the role it
    // plays in the *first* op that consumes it.
    // We need to find for each graph input ResId: which op and which input slot.
    std::map<uint32_t, std::string> graphInputVarName; // ResId -> name
    for (const auto& kv : graphInputsByBinding)
    {
        const uint32_t resId = kv.second.id;
        // Find the first op + slot that uses this ResId
        std::string roleName = "input_" + std::to_string(kv.first); // fallback
        for (const auto& op : ops)
        {
            for (size_t slotIdx = 0; slotIdx < op.inputs.size(); ++slotIdx)
            {
                if (op.inputs[slotIdx].id == resId)
                {
                    roleName = GetInputRoleName(op.op, slotIdx);
                    goto foundRole;
                }
            }
        }
    foundRole:
        // If multiple graph inputs share the same role name, disambiguate with binding id
        bool duplicate = false;
        for (const auto& existing : graphInputVarName)
            if (existing.second == roleName)
            {
                duplicate = true;
                break;
            }
        if (duplicate)
            roleName = roleName + "_" + std::to_string(kv.first);
        graphInputVarName[resId] = roleName;
    }

    for (const auto& kv : graphInputsByBinding)
    {
        const auto& input = kv.second;
        const std::string& name = graphInputVarName[input.id];
        code += "    const auto& " + name + " = " + graphVarName + ".AddInput(" + GetTensorString(input.GetTensor()) +
                ", " + std::to_string(input.bindingId) + ");\n";
        emittedIds.insert(input.id);
        varNames[input.id] = name;
    }
    if (!graphInputsByBinding.empty())
        code += "\n";

    // ---- Main pass: ops in order ------------------------------------------
    // Count how many times each op type has appeared (for unique naming)
    std::map<tosa::OperatorEnum, int> opCount;

    for (const auto& op : ops)
    {
        const std::string opTypeName = tosa::GetOperatorName(op.op);
        const std::string opTypeLC = ToLower(opTypeName);
        const int opIdx = opCount[op.op]++;

        // Unique prefix for this op's variables: "depthwiseconv2d_0", "rescale_1", etc.
        const std::string opPrefix = opTypeLC + (opIdx > 0 ? "_" + std::to_string(opIdx) : "");

        // Emit declarations for non-Dynamic inputs not yet seen
        std::vector<std::string> inputArgs;
        for (size_t slotIdx = 0; slotIdx < op.inputs.size(); ++slotIdx)
        {
            const auto& input = op.inputs[slotIdx];

            if (varNames.count(input.id))
            {
                // Already declared (graph input or earlier op output)
                inputArgs.push_back(varNames[input.id]);
                continue;
            }

            const std::string roleName = GetInputRoleName(op.op, slotIdx);
            const std::string varName = opPrefix + "_" + roleName;

            switch (input.type)
            {
                case TosaInputType::Dynamic:
                    // Chained op output — should already be in varNames, but just in case
                    inputArgs.push_back("tensor_" + std::to_string(input.id));
                    break;

                case TosaInputType::TensorConstant:
                    if (emittedIds.find(input.id) == emittedIds.end())
                    {
                        code += "    const auto& " + varName + " = " + graphVarName + ".AddTensorConstant(Attribute" +
                                GetAttributeString(input.GetAttribute()) + ");\n";
                        emittedIds.insert(input.id);
                        varNames[input.id] = varName;
                    }
                    inputArgs.push_back(varNames[input.id]);
                    break;

                case TosaInputType::GraphConstant:
                    if (emittedIds.find(input.id) == emittedIds.end())
                    {
                        code += "    const auto& " + varName + " = " + graphVarName + ".AddGraphConstant(" +
                                GetTensorString(input.GetTensor()) + ");\n";
                        emittedIds.insert(input.id);
                        varNames[input.id] = varName;
                    }
                    inputArgs.push_back(varNames[input.id]);
                    break;
            }
        }

        // Determine output variable name(s)
        // Single-output: just opTypeLC (+ disambiguator if needed)
        // Multi-output: opTypeLC_0, opTypeLC_1, ...
        std::vector<std::string> outVarNames;
        if (op.outputs.size() == 1)
        {
            std::string outName = opPrefix;
            // Avoid collision with a graph input that happens to have the same name
            bool collision = false;
            for (const auto& kv : varNames)
                if (kv.second == outName)
                {
                    collision = true;
                    break;
                }
            if (collision)
                outName = opPrefix + "_out";
            outVarNames.push_back(outName);
        }
        else
        {
            for (size_t oIdx = 0; oIdx < op.outputs.size(); ++oIdx)
                outVarNames.push_back(opPrefix + "_" + std::to_string(oIdx));
        }

        // Declare named attribute variables, then build the call referencing them
        std::vector<std::string> attrArgs;
        for (size_t aIdx = 0; aIdx < op.attributes.size(); ++aIdx)
        {
            const std::string attrRoleName = GetAttrRoleName(op.op, aIdx);
            const std::string attrVarName = opPrefix + "_" + attrRoleName;
            code += "    const auto& " + attrVarName + " = Attribute" + GetAttributeString(op.attributes[aIdx]) + ";\n";
            attrArgs.push_back(attrVarName);
        }

        // Comment + Add*Operator call
        std::string callLine = "    // " + opTypeName + "\n";

        if (op.outputs.size() > 1)
        {
            // Multi-output: emit output Tensor descriptors first then the call
            std::vector<std::string> outDescArgs;
            for (size_t oIdx = 0; oIdx < op.outputs.size(); ++oIdx)
            {
                const std::string descVar = outVarNames[oIdx] + "_desc";
                callLine +=
                    "    const Tensor " + descVar + " = Tensor" + GetTensorString(op.outputs[oIdx].GetTensor()) + ";\n";
                outDescArgs.push_back(descVar);
            }

            callLine += "    const auto& [";
            for (size_t oIdx = 0; oIdx < outVarNames.size(); ++oIdx)
            {
                callLine += outVarNames[oIdx];
                if (oIdx + 1 < outVarNames.size())
                    callLine += ", ";
            }
            callLine += "] = " + graphVarName + ".Add" + opTypeName + "Operator(";
            if (op.op == tosa::OperatorEnum::Concat)
                callLine += "{";
            for (size_t i = 0; i < inputArgs.size(); ++i)
            {
                callLine += inputArgs[i];
                if (op.op == tosa::OperatorEnum::Concat && i + 1 == inputArgs.size())
                    callLine += "}";
                callLine += ", ";
            }
            for (const auto& a : attrArgs)
                callLine += a + ", ";
            for (size_t oIdx = 0; oIdx < outDescArgs.size(); ++oIdx)
            {
                callLine += outDescArgs[oIdx];
                if (oIdx + 1 < outDescArgs.size())
                    callLine += ", ";
            }
            callLine += ");\n";
        }
        else
        {
            // Single output
            const std::string outputTensorArg = "Tensor" + GetTensorString(op.outputs[0].GetTensor());

            callLine += "    const auto& " + outVarNames[0] + " = " + graphVarName + ".Add" + opTypeName + "Operator(";
            if (op.op == tosa::OperatorEnum::Concat)
                callLine += "{";
            for (size_t i = 0; i < inputArgs.size(); ++i)
            {
                callLine += inputArgs[i];
                if (op.op == tosa::OperatorEnum::Concat && i + 1 == inputArgs.size())
                    callLine += "}";
                callLine += ", ";
            }
            for (const auto& a : attrArgs)
                callLine += a + ", ";
            callLine += outputTensorArg + ");\n";
        }
        code += callLine;

        // Register output variable names
        for (size_t oIdx = 0; oIdx < op.outputs.size(); ++oIdx)
        {
            emittedIds.insert(op.outputs[oIdx].id);
            varNames[op.outputs[oIdx].id] = outVarNames[oIdx];
        }
    }

    // Emit graph outputs
    code += "\n";
    for (size_t slot = 0; slot < graphOutputResIds.size(); ++slot)
    {
        const uint32_t resId = graphOutputResIds[slot];
        const std::string outVar = varNames.count(resId) ? varNames[resId] : "tensor_" + std::to_string(resId);
        code += "    " + graphVarName + ".AddOutput(" + outVar + ", " + std::to_string(slot) + ");\n";
    }
    code += "    " + graphVarName + ".FinalizeGraph();\n";
    return code;
}

} // namespace tosaregen
