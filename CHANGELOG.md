# Changelog

Tosa-for-spirv-codegen follows the [Semantic Versioning](https://semver.org/) specification for releases

# v2.0.0

* `CreateModule()` no longer takes a TOSA version selector.
* Auto-detects required capabilities and extensions from the generated module instead of emitting the previous broad baseline set up front.
* Rank-2 and higher tensor attributes are emitted as nested `OpConstantComposite` values, with matching validation and round-trip support.
* Added the `model-comparison` tool and supporting library for comparing TFSC-generated modules.
* Expanded TosaRegen with `RegenTool` support and broader test generation coverage.
* Added BF16 support across TFSC, parser coverage, and TosaRegen round-tripping.
* Updated SPIR-V dependencies to support custom `OpString` handling.
* Updated the TOSA serialization and VGF dependencies.
* Added CMake packaging support for installable consumers.
* Fixed the NXDelegate Android opaque preset crash.
* Added public SPIR-V ordering/customization APIs: InstructionPlacement, InstructionOrderingPolicy, TosaInstructionOrderingPolicy, and new Module constructors for custom ordering policies.
* Added public error handling: TFSCError, IsError, CheckError, GetErrorMsg, and Module::EmplaceError. Graph APIs now return/propagate error ResIds for invalid operations.

# v1.0.1

* Update documentation to match with SDK standards.
* Clone tosa-spec from github instead of mlplatform.
* Clone and build serialization library from tosa-tools v2025.11.0.

# v1.0.0

* Graphbuilder API for TOSA 1.0
* TosaSerializationParser
* tosa_regen library for creating TOSA flatbuffers from SPIR-V
* VGFWriter library for dumping .vgf files
* Python scripts for generating front end API
* Support for following operators:
	* Abs
	* Add
	* Argmax
	* ArithmeticRightShift
	* AvgPool2d
	* BitwiseAnd
	* BitwiseNot
	* BitwiseOr
	* BitwiseXor
	* Cast
	* Ceil
	* Clamp
	* Clz
	* Concat
	* Const
	* Conv2d
	* Conv3d
	* DepthwiseConv2d
	* Dim
	* Equal
	* Erf
	* Exp
	* Fft2d
	* Floor
	* FullyConnected
	* Gather
	* Greater
	* GreaterEqual
	* Intdiv
	* Log
	* LogicalAnd
	* LogicalLeftShift
	* LogicalNot
	* LogicalRightShift
	* LogicalOr
	* LogicalXor
	* Matmul
	* MaxPool2d
	* Maximum
	* Minimum
	* Mul
	* Negate
	* Pad
	* Pow
	* Reciprocal
	* ReduceAll
	* ReduceAny
	* ReduceMax
	* ReduceMin
	* ReduceProduct
	* ReduceSum
	* Rescale
	* Reshape
	* Resize
	* Reverse
	* Rfft2d
	* Rsqrt
	* Scatter
	* Select
	* Sigmoid
	* Slice
	* Softmax
	* Sub
	* Table
	* Tanh
	* Tile
	* Transpose
	* TransposeConv2d
* NOTE: There is a known issue where .vgf files produced by tosa-for-spirv-codegen represent rank-0 tensors as rank-1. This follows SPIR-V conventions but is inconsistent with .vgf, which expects rank-0. As a result, some CTS tests may fail due to shape mismatches in .npy files; values are unaffected.
