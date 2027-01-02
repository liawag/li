# ADR-0001: LIOBJ1 Object Format and Self-Built Static Linking

English | [简体中文](0001-object-format.zh-CN.md)

## 1. Status

Accepted.

## 2. Context

The delivered generation path must not depend on a host C compiler, assembler, or linker. The compiler has multiple native backends and produces binaries for ELF, PE32+, and Mach-O targets, so the object representation and linker cannot be delegated to platform binutils or MSVC link tools.

## 3. Decision

- Code generators emit objects in the self-defined LIOBJ1 format described by the [linker specification](../specification/linker/README.md).
- The self-built linker performs symbol resolution, relocation processing, runtime and startup-code inclusion, and output image writing for the declared output formats.
- Target-specific output layout, entry initialization, and relocation records are part of the linker specification and are checked by cross-target tests.

## 4. Consequences

- Cross-compilation only requires the compiler and its runtime objects, not a target toolchain.
- Changes to symbol mangling, relocation records, or image layout require updates to the linker specification, the FFI specification, tests, and both language editions.
- The linker is responsible for format correctness; tests compare ELF/PE/Mach-O headers and entry behavior rather than relying on an external linker.
