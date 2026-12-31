---
title: Numerics, Strings, Reflection, and Serialization
document_id: LI-SPEC-LANG-090
status: frozen
milestone: M0
spec_version: 0.1.0
normative: true
language: en
---

# 09 Numerics, Strings, Reflection, and Serialization

## 1. Integers

- Integers are two's complement: `i8`–`i128` and `isize` are signed, `u8`–`u128` and `usize` unsigned; `isize`/`usize` have the target pointer width, at least 16 bits. Bit patterns and target endianness are exposed only through explicit APIs (`to_le_bytes`, etc.).
- There is no implicit integer promotion, truncation, or sign conversion; mixed-width/sign operations require explicit `as` or method conversion (see 03 §6).
- `as` integer conversions: to a narrower width truncate bits; to a wider width sign-extend a signed source and zero-extend an unsigned source; same-width signed/unsigned conversion reinterprets bits. `bool as` integer yields 0/1; an integer **MUST NOT** be cast `as` `bool` (`LI-TYPE-0061`).
- `char as u32/u64/usize` is legal; integer `as char` is illegal and must use checked APIs (`char::from_u32`, etc.) to validate the Unicode scalar range.
- Float `as` integer: truncate toward zero; NaN yields 0; finite values beyond the target range saturate to the target minimum/maximum (`LI-ARITH-0001` does not trigger). Use explicit checked conversions when error detection is needed.
- Integer `as` float: correctly rounded for the target format (nearest, ties to even); magnitudes beyond finite range yield `±inf` (not UB).

## 2. Integer Arithmetic and Overflow

- Default operators `+` `-` `*` `/` `%` and unary `-` are **checked**:
  - Overflow, division by zero, `MIN / -1`, or `MIN % -1` panics (`LI-PANIC-0001` arithmetic overflow, `LI-PANIC-0002` division by zero); under `panic=abort` the process aborts, under `panic=unwind` it unwinds. The standard library may provide `Result`-returning checked methods (`checked_add`, etc.) to avoid panics.
  - Division truncates toward zero and the remainder takes the dividend's sign (matching C/Rust).
- Explicit overflow operators (result `T`, except checked):
  - Wrapping `+%` `-%` `*%`: wrap modulo 2^N;
  - Saturating `+|` `-|` `*|`: clamp to `[MIN, MAX]`, defined identically for signed and unsigned;
  - Checked `+?` `-?` `*?`: return `Option<T>`, `None` on overflow.
- Shifts: right shift is logical (unsigned) or arithmetic (signed); left shift truncates bits. The shift amount may have any integer type but must be non-negative; a negative amount panics (`LI-PANIC-0003`). Default `<<` `>>` require the amount to be less than the bit width, otherwise panic; wrapping shifts `<<%` `>>%` reduce the amount modulo the bit width first.
- Bitwise `&` `|` `^` `!` are defined bitwise on same-type integers; differing widths require explicit conversion.
- Rotates, leading/trailing zero counts, bit scans, and byte-order conversion are provided by the standard library, defined by fixed bit width and independent of host endianness.
- Compound assignments (`+=`, etc.) have the same overflow behavior as the corresponding default checked operation; wrapping/saturating compound forms (`+%=`, etc.) are not provided in 0.1.0 — write `x = x +% y`.
- Checked operations have portable deterministic results on all targets; wrapping and bitwise operations do not depend on host implementation.

## 3. Floating Point

- Primitive floating types are IEEE 754 binary16/32/64/128: `f16`, `f32`, `f64`, `f128`. `f16`/`f128` require target features `float.f16`/`float.f128` (hardware or explicitly enabled software support); using the type without them is `LI-TYPE-0062`.
- Default **strict mode**: every operation is correctly rounded per IEEE 754, default rounding to nearest, ties to even; the compiler **MUST NOT** reassociate algebraically, assume associativity/distributivity, contract into FMA, or assume NaNs/infinities cannot occur. Optimizations **MUST** preserve these results.
- Special values: `NaN` and infinities come from standard library constants/constructors, not literals; NaN compares unequal to itself (`!=` is true); `-0.0` compares equal to `+0.0`; NaN bit patterns (sign/payload) produced by float operations are unspecified beyond `is_nan`, and programs **MUST NOT** rely on them.
- Rounding, `min`/`max`, absolute value, sign-bit operations, and `to_bits`/`from_bits` are provided by the standard library with explicit NaN/zero rules; conversions such as `f32 as f64` round correctly per IEEE 754.
- `@fast_math` on a function explicitly relaxes IEEE 754: algebraic reassociation, FMA contraction, reciprocal approximations, and no NaN/infinity-preserving assumptions are permitted; within that function, programs **MUST NOT** rely on bit patterns, NaN payloads, or results on infinite inputs. The relaxation is confined to the annotated function and its inlining boundaries and does not propagate into unannotated callers; its use is recorded in provenance.
- Dynamic rounding modes and traps are not provided at the language level in 0.1.0; when needed they are accessed through explicit standard library/FFI `unsafe` APIs and remain subject to strict-mode rules.
- Float conversions and comparisons follow IEEE 754-2019; float-to-integer saturation is in §1.

## 4. Standard Numeric Types (Standard Library)

The types below are defined by the standard library; their names are reserved standard-library paths, not keywords. Users **MUST NOT** redefine a type with the same name in the root namespace (`LI-TYPE-0063`).

