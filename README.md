# tosa_for_spirv_codegen

## Introduction

The tosa_for_spirv_codegen project provides a lightweight set of APIs and tools for generating valid
SPIR-V™ binaries from TOSA-based data structures, without using MLIR, LLVM™, or other compiler frameworks.

The core library exposes a TOSA graph builder and lower-level SPIR-V construction APIs. Additional
libraries and command-line tools under `tools/` support TOSA serialization parsing, VGF output,
model generation, model comparison and TOSA regeneration workflows.

**[TOSA Specification](https://github.com/arm/tosa-specification)**

**[SPIR-V Specification](https://registry.khronos.org/SPIR-V/specs/unified1/SPIRV.html)**


## Build

By default tosa_for_spirv_codegen will build for the native platform. It also supports
building with the Android™ NDK. It assumes that CMake™ with a minimum
version of 3.17.2 is available in the path.

This project requires several dependencies. To download them, run the script in the root directory:

``` bash
./download_dependencies.sh
```

### Native Build

Build needed dependencies:
``` bash
./build_dependencies.sh -t Release
```

Create build folder:
``` bash
mkdir -p build
cd build
cmake ..
make
```
To enable position-independent code:
``` bash
cmake -DCMAKE_POSITION_INDEPENDENT_CODE=ON ..
```

### Android Build

To build for Android, you must set the following environment variables. The dependencies script does not download the NDK.

- NDK_VERSION=[NDK version]
- DEFAULT_NDK=android-ndk-${NDK_VERSION}
- NDK_DIR=[path to the NDK]
- ANDROID_API=[API Version]

Optionally:
- ANDROID_ABI=[ABI Target] (default is arm64-v8a)

Build the dependencies:
``` bash
./build_dependencies.sh -t Release -a
```

Run the build command:
``` bash
cmake -S .. -B ./android \
      -DCMAKE_TOOLCHAIN_FILE="${NDK_DIR}/build/cmake/android.toolchain.cmake" \
      -DANDROID_ABI="${ANDROID_ABI}" \
      -DANDROID_PLATFORM="android-${ANDROID_API}"
```

### Linux Cross Build

For non-Android Linux cross builds, pass target CMake cache entries to the dependency bootstrap with
repeated `-C` options. VGF still needs a host executable `flatc`, so the bootstrap builds FlatBuffers
for the host before configuring the target VGF libraries. If `CC`/`CXX` are set to target compilers in
your environment, provide host compilers for that FlatBuffers step:

``` bash
TFSC_HOST_C_COMPILER=/usr/bin/gcc \
TFSC_HOST_CXX_COMPILER=/usr/bin/g++ \
./build_dependencies.sh -t Release \
  -C "-DCMAKE_TOOLCHAIN_FILE=/path/to/linux-aarch64-toolchain.cmake"
```

### Build Outputs

The build process generates the following outputs:

| Output Path                                                   | Description                                             | Disable/Modify With                            |
|---------------------------------------------------------------|---------------------------------------------------------|------------------------------------------------|
| `libtosa_for_spirv_codegen.a` or `.so`                        | Core static or shared library                           | `-DBUILD_SHARED_LIBS=YES` to enable shared     |
| `<build folder>/tools/parsers/libtosaSerializationParser.a`   | Library to convert TOSA serialization data to SPIR-V    | `-DBUILD_TOSA_SERIALIZATION_PARSER=OFF`        |
| `<build folder>/tools/vgfwriter/libvgfWriter.a`               | Library to write SPIR-V modules and constants to VGF    | `-DBUILD_VGF_WRITER=OFF`                       |
| `<build folder>/tools/generator/tfsc-generator`               | Command-line executable for VGF generation              | `-DBUILD_TOSA_FOR_SPIRV_CODEGEN_GENERATOR=OFF` |
| `<build folder>/tools/tosa-regen/libtosaregen.a`              | Static library for the TosaRegen module                 | `-DBUILD_TOSA_REGEN=OFF`                       |
| `<build folder>/tools/tosa-regen/tosa-regen`                  | Tool for generating operator definitions and test files | `-DBUILD_TOSA_REGEN=OFF`                       |
| `<build folder>/tools/model-comparison/libmodule_comparator.a` | Library for comparing SPIR-V modules                    | Built when required by enabled tools/tests     |
| `<build folder>/tools/model-comparison/model-comparison`      | Tool for comparing or disassembling model files         | `-DBUILD_MODEL_COMPARISON_TOOL=OFF`            |
| `<build folder>/tools/utils/libutils.a`                       | Support library used by tests and tools                 | Built when required by enabled tools/tests     |

CMake only needs to be rerun if the environment changes (for example, new dependencies or source files). Otherwise, use `make` to rebuild.

## Core Library APIs

The core public headers are under `include/`. They provide the entry points needed to construct
TOSA graphs, work with lower-level SPIR-V objects and write SPIR-V binary output.

### Main Entry Points

Include `TosaForSpirvCodegen.hpp` to create a TFSC module, write it to SPIR-V binary and inspect
error ResIds:

``` c++
auto module = tfsc::CreateModule();
auto binary = tfsc::WriteToBinary(module);
```

`CreateModule()` configures a `tfsc::spirv::Module` with the TOSA-specific ordering policy and
baseline SPIR-V module state used by the project.

### TOSA Graph Builder API

Use `tosa/Graph.hpp` to manually build a TOSA graph on top of a TFSC module:

``` c++
auto module = tfsc::CreateModule();
tfsc::tosa::Graph graph{module, "main"};

// Create an input to the graph, this will be the input to the maxpool2d operator.
// DescriptorSet will be 0. Binding can be specified or left to default.
auto input = graph.AddInput(tfsc::tosa::Tensor{tfsc::tosa::DataType::int8_t, {1, 1}}, 0);

// Maxpool attributes.
auto kernel = tfsc::tosa::Attribute{{1, 1}, tfsc::tosa::DataType::int8_t};
auto stride = tfsc::tosa::Attribute{{1, 1}, tfsc::tosa::DataType::int8_t};
auto pad = tfsc::tosa::Attribute{{1, 1}, tfsc::tosa::DataType::int8_t};
auto nanMode = tfsc::tosa::Attribute{{1}, tfsc::tosa::DataType::uint32_t, {1}};

// Create an output tensor.
auto outputTensor = tfsc::tosa::Tensor{tfsc::tosa::DataType::int8_t, std::vector<unsigned int>{1, 1}};

// Create the operator.
auto maxPool2d = graph.AddMaxPool2dOperator(input, kernel, stride, pad, nanMode, outputTensor);

// Set the graph output to be the output of the maxpool2d operator added above.
graph.AddOutput(maxPool2d, 1);

// Once all IO and operators are set, FinalizeGraph() fixes the type of the graph.
// After this call, the graph becomes immutable.
graph.FinalizeGraph();

std::vector<uint32_t> binary = tfsc::WriteToBinary(module);
```

Use `graph.AddTensorConstant` or `graph.AddGraphConstant` for constant inputs. For examples, see
`src/test/operatorTests/*`.

The generated `graph.Add*Operator` convenience wrappers are included by default. Define
`TFSC_DISABLE_GRAPH_OPERATOR_HELPERS` consistently across a build to use only the enum-based
`graph.AddOperator(...)` API from `Graph.hpp`.

Run graph API tests:

``` bash
# To run all tests, including graph unit tests.
./tosa_for_spirv_tests

# To run specifically graph unit tests.
./tosa_for_spirv_tests --gtest_filter=TOSA_FOR_SPIRV_CODEGEN_OPERATOR.*
```

### Underlying SPIR-V API

Advanced users can include headers under `include/spirv/` to work directly with
`tfsc::spirv::Module`, `Instruction`, `Operand`, instruction ordering policies and helper functions
from `<spirv/SPIRVDefinitions.hpp>`.

The module is also the inspection surface for TFSC. Graph inputs, outputs, graph constants, TOSA
operators, tensor/type data, extensions, debug names and error state are all stored as SPIR-V
instructions. The graph builder and tools use the same API to inspect and validate generated output.

Common uses include:

- Inspecting generated graph state with `GetInstructionsOfType(...)`.
- Walking instruction operands to inspect tensor types, constants, operator inputs and outputs.
- Adding SPIR-V metadata such as `OpName`, `OpString`, `OpExtension` or `OpModuleProcessed`.
- Adding custom extension imports and `OpExtInst` instructions for non-standard operations.
- Recording build errors with `EmplaceError(...)`, then checking them with `IsError(...)`,
  `CheckError(...)` and `GetErrorMsg(...)`.
- Supplying a custom instruction ordering policy when a frontend needs additional opcodes or ordering
  rules.

Most TFSC users should still create modules through `tfsc::CreateModule()`, which installs the
TOSA-specific ordering policy and required baseline module state. If you construct a module with a
custom ordering policy, keep instructions with the same opcode contiguous; `GetInstructionsOfType()`
and `WriteToBinary()` rely on that.

#### Inspecting Instructions

Use `GetInstructionsOfType(...)` to search the module for a contiguous range of instructions with a
given opcode:

``` c++
const auto [begin, end] = module->GetInstructionsOfType(spv::Op::OpExtInst);

for (auto it = begin; it != end; ++it)
{
    const tfsc::spirv::Instruction& instruction = *it;

    // TOSA operators are encoded as OpExtInst instructions. Operand 3 is the
    // generated TOSA operator literal.
    if (instruction.m_Operands.size() > 3 &&
        instruction.m_Operands[3].m_Type == tfsc::spirv::LITERAL_WORD)
    {
        auto operatorLiteral = instruction.m_Operands[3].m_LiteralWord;
        // Inspect the operator literal, result tensor, inputs or attributes here.
    }
}
```

This is the same pattern used by the test utilities, model comparison tool, VGF writer and TosaRegen.
Useful opcodes to search for include:

| Opcode                    | Typical Use                                      |
|---------------------------|--------------------------------------------------|
| `spv::Op::OpGraphInputARM`      | Graph inputs and input binding ids              |
| `spv::Op::OpGraphConstantARM`   | External graph constants                         |
| `spv::Op::OpExtInst`            | TOSA or custom extension operators               |
| `spv::Op::OpGraphSetOutputARM`  | Graph outputs and output binding ids             |
| `spv::Op::OpDecorate`           | Descriptor decorations and bindings              |
| `spv::Op::OpTypeTensorARM`      | Tensor element type, rank and shape              |
| `tfsc::spirv::OpError`          | TFSC error instructions                          |

The full instruction set can also be accessed with `module->GetSpirvGraph()` when you need to walk
the complete ordered module.

#### Adding Instructions

Use `EmplaceInstruction(...)` for instructions that should be de-duplicated, and
`EmplaceInstructionNonUnique(...)` when duplicate instructions are meaningful and must receive
separate result ids. Add `tfsc::spirv::RESID` in the operand list at the result-id position when the
instruction produces a result.

``` c++
using namespace tfsc::spirv;

auto module = tfsc::CreateModule();

// Add debug name metadata for an existing result id.
tfsc::tosa::Graph graph{module, "main"};
auto input = graph.AddInput(tfsc::tosa::Tensor{tfsc::tosa::DataType::int8_t, {1, 1}}, 0);
module->EmplaceInstruction(spv::Op::OpName, Operand{input}, Operand{"input_tensor"});

// Add an extension import and a string used by a custom instruction.
auto import = module->EmplaceInstruction(spv::Op::OpExtInstImport, RESID, Operand{"Arm.ExperimentalMLOperations.1"});
auto name = module->EmplaceInstruction(spv::Op::OpString, RESID, Operand{"SelfAttentionOp"});
```

Helper functions in `<spirv/SPIRVDefinitions.hpp>` create common TFSC type, tensor, constant and
attribute instructions:

``` c++
auto resultType = tfsc::spirv::CreateTensor(resultTensor, *module);
auto attr = tfsc::spirv::CreateAttribute(attribute, *module);
```

Custom operations can be encoded as SPIR-V extension instructions. A typical custom `OpExtInst`
uses a result type, a result id, an extension import, a literal instruction selector or opcode, and
then any custom operands:

``` c++
std::vector<tfsc::spirv::Operand> operands;
operands.push_back(resultType);
operands.push_back(tfsc::spirv::RESID);
operands.push_back(import);
operands.push_back(tfsc::spirv::Operand{0u});
operands.push_back(name);
operands.push_back(tfsc::spirv::Operand{input});

auto customResult = module->EmplaceInstruction(spv::Op::OpExtInst, std::move(operands)).m_InstructionPtr;
```

#### Errors and Validation

TFSC errors are represented as module instructions too. This lets frontends return a ResId-like value
from a failed operation and lets callers inspect the error through the public error API.

``` c++
const auto* error = module->EmplaceError(
    static_cast<uint8_t>(tfsc::TFSCError::UnsupportedOp),
    "custom operator is not supported");

if (tfsc::IsError(error))
{
    auto code = tfsc::CheckError(error);
    auto message = tfsc::GetErrorMsg(error);
}
```

`tfsc::WriteToBinary(module)` checks for `tfsc::spirv::OpError` before emitting output and returns
an empty vector if any error instruction is present.

For validation and text inspection, the tool support library includes helpers such as
`testutils::DisassembleSPIRV(...)`, `testutils::LoadSPIRVDisassembly(...)` and module comparison
utilities. The `model-comparison` executable exposes that flow from the command line.

## Tools

The `tools/` directory contains optional libraries and command-line tools built on top of the core
library.

| Directory                  | Component                  | Purpose                                                       |
|----------------------------|----------------------------|---------------------------------------------------------------|
| `tools/parsers`            | `tosaSerializationParser`  | Converts TOSA Serialization structures to SPIR-V modules      |
| `tools/vgfwriter`          | `vgfWriter`                | Writes SPIR-V modules and graph constants to VGF files        |
| `tools/generator`          | `tfsc-generator`           | Command-line wrapper around the parser and VGF writer         |
| `tools/tosa-regen`         | `tosaregen`, `tosa-regen`  | Regenerates TOSA/operator data from SPIR-V disassembly        |
| `tools/model-comparison`   | `module_comparator`, `model-comparison` | Compares or disassembles `.vgf`, `.spv`, `.tosa` and SPIR-V text files |
| `tools/utils`              | `utils`                    | Shared support library for test and tool code                 |

### TOSA Serialization Parser

Use `TosaSerializationParser.hpp` to generate SPIR-V directly from a TOSA Serialization data
structure:

``` c++
tfsc::parsers::TosaSerializationParser parser(&block);
auto binarySpirv = parser.GenerateSPIRV("main");
auto constants = parser.GetExternalConstants();
```

Unit tests for this are available in `ParserTests.cpp`.

To disable the parser: `-DBUILD_TOSA_SERIALIZATION_PARSER=OFF`

Run unit tests:

``` bash
./tosa_for_spirv_tests
./tosa_for_spirv_tests --gtest_filter=TOSA_FOR_SPIRV_CODEGEN_PARSER*
```

### VGF Writer

Use `VgfWriter.hpp` to package a SPIR-V module and external graph constant data as a VGF file:

``` c++
tfsc::vgfwriter::WriteVGF(module, std::move(constantData), "model_name", ".", "model_name.vgf");
```

The VGF writer wraps the [ML SDK VGF Library](https://arm.github.io/ai-ml-sdk-for-vulkan/vgf-lib/docs/in/index.html).
It is enabled by default and can be disabled by adding `-DBUILD_VGF_WRITER=OFF` to the CMake command.

### Generator

The `tfsc-generator` command-line tool uses the TOSA Serialization Parser and VGF Writer to generate
a `.vgf` file from a TOSA FlatBuffers file or a JSON-formatted FlatBuffers descriptor.

Using a TOSA FlatBuffers file:

``` bash
./<build folder>/tools/generator/tfsc-generator \
  --tosa-file=examples/simple_maxpool2d.tosa \
  --output-file=output_file.vgf
```

Using a JSON-formatted FlatBuffers descriptor:

``` bash
./<build folder>/tools/generator/tfsc-generator \
  --json-file=examples/simple_maxpool2d.json \
  --schema-file=external/tosa-tools/serialization/schema/tosa.fbs \
  --output-file=output_file.vgf
```

The FlatBuffers schema file from the TOSA Serialization library must be specified when using a JSON
descriptor.

The output can be converted into human-readable SPIR-V using the VGF dump executable with the
SPIR-V Tools disassembler:

``` bash
./external/vgf_encoder/build/vgf_dump/vgf_dump -i output_file.vgf --dump-spirv 0 -o output_file.spv
./external/SPIRV-Tools/build/tools/spirv-dis output_file.spv > disassembledSpv.txt
```

### TosaRegen

Use the TosaRegen library through functions in the header files in the `tools/tosa-regen/include`
directory.

| Header file        | Purpose                                                                                                                           |
|--------------------|-----------------------------------------------------------------------------------------------------------------------------------|
| `TosaOperator.hpp` | Defines a graph-independent TOSA operator representation. This does not depend on SPIR-V or the `tosa_for_spirv_codegen` library. |
| `SpirvParser.hpp`  | Converts `tfsc::spirv::Instruction` instances into structures compatible with `TosaOperator.hpp`.                                 |
| `TosaRegen.hpp`    | Provides the main API. Generates operator definitions or TOSA Serialization Library structures from a `tfsc::spirv::Module`.      |

Each function includes Doxygen-style comments in the code and documentation. You can find test cases
in the `tools/tosa-regen/src/test` directory. These test files serve as examples for using the
library.

You can use the TosaRegen executable to process SPIR-V disassembly text files. It generates either
operator definitions or TOSA Serialization Library flatbuffer files.

You can create SPIR-V disassembly files from VGF files or SPIR-V binaries using tools in the
`./external` directory.

To run the tool, use the following command:

```bash
./<build_folder>/tools/tosa-regen/tosa-regen <path_to_spirv_text_file> <action> [options]
```

Available actions:

| action  | Description                                                           |
|---------|-----------------------------------------------------------------------|
| `ops`   | Generates operator definitions and writes them to standard output     |
| `tests` | Creates operator test files, grouped by operator type                 |
| `tosa`  | Outputs a `.tosa` file representing the SPIR-V content in TOSA format |

Available options:

| options                               | Description                                                                  |
|---------------------------------------|------------------------------------------------------------------------------|
| `--unique`                            | Used with `ops` or `tests`. Outputs one item per unique operator type        |
| `--dir <output_test_files_directory>` | Used with `tests`. Specifies where to save generated test files              |
| `--overwrite`                         | Used with `tests`. Overwrites existing test files instead of appending       |
| `--output <output_file_name>`         | Used with `tosa`. Sets the output file name for the `.tosa` flatbuffer file  |

To view more information, run the tool without any arguments or use the `--help` option.

### Model Comparison

Use the `model-comparison` executable to compare two model files or disassemble one model file.
Supported inputs include `.vgf`, `.spv`, `.tosa` and SPIR-V disassembly text.

``` bash
./<build_folder>/tools/model-comparison/model-comparison <lhs> [rhs] [--short] [--full]
```

If only `lhs` is provided, the tool disassembles and prints the parsed module. If both `lhs` and
`rhs` are provided, the tool compares them and prints a diff.

The `module_comparator` library can also be used directly through
`tools/model-comparison/include/ModuleComparator.hpp`.

## Reference

### Examples

Sample TOSA and JSON files are located in the examples directory. They contain a simple MaxPool2d layer.

### Documentation

This project supports Doxygen and Sphinx documentation.

#### Doxygen
To generate Doxygen documentation:

``` bash
doxygen ./docs/Doxyfile
<browser_name> ./docs/html/index.xhtml
```

#### Sphinx
Enable the Sphinx build:

``` bash
cmake -DML_SDK_BUILD_DOCS=ON ..
```
Install dependencies:

``` bash
apt install sphinx
pip install breathe sphinx_rtd_theme myst_parser
```

Generate and open the output:

``` bash
make
<browser_name> build/docs/sphinx-output/index.html
```

### Code Formatting

This project uses **clang-format 11** to enforce consistent code style.

To format your code:

```bash
clang-format-11 -i path/to/file.cpp
```

### Dependencies
External dependencies used by tosa-for-spirv-codegen:

| Tool                                                                     | License           | Description                                                  | Version                                               |
|--------------------------------------------------------------------------|-------------------|--------------------------------------------------------------|-------------------------------------------------------|
| [GoogleTest](https://github.com/google/googletest)                       | BSD 3-Clause      | C++ testing framework                                        | v1.13.0                                               |
| [SPIRV-Headers](https://github.com/KhronosGroup/SPIRV-Headers)           | Khronos Group Inc | Machine-readable files for the SPIR-V Registry               | 575b6512579ebde466ed3dfc04e413439d14d95d              |
| [SPIRV-Tools](https://github.com/KhronosGroup/SPIRV-Tools)               | Khronos Group Inc | API and commands for processing SPIR-V modules               | f80351511e9c4672e284842c7b124315c511078a              |
| [TOSA Serialization Library](https://gitlab.arm.com/tosa/tosa-tools)     | Apache-2.0        | Provides methods to read and write serialized TOSA graphs    | 5cb61332666c6d1ee56ef4c227b20e91a9c3cc0c (v2026.05.0) |
| [JSON for Modern C++](https://github.com/nlohmann/json/)                 | MIT               | Provides methods to read and write JSON                      | 3.11.3                                                |
| [argparse](https://github.com/p-ranav/argparse)                          | MIT               | Provides methods to parse command-line arguments             | v3.1                                                  |
| [ai-ml-sdk-vgf-lib](https://github.com/arm/ai-ml-sdk-vgf-library)        | Apache-2.0        | Provides methods to encode SPIR-V TOSA graph into vgf format | f5814b5977aa7b708a956cf02bfca28969defe16              |
| [CMake](https://github.com/Kitware/CMake)                                | BSD 3-Clause      | C++ build tool                                               | v3.25.0                                               |

### Build Flags
tosa_for_spirv_codegen uses the following security related build flags in their code:

| Build flags	       |
|---------------------|
| -Wall	           |
| -Wextra             |
| -Wold-style-cast    |
| -Wno-missing-braces |
| -Wconversion        |
| -Wsign-conversion   |
| -Werror             |

## License

The *tosa_for_spirv_codegen* project is licensed under Apache-2.0.

Copyright (c) 2023-2026 Arm Limited.

## Attributions

SPIR-V is a trademark of the Khronos Group Inc.
Android is a trademark of Google Inc.
CMake is a trademark of Kitware Inc.
LLVM is a trademark of LLVM Foundation.
