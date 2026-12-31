---
title: FFI, ABI, and System Boundaries
document_id: LI-SPEC-LANG-080
status: frozen
milestone: M0
spec_version: 0.1.0
normative: true
language: en
---

# 08 FFI, ABI, and System Boundaries

## 1. Scope

- li commits to interoperability with the **C ABI** (including platform system ABIs derived from it) and other ABIs explicitly enabled by extensions; it does not commit to compiling or calling C++ sources directly. C++ bindings must go through a stable `extern "C"` interface or explicit binding generation.
- Every cross-language boundary is **explicit**: `extern` blocks, `@export`, `@link_name`, `@link`, and external interface descriptions; the language provides no implicit FFI calls or automatic C++ name lookup.
- FFI declarations and calls lie on the `unsafe` boundary, and their safety contracts **MUST** be documented in the binding or function documentation (see 04 §4).

## 2. ABI Names

| ABI name | Meaning | Availability |
|---|---|---|
| `"li"` | li internal calling convention; default; not stable across compiler versions | All targets |
| `"C"` | Platform C ABI (System V AMD64, AAPCS64, Windows x64, etc. per target) | All targets |
| `"system"` | Platform default system calling convention; equivalent to `"C"` on most targets | All targets |
| `"cdecl"`, `"stdcall"`, `"fastcall"`, `"vectorcall"` | x86 32-bit calling-convention extensions | 32-bit x86 targets only |
| `"win64"`, `"sysv64"` | Explicitly select the x86-64 calling convention | x86-64 targets only |

- An ABI name or calling convention not in the target's supported list is `LI-FFI-0001`; ABI names are case-sensitive.
- Per-target ABI details (argument classification, registers, stack alignment, variadics, struct returns) are defined jointly by the target description and the C ABI standard and are verified by the target's conformance tests.

## 3. Symbols and Link Names

- Internal symbols (under `"li"` ABI, generic instances, trait impls, etc.) use **versioned stable symbol mangling**: `_LI` prefix + version + package source ID hash + item path + canonical generic argument encoding; the same instance yields the same symbol in every compilation unit and incremental cache (see 07 §1). The concrete encoding is frozen in M1 with a version number.
- External symbols follow the target platform's C symbol rules (usually underscore or bare name); names **MUST** be ASCII identifiers or explicitly specified with `@link_name("...")`.
- Exporting a li function to external callers: `@export(abi = "C", name = "foo")`; the export name **MUST** be a stable ASCII symbol name and enters the interface description and lockfile. Without `name`, the function identifier is used and **MUST** then be ASCII.
- Importing external symbols: `extern "C" { fn foo(...) -> T; }` has the same link name as `foo` by default; `@link_name("bar")` overrides it.
- Library declaration: `@link(kind = "static" | "dynamic", name = "...")` on `extern` blocks; blocks without `@link` resolve against the system default library set (system ABIs only). Link order and duplicate-symbol rules are frozen in the linker specification (M4) but **MUST** be deterministic.
- Internal and external symbols **MUST NOT** collide; `@link_name` and `@export` names **MUST** be unique within a package (`LI-FFI-0002`).

## 4. Layout and FFI-Safe Types

- Explicit layout: `@repr(C)` lays fields out per platform C rules; `@repr(li-stable)` uses li's specified canonical layout (declaration order, explicit alignment, fixed endianness, discriminant layout, versioned); `@repr(packed)`/`@repr(packed(N))` pack to 1/N-byte alignment; `@repr(transparent)` has one non-zero-sized field and has the same layout and ABI as that field; `@repr(integer)`/`@repr(u8)` etc. select enum discriminant types.
- **FFI-safe types** (usable in `extern` interface types):
  - Fixed-width integers `i8`–`i128`, `u8`–`u128`, `isize`, `usize`, `f32`, `f64`; `bool` (C `_Bool` compatible, 0/1); raw pointers `*const T`/`*mut T`; `fn` pointers (with ABI);
  - `@repr(C)`, `@repr(li-stable)`, and `@repr(transparent)` `struct`/`enum`/`union` whose fields are all FFI-safe;
  - Fixed-size arrays `[T; N]`; `()` (as no return value).
- **FFI-unsafe types** (used directly in an external interface or passed by value across the boundary is `LI-FFI-0003`): `f16`/`f128` (unless the target declares software or hardware ABI support), `char` (a Unicode scalar, not a C character type), `str`/`String`, `dyn Trait`, `impl Trait`, `!`, unsized types, `&T`/`&mut T` (must be raw pointers in external interfaces or converted by the binding generator), types with destructors, composite types without `repr(C)`/`repr(li-stable)`, and unions by value (except under an explicit ABI).
- Variadic `...` is allowed only in `extern` declarations and only for targets whose ABI supports it; calls must obey C default argument promotions (li provides no implicit promotions, so bindings must pass explicitly promoted types; `LI-FFI-0004`).
- Unsized structs **MUST NOT** be used in FFI (`LI-FFI-0005`).
- Layout computation **MUST** reject size or alignment overflow (`LI-FFI-0006`); the relationship of `@repr(C)` `bool`/enum representations to C is declared in the target description.
- References to `@repr(packed)` fields **MUST NOT** create unaligned references (`LI-FFI-0007`); packed fields must be accessed by value copy or `unsafe` pointer reads.

