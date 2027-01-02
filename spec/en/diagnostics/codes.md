---
title: Error Code Registry
document_id: LI-SPEC-DIAG-002
status: frozen
milestone: M0
spec_version: 0.1.0
normative: true
language: en
---

# Error Code Registry

- Error codes use the fixed form `LI-<CAT>-<NNNN>` (`<CAT>` is an uppercase ASCII category, `<NNNN>` a 4-digit decimal number); a frozen code must not be reused or change meaning.
- This table is the registry frozen at M0. Error codes added in later milestones **MUST** be registered in both this table and the Chinese table, and update the message catalog and tests together.
- The table also records stable diagnostic codes produced by the M1 pilot implementation; implementation coverage does not mean the corresponding milestone's full capability is accepted.

| Code | Meaning |
|---|---|
| `LI-ARITH-0001` | Type-level arithmetic or conversion error |
| `LI-ATTR-0001` | Unknown attribute |
| `LI-ATTR-0002` | Invalid attribute argument |
| `LI-ATTR-0003` | Attribute in a disallowed position |
| `LI-BILINGUAL-0001` | Bilingual alias declaration conflicts or is illegal |
| `LI-BILINGUAL-0002` | Published API missing the other-language alias |
| `LI-BILINGUAL-0003` | Alias declared on an impl member |
| `LI-BILINGUAL-0004` | Public documentation missing a Chinese or English section |
| `LI-BILINGUAL-0005` | Public `unsafe` API missing a bilingual safety contract |
| `LI-BORROW-0010` | Borrow-rule violation (conflicting mutable/shared borrows) |
| `LI-BORROW-0011` | Lifetime mismatch or dangling reference |
| `LI-CFG-0001` | Unknown predicate, invalid argument, or unknown target feature |
| `LI-CFG-0002` | Undeclared package feature used or enabled |
| `LI-CFG-0003` | User package redefines a reserved feature name |
| `LI-CFG-0004` | Unknown target triple or missing/mismatched target description |
| `LI-CONC-0001` | Target lacks the requested atomic width |
| `LI-CONC-0002` | Atomic memory ordering incompatible with the operation |
| `LI-CONC-0003` | Compare-exchange failure ordering stronger than success or Release-class |
| `LI-CTFE-0001` | Compile-time evaluation exceeds step, memory, or recursion limits |
| `LI-CTFE-0002` | Compile-time evaluation performs a forbidden operation |
| `LI-CTFE-0003` | Compile-time evaluation reads uninitialized memory, goes out of bounds, or produces an invalid value |
| `LI-ENC-0001` | Text encoding error (UTF-8 or interior NUL) |
| `LI-ERR-0001` | Exception syntax used without exception support enabled |
| `LI-FFI-0001` | Unsupported ABI name or calling convention for the target |
| `LI-FFI-0002` | Internal/external symbol or `@link_name`/`@export` conflict |
| `LI-FFI-0003` | FFI-unsafe type directly in an external interface |
| `LI-FFI-0004` | Variadic promotion or use violates ABI rules |
| `LI-FFI-0005` | Unsized struct used in FFI |
| `LI-FFI-0006` | FFI layout size or alignment overflow |
| `LI-FFI-0007` | Unaligned reference to a packed field |
| `LI-FFI-0008` | ABI version or interface description hash mismatch |
| `LI-FFI-0009` | Unknown inline-assembly constraint or unsatisfiable register allocation |
| `LI-FFI-0010` | Dynamic linking or GC/RC-across-FFI restriction violated |
| `LI-FFI-0020` | Panic or exception may unwind across an FFI boundary |
| `LI-LEX-0001` | Invalid UTF-8 sequence |
| `LI-LEX-0002` | Illegal character (including non-leading BOM and illegal characters) |
| `LI-LEX-0003` | Unterminated block comment |
| `LI-LEX-0004` | Unterminated string, character, or raw string literal |
| `LI-LEX-0005` | Malformed numeric literal (leading zero, underscore placement, unknown suffix) |
| `LI-LEX-0006` | Invalid character/byte literal (empty, multiple scalars, non-ASCII byte) |
| `LI-LEX-0007` | Invalid escape sequence (`\x`/`\u{...}` range, NUL in C string, etc.) |
| `LI-LEX-0008` | `$` outside macro definitions and transcriptions |
| `LI-LEX-0099` | Upper bound of the lexical error range (reserved, not a single error) |
| `LI-LINT-0001` | Confusable identifier warning |
| `LI-LINT-0002` | Unreachable pattern arm warning |
| `LI-LINT-0003` | Unused import warning |
| `LI-MACRO-0001` | Declarative macro syntax error or unknown macro |
| `LI-MACRO-0002` | Macro expansion mismatch, recursion limit, or hygiene error |
| `LI-MACRO-0004` | Macro call outside the expression positions allowed in 0.1.0 |
| `LI-MEM-0001` | Infallible allocation failure aborts with a diagnostic |
| `LI-MEM-0020` | Infallible allocation API used on a target without a global allocator |
| `LI-MOD-0001` | External module not found or ambiguous |
| `LI-MOD-0002` | Duplicate module declaration |
| `LI-MOD-0003` | Multiple `init` items in one module |
| `LI-MOD-0004` | Cycle in module `init` dependencies |
| `LI-MOD-0005` | Executable target has no entry function |
| `LI-MOD-0006` | Executable target has multiple entry functions |
| `LI-MOD-0007` | Library target declares an entry or uses an unsupported entry kind |
| `LI-MOD-0008` | Explicit call to an entry function |
| `LI-MOD-0009` | Entry signature does not match the entry kind |
| `LI-NAME-0001` | Undeclared name or illegal path (e.g. `super` in the root module) |
| `LI-NAME-0002` | Two glob imports conflict |
| `LI-NAME-0003` | Explicit import conflicts with an existing name |
| `LI-NAME-0004` | Duplicate item definition in one namespace |
| `LI-NAME-0005` | Package alias conflicts with the current package name or reserved names |
| `LI-OWN-0001` | Assignment to an immutable variable or binding |
| `LI-OWN-0002` | Partial move of a type implementing `Drop` |
| `LI-OWN-0003` | Direct call to `Drop::drop` |
| `LI-PANIC-0001` | Arithmetic overflow panic |
| `LI-PANIC-0002` | Division by zero or `MIN % -1` panic |
| `LI-PANIC-0003` | Negative shift amount panic |
| `LI-PANIC-0004` | String/slice index out of bounds panic |
| `LI-PANIC-0005` | Invalid slice bounds or non-character boundary panic |
| `LI-PARSE-0001` | Missing expected token |
| `LI-PARSE-0002` | Expected expression or empty statement |
| `LI-PARSE-0003` | Missing name or explicit visibility |
| `LI-PARSE-0004` | Missing semicolon |
| `LI-PARSE-0005` | Integer literal overflows 64 bits |
| `LI-PARSE-0006` | Malformed attribute syntax |
| `LI-PARSE-0007` | Attribute unsupported in the M1 pilot |
| `LI-PARSE-0008` | Invalid visibility argument (expected `pkg` or `super`) |
| `LI-PARSE-0009` | Item kind unsupported in the M1 pilot |
| `LI-PARSE-0010` | Type unsupported in the M1 pilot |
| `LI-PARSE-0011` | `else if` unsupported in the M1 pilot |
| `LI-PARSE-0012` | Generics or `where` clause unsupported in the M1 pilot |
| `LI-PARSE-0013` | Modifiers, `throws`, or body-less functions unsupported in the M1 pilot |
| `LI-PROC-0001` | Incompatible procedural-macro protocol version |
| `LI-PROC-0002` | Non-deterministic procedural macro attempted cache hit |
| `LI-PROC-0003` | Procedural macro crashed, timed out, violated protocol, or returned invalid tokens |
| `LI-REFL-0001` | Reflection or type metadata use violates restrictions |
| `LI-SERDE-0001` | Serialization derived/implemented for an unsupported type |
| `LI-SERDE-0002` | Deserialization input exceeds depth, count, length, or byte limits |
| `LI-SERDE-0003` | Deserialization would produce an invalid invariant value |
| `LI-TARGET-0003` | Target mandates `panic=abort` but the profile requires unwinding |
| `LI-TRAIT-0001` | Orphan rule violation |
| `LI-TRAIT-0002` | Overlapping trait implementations |
| `LI-TYPE-0001` | Type mismatch |
| `LI-TYPE-0002` | Call argument count or type mismatch |
| `LI-TYPE-0003` | Function may fall off the end without returning a value |
| `LI-TYPE-0004` | Assignment target is not a variable |
| `LI-TYPE-0005` | Too many local variables for the pilot limit |
| `LI-TYPE-0006` | `break`/`continue` outside a loop |
| `LI-TYPE-0010` | Literal out of range for the target type |
| `LI-TYPE-0011` | Integer/boolean misuse or missing type annotation |
| `LI-TYPE-0020` | Type cannot be uniquely determined |
| `LI-TYPE-0021` | `_` in a disallowed signature or field position |
| `LI-TYPE-0030` | Ambiguous constraint resolution (multiple candidate impls) |
| `LI-TYPE-0031` | No candidate impl satisfies the constraint |
| `LI-TYPE-0040` | `dyn Trait` object-safety violation |
| `LI-TYPE-0050` | Non-exhaustive `match` |
| `LI-TYPE-0060` | Ill-formed type (lifetime, bounds, `Sized`, etc.) |
| `LI-TYPE-0061` | Integer `as bool` is forbidden |
| `LI-TYPE-0062` | Target lacks the requested floating-point type |
| `LI-TYPE-0063` | Redefining a reserved standard-library type name in the root namespace |
| `LI-TYPE-0070` | Borrow/ownership type-check failure |
| `LI-TYPE-0071` | Trait bound or associated type not satisfied |
| `LI-TYPE-0072` | Cross-memory-mode implicit conversion (Gc/Rc/Arc handle) |
| `LI-VIS-0001` | Access to a private/invisible item |
| `LI-VIS-0002` | Access to an invisible field |
| `LI-VIS-0003` | Re-export attempts to expose a private item |
| `LI-MANIFEST-0001` | Manifest TOML syntax error |
| `LI-MANIFEST-0002` | Unknown key or table in manifest |
| `LI-MANIFEST-0003` | Invalid manifest value or type |
| `LI-MANIFEST-0004` | Manifest path escape or missing target file |
| `LI-PERM-0001` | Permission denied or capability not declared (registered in M8) |
| `LI-LOCK-0001` | Lockfile parse or version error (registered in M9) |
| `LI-LOCK-0002` | Lockfile disagrees with manifest (registered in M9) |
| `LI-LOCK-0003` | Checksum, signature, or target description hash mismatch (registered in M9) |
| `LI-UNSAFE-0001` | Dereferencing a raw pointer outside an `unsafe` block |
