//
// Copyright © 2023-2026 Arm Ltd and Contributors. All rights reserved.
// SPDX-License-Identifier: Apache-2.0
//

#pragma once

#include "OperatorEnum.hpp"
#include "Tensor.hpp"

#include <spirv/Module.hpp>

#include <memory>
#include <string>

namespace tfsc::tosa
{

/// TOSA graph builder that creates and connects TOSA inputs, outputs, constants and operators.
/// After FinalizeGraph() is called, the Graph may be safely destructed.
class Graph
{
    public:
    /// Graph constructor
    /// @param module Shared pointer to the SPIR-V module the graph will be added to.
    /// @param name Optional name for the graph. Defaults to an empty string.
    explicit Graph(std::shared_ptr<spirv::Module> module, std::string name = std::string());

    /// Add an input to the graph, specifying the binding id (Descriptor Set will be 0)
    /// @param[in] input Tensor describing the input
    /// @param[in] bindingId binding id
    /// @return ResId of input
    /// Most state in tosa_for_spirv_codegen is represented as SPIRV instructions and operands
    /// ResIds are pointers to the SPIRV instructions representing inputs, outputs, operators and constants
    ResId AddInput(const Tensor& input, unsigned int bindingId);

    /// Add an output to the graph, specifying its Descriptor Set Binding (Descriptor Set will be 0)
    /// @param[in] outputTensor ResId returned from an AddXXXOperator call which is the operators output
    /// @param[in] bindingId unsigned int representing the Descriptor Set Binding
    void AddOutput(ResId outputTensor, unsigned int bindingId);

    /// Add a tensor to the graph describing constant data, external to the spirv binary
    /// Used for large constants, > 16 elements
    /// @param[in] tensor describing the constant.
    /// @return A ResId of the GraphConstant
    ResId AddGraphConstant(const Tensor& tensor);

    // Depreciated AddGraphConstant
    ResId AddExternalGraphConstant(const Tensor& tensor);

    /// Add a small constant to the graph
    /// Used for constants <= 16 elements
    /// @param[in] attribute describing the constant.
    /// @return A ResId of the GraphConstant
    ResId AddTensorConstant(const Attribute& attribute);

    /// General function to add an operator,
    /// All subsequent AddOperator functions are specialized wrappers of this function.
    /// @param[in] operatorType The operator type enum.
    /// @param[in] inputs       ResIds representing the operator's input values.
    /// @param[in] outputs      Output tensors produced by the operator.
    /// @param[in] attributes   Optional attributes specific to the operator.
    /// @return             The ResIds corresponding to the output values of the operator.
    std::vector<ResId> AddOperator(OperatorEnum operatorType,
                                   const std::vector<ResId>& inputs,
                                   const std::vector<Tensor>& outputs,
                                   const std::vector<Attribute>& attributes = {}) const;

    /// Get Graph name
    /// @return name of Graph
    const std::string& GetName() const { return m_Name; }

    /// Once all Operators and IO are set, this function creates the spirv instructions describing the graph
    /// After being called no more changes may be made to this graph.
    void FinalizeGraph();

    // Generated Add*Operator convenience wrappers are available by default.
    // Define TFSC_DISABLE_GRAPH_OPERATOR_HELPERS consistently across a build
    // to expose only the enum-based AddOperator API.
#ifndef TFSC_DISABLE_GRAPH_OPERATOR_HELPERS
#include "GraphOperatorHelpers.hpp"
#endif
    private:
    std::string m_Name;
    std::shared_ptr<spirv::Module> m_Module;
    bool m_Finalized = false;

    // Instructions built up over the lifetime of the graph, then inserted at lifetime end
    std::vector<const spirv::Instruction*> m_Inputs;
    std::vector<const spirv::Instruction*> m_Outputs;

    uint32_t m_GraphConstantId = 0;
};

} // namespace tfsc::tosa