## 5. Calling Conventions and Boundary Semantics

- `extern "ABI" fn(...) -> T` is an import declaration; `@export` functions are exports; both pass arguments and return values per the chosen ABI. Struct register/stack passing, hidden return pointers, empty structs, and zero-sized types **MUST** follow the target C ABI.
- **Unwind boundary (hard)**: panics and local exceptions **MUST NOT** unwind across FFI boundaries. An exported function that could unwind to the boundary **MUST** either fully catch inside with `catch_unwind` or be annotated `@abort_on_unwind` (diagnose, then abort); otherwise compilation fails `LI-FFI-0020`. When li calls an external function, external exceptions crossing li stack frames are UB; bindings must declare a `noexcept` contract or provide a wrapper.
- Invalid values returned by an external function (invalid `bool`, `char`, enum discriminant, null reference, unaligned reference, invalid UTF-8 `str`) are UB when li constructs a reference or safe value from them; bindings **MUST** validate before constructing safe types.
- Allocator ownership: heap memory passed across FFI **MUST** be freed by the same allocator/module that allocated it; memory allocated by the li allocator must not be freed by external `free` (or vice versa) unless the interface explicitly declares use of the system allocator and provides a matching free function.
- External `static`s: read-only `static`s may be read safely; `static mut` access requires `unsafe`. Address stability and thread safety of external symbols are the declarer's responsibility.
- `errno`, thread-local storage, and platform error codes are declared through external interface descriptions rather than implicit global state.

## 6. External Interface Descriptions and Binding Generation

- Every cross-package/cross-language FFI surface **MUST** have a machine-readable **external interface description**: library name and version, stable ASCII symbol names, ABI name, call signatures, parameter/return layout (size, alignment, offsets, endianness), ownership and error conventions, and unwind behavior (`abort`/no cross-boundary unwind).
- Interface descriptions enter the lockfile and build provenance (see manifest specifications) and invalidate caches when symbols or layouts change; external declarations lacking an interface description are usable only for in-package development builds, while published packages **MUST** be complete.
- Binding generators (M8–M9) generate li declarations from C headers or interface descriptions and **MUST**: document a safety contract for every `unsafe` function; map enums, bitfields, unions, variadics, and function pointers explicitly; not generate safe wrappers for signatures whose safety cannot be guaranteed; and record results in auditing.
- ABI compatibility check: ABI version mismatch with a dependency or external library is `LI-FFI-0008`; interface-description hash mismatch is rejected during linking or build planning.

## 7. Inline Assembly

- `asm!(template, operands..., options...)` is an `unsafe` operation; the template is a string literal and operands carry explicit constraints (register class, read/write direction, `inout`), and the clobber list **MUST** be explicit (including condition codes, memory, stack pointer, etc.).
- Syntax and constraint letters are defined per target architecture in the target description; unknown constraints or unsatisfiable register allocation are `LI-FFI-0009`.
- Assembly **MUST NOT**: violate the calling convention without declaring clobbers; modify the stack pointer; perform undeclared memory accesses in violation of memory-model constraints; or depend on undeclared target features. Violations are the `unsafe` contract's responsibility.
- The `global_asm!` equivalent is frozen in the standard library/inline-assembly specification; standalone assembly files are handled by the self-built assembler/linker (see the target and toolchain specifications).

## 8. Dynamic Linking and Runtime Boundaries

- Default artifacts are **static self-contained native binaries** with no external dynamic library dependencies (other than system calls). Dynamic linking must be explicitly enabled (build profile or `@link(kind="dynamic")`) and enters the lockfile and provenance.
- Dynamic symbol resolution follows the target platform ABI (PLT/GOT, relocations, symbol versions); resolution failure must produce a stable diagnostic and a non-zero exit at startup, never silently continue.
- Dynamic library loading (`dlopen`, etc.) is an optional platform-abstraction API usable only under explicit capability grants; function pointer ABIs must be annotated explicitly.
- Internal representations such as dyn trait vtables and generic instances do not cross dynamic library boundaries; only symbols declared via `extern "C"`/interface descriptions are exposed across them.
- A dynamic-linking request on a target that does not support it is `LI-FFI-0010`; GC/RC cross-FFI restrictions on targets without a global allocator are in 04 §5.

## 9. Auditing and Testing

- The compiler counts per package the `extern` blocks, external symbols, `@export`s, inline assembly sites, and `unsafe` FFI calls, writing them into the audit report and provenance.
- Every Tier target **MUST** have C ABI conformance tests: argument classification, struct passing/returns, variadics, unwind boundaries, symbol resolution, endianness, and alignment; tests are compiled directly to native binaries by the self-built backend and run on the target or an equivalent execution environment.
