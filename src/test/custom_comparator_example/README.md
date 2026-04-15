# Example Ordering Policy Module Test

This folder contains a focused example showing how to:

- Provide a custom ordering policy that **overrides the compile-time placement table**.
- Build a **minimal but complete SPIR-V fragment module** with entry point and function body.
- Verify ordering across module segments using the policy.

## What the example does

The test constructs a simple fragment shader module using raw SPIR-V instructions:

- `OpCapability` Shader
- `OpMemoryModel` Logical + GLSL450
- `OpEntryPoint` (Fragment) and `OpExecutionMode`
- Type declarations (`OpTypeVoid`, `OpTypeFunction`)
- A function body (`OpFunction`, `OpLabel`, `OpReturn`, `OpFunctionEnd`)

The custom ordering policy overrides placement for the function body opcodes so they live
in the **Operators** segment and have a deterministic order.

## Where to look

- `ExampleComparatorModuleTests.cpp` for the policy and module construction.

## Notes

This example is based on a commonly used minimal fragment shader layout from the
SPIR-V spec. It’s meant to be small, readable, and complete enough to validate
segment ordering rules.