- `Decimal`: 128-bit IEEE 754-2008 decimal floating point (decimal128) semantics; existence, rounding, and quantization are exposed through explicit methods (default nearest, ties to even). For finance and exact decimal use; no implicit conversion to/from binary floats; crossing FFI requires an interface description explicitly declaring decimal layout.
- `Complex<T>`: `T` restricted to float types; real and imaginary parts follow `T`'s strict-mode rules; `+ - * /`, conjugate, argument, and norm are defined by standard methods; no implicit construction from scalars — write `Complex::new(re, im)`.
- `Fix<I, F>`: fixed point with underlying integer type `I` and fractional bits `F` (compile-time constant, `0 <= F < bit width`), representing `value / 2^F`; arithmetic overflow behaves like the integer; multiplication shifts right by `F` bits with round-to-nearest-even; conversions are explicit.
- `Vec<T, N>`: fixed-length vector/SIMD container with `N` elements of integer or float type; elementwise operations and scalar broadcasts must be called explicitly; default semantics equal elementwise scalar operations exactly, and the backend may vectorize only without changing elementwise results (including NaN semantics). Target features `simd.*` decide only code generation, never semantics; when unavailable, scalar expansion is used.

## 5. Strings and Text

- `str` is an unsized UTF-8 byte sequence that must always satisfy the UTF-8 validity invariant; `String` is an owned, growable wrapper around `str` in `alloc`.
- **The single standard text type**: the language provides no second wide-character or locale-encoded string type; `char` is one Unicode scalar value (4 bytes), and `CStr` is a NUL-terminated byte string for FFI (not required to be UTF-8).
- Indexing and slicing are by **byte** with bounds checks: `s[i]` returns the `i`-th byte (`u8`) and panics when out of bounds (`LI-PANIC-0004`); `s[a..b]` requires `0 <= a <= b <= len` and both `a` and `b` on character boundaries, otherwise panics (`LI-PANIC-0005`). `get`/`get_mut`/`get_unchecked` etc. provide optional and `unsafe` variants.
- Iteration: `.bytes()` by byte, `.chars()` by Unicode scalar; grapheme clusters via explicit APIs (`graphemes()`), whose Unicode version is recorded with the standard library version; normalization is via explicit `.nfc()`/`.nfd()`/`.nfkc()`/`.nfkd()` methods — string contents are **never** normalized automatically.
- Default comparison and ordering use UTF-8 byte lexicographic order (equivalent to code point order), independent of locale; locale-sensitive collation must use explicit collation APIs.
- Formatting never happens implicitly; `format!` and `Display`/`Debug` implementations are provided by the standard library, with output language chosen per the bilingual specification and stable codes unaffected by localization. String literal contents are not normalized beyond escape processing.
- `CStr`/`CString`: contents **MUST NOT** contain interior NUL; conversion to/from `str` must validate UTF-8 and NUL (`LI-ENC-0001`); `c"..."` literals are in 01 §6.4.
- Bounds and boundary panic stable codes are separate from message catalogs; tools and tests rely only on stable codes.

## 6. Reflection

- **No runtime type information (RTTI)** is generated by default; there is no implicit reflection and no dynamic lookup of fields by name.
- `@reflect` on a type definition generates, on demand, limited RTTI for that type and instantiated field types: stable type identity (package source ID + type path + canonical generic arguments), size and alignment, field names and offsets, enum variants and discriminants, and implemented built-in traits. Layout information reflects the actual runtime layout for default-layout types and is not stable across versions.
- RTTI is retained only when explicitly used by serialization/debugging; the linker/code generator **MUST** support stripping unused RTTI. RTTI provides no runtime method lookup, dynamic code loading, or arbitrary type construction.
- `@reflect` RTTI is read-only static data; writing or forging RTTI is UB; `unsafe` code may read it but **MUST NOT** use it to bypass type safety.

## 7. Serialization

- `@derive(Serialize, Deserialize)` generates a **format-neutral** data-model implementation (defined by the `core::serde` traits): structs map fields in declaration order, enums map variants in declaration order with discriminants; type and field names use the declared NFC identifier text.
- Supported types: scalar numerics, `bool`, `char`, `str`/`String`, fixed arrays, `Vec<T, N>`, `Option`, `Result`, structs/enums with serializable fields, maps/sets (standard library implementations). Unions, raw pointers, function pointers, trait objects, and custom field types without `@reflect` **MUST NOT** derive serialization (`LI-SERDE-0001`).
- Concrete encodings (JSON, binary, text, etc.) are implemented by the standard library or official libraries and **MUST** specify determinism rules (field order, float bit patterns, NaN/infinity representations, Unicode escapes); the same data produces the same byte sequence in the same format.
- Deserialization **MUST** be robust against untrusted input: return `Result`, never panic on malformed input; enforce configurable limits on nesting depth, element count, string length, and total bytes (defaults: depth 128, 64 MiB per value); exceeding them returns an error (`LI-SERDE-0002`).
- Deserialization must reject values violating invariants (invalid UTF-8, invalid enum discriminants, invalid `bool`/`char`) with an error rather than constructing invalid values (`LI-SERDE-0003`); it **MUST NOT** execute user code, access files/network, or perform type lookup.
- Version compatibility and migration are outside automatic derivation; use explicit protocol types with `@repr(li-stable)` or hand-written implementations when a stable wire format is required.

## 8. Errors and Reproducibility of Precision

- Numeric panics use `LI-PANIC-0001`–`LI-PANIC-0003`; type-level arithmetic/conversion errors `LI-ARITH-0001`; text encoding errors `LI-ENC-*`; serialization errors `LI-SERDE-*`; reflection restrictions `LI-REFL-*` (see `diagnostics/codes.md`).
- All integer and strict-float results, `Decimal`'s explicit rounding, and elementwise `Fix`/`Vec` semantics **MUST** be identical across Tier targets; cross-target differences are allowed only where the target description declares them as implementation-defined (such as non-IEEE approximations under `fast_math`) and must be queryable.
