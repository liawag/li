---
title: Object File Format and Linker Specification
document_id: LI-SPEC-LINKER-001
status: frozen
milestone: M4
spec_version: 0.5.0
normative: true
language: en
---

# Object File Format and Linker Specification

English | [简体中文](README.zh-CN.md)

## 1. Purpose and Non-Goals

This specification freezes the self-built object file format `LIOBJ1`, deterministic link rules, static ELF64 image layout, and startup-code/minimal-runtime contract used by the M4 first native backend (`x86_64-unknown-linux-gnu`). When M6 extends to other Tier 1 targets it **MUST** reuse this specification or extend it with an explicit version; system assemblers, C compilers, and system linkers **MUST NOT** substitute for it.

The terms **MUST / MUST NOT / SHOULD / MAY** are interpreted per RFC 2119 and `AGENTS.md` R9. All multi-byte integers are little-endian.

### 1.1 Scope

- Defines the `LIOBJ1` byte layout and validation invariants, linker input processing and symbol-resolution rules, static ELF64 output layout, symbol/byte/relocation contracts of the startup and minimal-runtime objects, and the generation path and capability boundary.
- Applies to the M4 native generation path for `x86_64-unknown-linux-gnu` and retains the `arch = 2` and `AARCH64_CALL26` relocation definitions for AArch64.
- Paragraphs marked "non-normative" (非规范说明) add no requirements; normative clauses are expressed with **MUST / MUST NOT / SHOULD / MAY**.

### 1.2 Non-Goals

- Does not define lowering rules from the high-level language to IR (see the language specification and the M1 subset contract).
- Does not define dynamic linking, section header tables, debug-information formats, or system-library linking (this specification explicitly emits none of these).
- Does not define target-specific instruction encodings for M6 targets (defined by later extension specifications).

### 1.3 Audience

Backend and code-generation implementers, object-format codec implementers, linker implementers, minimal-runtime implementers, test and audit personnel, and specification reviewers.

### 1.4 Terminology

| Chinese | English | Meaning |
|---|---|---|
| 目标文件 | object file | Input/output object in `LIOBJ1` format containing a header, `.text`, symbol records, and relocation records. |
| `.text` | `.text` | Byte sequence of code in the object file. |
| 符号记录 | symbol record | Record describing name, binding, section, and offset. |
| 重定位记录 | relocation record | Record describing the field offset to patch, target symbol, kind, and addend. |
| 局部符号 | local symbol | `binding = 0` (LOCAL), visible only within its defining object. |
| 全局符号 | global symbol | `binding = 1` (GLOBAL), participating in cross-object resolution. |
| 未定义导入 | undefined import | Symbol with `section = -1` (UNDEFINED). |
| 加数 | addend | `A` in the relocation computation. |
| 符号地址 / 字段地址 | `S` / `P` | Target symbol virtual address / relocation-field virtual address. |
| 合并代码区 | merged code area | Contiguous code area formed by merging `.text` in input-object order. |
| 链接基址 | `LINK_BASE` | Virtual address `0x400000` to which file offset 0 maps. |
| 入口符号 | entry symbol | Global defined symbol written to `e_entry`. |
| 启动对象 | startup object | Object exporting `_start` and importing the entry function and `li_rt_exit`. |
| 最小运行时 | minimal runtime | Object exporting `li_rt_exit` and wrapping the `exit_group` syscall. |

- **REQ-LINK-01**: The normative requirements of this document are the items carrying `REQ-`, `ERR-`, or `BENCH-` identifiers in §3–§8; examples and "Note (non-normative)" blocks add no requirements.
- **REQ-LINK-02**: This document **MUST NOT** be read as granting permissions beyond §6; where documents conflict, ownership is decided per §2.2 of the [glossary](../glossary/README.md).

## 2. Terminology

### 2.1 Normative Language and Terms

Terminology follows the [glossary](../glossary/README.md); `MUST`, `MUST NOT`, `SHOULD`, and `MAY` are interpreted per §2.1 of that document, and module-specific terms are glossed in the other language at first use.

### 2.2 Related Specifications

- Language specification 08 (FFI, ABI, and system boundaries): [`docs/language/08-ffi.md`](../language/08-ffi.en.md)
- Permission model (`fs.read`/`fs.write` and generation-path capability boundary): [`docs/permissions/README.md`](../permissions/README.md)
- Acceptance gates (M4 and M6): [`docs/gates/README.md`](../gates/README.md)
- Platform and architecture Tier matrix: [`docs/targets/README.md`](../targets/README.md)
- Diagnostics and error codes: [`docs/diagnostics/README.md`](../diagnostics/README.md), [`docs/diagnostics/codes.en.md.md`](../diagnostics/codes.en.md)
- Manifest and lockfile (target description hash, permission summaries): [`docs/manifest/README.md`](../manifest/README.md)

## 3. Interface Contract

This chapter is the interface contract. Each subsection is one numbered clause `REQ-LINK-NN`; identifiers correspond one-to-one with the Chinese version. The tables, code blocks, and rule lists inside a subsection belong to that clause.

### 3.1 LIOBJ1 Object File Format (REQ-LINK-10, formerly §2)

#### §2.1 Overall Layout

The header is followed by `text_size` bytes of `.text`, `symbol_count` symbol records, and `reloc_count` relocation records. The file **MUST** end exactly after the last record; truncation, trailing bytes, invalid fields, or out-of-range indices **MUST** be rejected.

| Region | Size | Start position |
|---|---|---|
| Header | 32 bytes | File offset 0 |
| `.text` | `text_size` bytes | Immediately after the header (offset 32) |
| Symbol records | `symbol_count` records, variable length (`name_len` + name bytes + fixed fields) | Immediately after `.text` |
| Relocation records | `reloc_count` records, 16 bytes each | Immediately after symbol records |
| End of file | End of last record | No truncation or trailing bytes |

#### §2.2 Header (32 bytes)

| Offset | Width | Field | Constraint |
|---|---|---|---|
| 0 | 8 | `magic` | Fixed bytes `4C 49 4F 42 4A 31 00 00` (`LIOBJ1\0\0`) |
| 8 | 4 | `version` | **MUST** be `1` |
| 12 | 4 | `arch` | `1` = x86_64, `2` = AArch64; other values are invalid |
| 16 | 4 | `text_size` | Number of `.text` bytes |
| 20 | 4 | `symbol_count` | Number of symbols |
| 24 | 4 | `reloc_count` | Number of relocations |
| 28 | 4 | `reserved` | **MUST** be `0` |

All multi-byte fields are little-endian as stated in the Abstract.

#### §2.3 Symbol Records

A symbol record consists of `name_len: u32`, `name_len` bytes of symbol name (no NUL required), `binding: u32`, `section: i32`, and `offset: u32`.

| Order | Field | Width | Meaning and constraint |
|---|---|---|---|
| 1 | `name_len` | `u32` | Number of symbol-name bytes that follow. |
| 2 | `name` | `name_len` bytes | Symbol name, no NUL terminator required. |
| 3 | `binding` | `u32` | May only be `0` (local, LOCAL) or `1` (global, GLOBAL). |
| 4 | `section` | `i32` | May only be `0` (`.text`) or `-1` (undefined import, UNDEFINED). |
| 5 | `offset` | `u32` | `.text` defined symbols **MUST** satisfy `offset < text_size`; undefined symbol `offset` does not participate in resolution. |

- `binding` may only be `0` (local, LOCAL) or `1` (global, GLOBAL). Local symbols are visible only within their defining object; global symbols participate in cross-object resolution.
- `section` may only be `0` (`.text`) or `-1` (undefined import, UNDEFINED).
- A symbol defined in `.text` **MUST** satisfy `offset < text_size`; encoding, decoding, and linking **MUST** reject a defined symbol with `offset == text_size` or greater.
- The `offset` of an undefined symbol does not participate in link resolution (the implementation writes `0`).

#### §2.4 Relocation Records (16 bytes)

A relocation record consists of `offset: u32`, `symbol: u32`, `kind: u32`, and `addend: i32`.

| Order | Field | Width | Meaning and constraint |
|---|---|---|---|
| 1 | `offset` | `u32` | Byte offset of the field to patch in `.text`; **MUST** satisfy `offset + 4 <= text_size`. |
| 2 | `symbol` | `u32` | Target symbol index; **MUST** be less than `symbol_count`. |
| 3 | `kind` | `u32` | `1` = `X86_64_PC32`, `2` = `AARCH64_CALL26`. |
| 4 | `addend` | `i32` | Addend `A` in the computation. |

- `offset` is the byte offset of the relocation field in `.text` and **MUST** satisfy `offset + 4 <= text_size` (equivalently, checking `offset <= text_size` and `text_size - offset >= 4` without unsigned overflow).
- `symbol` **MUST** be less than `symbol_count`.
- `kind = 1` is `X86_64_PC32`, writing the signed 32-bit result `S + A - P` into the 4-byte field; `kind = 2` is `AARCH64_CALL26`, writing the signed 26-bit immediate `(S + A - P) >> 2` into the 4-byte instruction. `S` is the target symbol virtual address, `A` is `addend`, and `P` is the relocation-field virtual address.
- The relocation kind **MUST** match the object architecture: x86_64 objects allow only `X86_64_PC32`, and AArch64 objects allow only `AARCH64_CALL26`.
- Linking **MUST** reject an `X86_64_PC32` result outside `INT32_MIN..INT32_MAX`, and an `AARCH64_CALL26` result that is not 4-byte aligned or outside `[-2^27, 2^27-4]`.

| `kind` | Name | Required architecture | Value written | Rejection condition |
|---|---|---|---|---|
| `1` | `X86_64_PC32` | x86_64 | Signed 32-bit `S + A - P` in the 4-byte field | Result outside `INT32_MIN..INT32_MAX` |
| `2` | `AARCH64_CALL26` | AArch64 | Signed 26-bit immediate `(S + A - P) >> 2` in the 4-byte instruction | Result not 4-byte aligned or outside `[-2^27, 2^27-4]` |

### 3.2 Deterministic Linking Rules (REQ-LINK-11, formerly §3)

#### §3.1 Input Processing and Code-Area Merge

1. The linker processes inputs in the object order supplied by the caller; objects **MUST NOT** be null, and all objects **MUST** share one supported architecture. Null object pointers and missing `.text`/symbol/relocation backing storage **MUST** be rejected.
2. Each object's `.text` is placed in sequence into the merged code area, aligned up to 16 bytes at its start, with zero-filled gaps. The merged code area starts at file and virtual offset `0x1000`.

#### §3.2 Symbol Resolution

- A symbol defined in an object's `.text` resolves to that position in the same object after merging (both local and global definitions first use the local definition).
- An undefined global symbol is looked up by name among global defined symbols in all input objects; a unique definition is required. Undefined local symbols, missing definitions, and duplicate global definitions **MUST** be rejected.
- The entry symbol **MUST** be a global defined symbol; the linker sets the ELF entry to its virtual address. M4 `li build` fixes the entry to `_start` in the startup object.

#### §3.3 Determinism

- Linking **MUST** be deterministic: the same input object sequence and entry produce a byte-identical image; the linker **MUST NOT** read environment variables, clocks, randomness, filesystem ordering, or invoke an external linker.

#### §3.4 Failure Atomicity

- On failure the linker **MUST NOT** write a partial executable image; failure is returned to the caller and reported by the CLI.

### 3.3 Static ELF64 Image Layout (REQ-LINK-12, formerly §4)

The file is a static little-endian ELF64 `ET_EXEC`; `e_machine = 62` for `x86_64` and `e_machine = 183` for `AArch64`; `e_entry` is the entry symbol's virtual address.

| Parameter | Value/constraint |
|---|---|
| File type | Static little-endian ELF64 `ET_EXEC` |
| `e_machine` | `62` for x86_64; `183` for AArch64 |
| `e_entry` | Virtual address of the entry symbol |
| Program-header count and type | Exactly one `PT_LOAD` |
| `PT_LOAD` flags | `PF_R \| PF_X` |
| Mapping of file offset 0 | Virtual address `LINK_BASE = 0x400000` |
| `p_filesz` / `p_memsz` | Both equal the total image size |
| `p_align` | `0x1000` |
| ELF header size | 64 bytes |
| Program header size | 56 bytes |
| Section header table | None (`e_shoff = 0`, `e_shnum = 0`) |
| Dynamic linking information | None |
| Code-area start virtual address | `0x401000` (first byte is the first byte of the startup object's `.text`) |
| Output file mode (POSIX) | `0755` (set by `li build`) |

- There is exactly one `PT_LOAD` program header with flags `PF_R | PF_X`; file offset `0` maps to virtual address `LINK_BASE = 0x400000`, `p_filesz = p_memsz =` total image size, and `p_align = 0x1000`.
- The ELF header is 64 bytes and the program header is 56 bytes; bytes between the end of the headers and the `0x1000` code area are zero-filled. The image contains no section header table (`e_shoff = 0`, `e_shnum = 0`) and no dynamic linking information.
- The code area starts at virtual address `0x401000`, whose first byte is the first byte of the startup object's `.text`. On POSIX, `li build` sets the output file mode to `0755`.

| File offset | Virtual address | Content |
|---|---|---|
| `0` | `0x400000` | ELF header (64 bytes) and program header (56 bytes) |
| End of headers to `0xFFF` | Offset from `LINK_BASE` | Zero-filled |
| `0x1000` | `0x401000` | Start of merged code area |

### 3.4 Startup Code and Minimal Runtime (REQ-LINK-13, formerly §5)

#### §5.1 Symbol Contract

| Object | Symbol | Binding and section | `.text` offset | Role |
|---|---|---|---|---|
| Startup object | `_start` | Global, `.text` | `0` | Exported; linker entry symbol |
| Startup object | Entry function name | Undefined global symbol | — | Called by startup code |
| Startup object | `li_rt_exit` | Undefined global symbol | — | Called by startup code |
| Minimal runtime object | `li_rt_exit` | Global, `.text` | `0` | Exported; wraps `exit_group` |

The startup object exports the global symbol `_start` (`.text` offset 0) and declares undefined global symbols: the entry function name and `li_rt_exit`.

#### §5.2 x86_64 Startup-Code Bytes

| `.text` offset | Bytes/instruction | Note |
|---|---|---|
| 0–1 | `31 ED` (`xor ebp, ebp`) | First instruction of startup code |
| 2–6 | `call rel32` entry function | Relocation at offset 3, `X86_64_PC32`, `addend = -4` |
| 7–8 | `89 C7` (`mov edi, eax`) | Moves the entry return value as the exit code |
| 9–13 | `call rel32` `li_rt_exit` | Relocation at offset 10, `X86_64_PC32`, `addend = -4` |
| 14–15 | `0F 0B` (`ud2`) | Unreachable trap |

The exact byte sequence is: `xor ebp, ebp` (`31 ED`); `call rel32` entry function (relocation at offset 3, `X86_64_PC32`, `addend = -4`); `mov edi, eax` (`89 C7`, moving the entry return value as the exit code); `call rel32 li_rt_exit` (relocation at offset 10, `X86_64_PC32`, `addend = -4`); `ud2` (`0F 0B`, unreachable trap).

#### §5.3 Minimal-Runtime Bytes

| `.text` offset | Bytes/instruction | Note |
|---|---|---|
| 0–4 | `B8 E7 00 00 00` (`mov eax, 231`) | Syscall number `231` (`exit_group`) |
| 5–6 | `0F 05` (`syscall`) | Executes `exit_group` |
| 7–8 | `0F 0B` (`ud2`) | Syscall does not return; if it returned, execution would fall into the trap |

The minimal runtime object exports the global symbol `li_rt_exit` (`.text` offset 0), wrapping the Linux x86_64 `exit_group` syscall: `mov eax, 231` (`B8 E7 00 00 00`), `syscall` (`0F 05`), `ud2` (`0F 0B`). The syscall does not return; if it returned, execution would fall into the trap.

#### §5.4 Entry Return Value and Syscall Scope

- The entry function takes no parameters per frontend contract; its `i32` return value is passed to `li_rt_exit` through EAX and takes effect per Linux process-exit semantics.
- The only syscall used by M4-generated programs is the minimal runtime's `exit_group` wrapper; no libc, dynamic loader, or system library is linked.

### 3.5 Generation Path and Capability Boundary (REQ-LINK-14, formerly §6)

- The `li build` generation path **MUST** be: lex/parse/semantic checks → M1-subset IR → self-built x86_64 object → self-built startup object and minimal runtime object → self-built linker → write ELF. It **MUST NOT** invoke a system C compiler, assembler, system linker, or external process, and **MUST NOT** rely on `PATH` to locate tools.
- M2 syntax or types outside the M1 IR subset **MUST** fail explicitly (exit code 2, reporting `IR lowering unsupported`) and **MUST NOT** silently emit a wrong artifact; code generation or link failure exits with code 2.
- The generation path adds no external capabilities: it only reads the source file and writes the output file (`fs.read`/`fs.write`), does not spawn processes (`proc.spawn`), access the network, or read environment variables/clocks/randomness. Object encoding/decoding and linking are in memory; the `LIOBJ1` byte-stream codec provides an auditable object-format boundary covered by unit tests.

Generation-path diagram (non-normative):

```text
source file
  -> lex/parse/semantic checks
  -> M1-subset IR
  -> self-built x86_64 object (LIOBJ1)
  -> self-built startup object + minimal runtime object (LIOBJ1)
  -> self-built linker (in memory)
  -> static ELF64 image
```

### 3.6 Versioning and Extension (REQ-LINK-15, formerly §8)

- The `version` field of `LIOBJ1` **MUST** be `1`; the `arch` field accepts only `1` (x86_64) and `2` (AArch64), with other values invalid (see §2.2).
- When M6 extends to other Tier 1 targets it **MUST** reuse this specification or extend it with an explicit version; the `LIOBJ1` version field and object-format extension rules are updated accordingly, and system assemblers, C compilers, or system linkers **MUST NOT** substitute for it.
- This specification retains the `AARCH64_CALL26` relocation definition for AArch64 objects; x86_64 objects allow only `X86_64_PC32`.

## 4. Process

This chapter describes the process for applying this specification and adds no semantic rules.

1. Read LIOBJ1 object files and validate headers, symbols, and relocation tables.
2. Merge code sections and resolve symbols in the order of §3.1.
3. Emit the static ELF64 image per §4, including startup code and minimal runtime.
4. Verify determinism (same input, same bytes) and failure atomicity.

- **REQ-LINK-40**: An implementation **MUST** apply this specification in the order above; failure at any step **MUST NOT** produce a build artifact that is subject to acceptance.

## 5. Error Codes

- **ERR-LINK-01**: The error behavior listed here **MUST** be reported with the stable error code shown in §5 or registered in the [error-code registry](../diagnostics/codes.en.md); unregistered codes **MUST NOT** appear in published builds.

### 5.1 Failure Modes and Error Behavior (ERR-LINK-01, formerly §7)

The table below summarizes the rejection and failure behavior defined by this specification; the normative text in §2–§6 governs.

| Failure condition | Required behavior |
|---|---|
| Null object, null object pointer, or missing `.text`/symbol/relocation backing storage | Reject linking |
| Object architecture mismatch (`arch` not `1`/`2`, or objects disagree) | Reject linking |
| File truncation, trailing bytes, invalid header fields (`magic`/`version`/`reserved`), or out-of-range indices | Reject decoding/validation |
| Defined symbol with `offset >= text_size` | Reject in encoding, decoding, and linking |
| Relocation `offset + 4 > text_size`, `symbol >= symbol_count`, or `kind` mismatching object architecture | Reject |
| `X86_64_PC32` result outside `INT32_MIN..INT32_MAX` | Reject linking |
| `AARCH64_CALL26` result not 4-byte aligned or outside `[-2^27, 2^27-4]` | Reject linking |
| Undefined local symbol, missing required definition, duplicate global definition | Reject linking |
| Entry symbol not a global defined symbol | Reject linking |
| Link failure | Do not write a partial executable image; return failure to the caller and report via CLI |
| Program outside the M1 IR subset | Exit code 2, report `IR lowering unsupported`, do not silently emit a wrong artifact |
| Code generation or link failure | Exit code 2 |

## 6. Permissions

This module defines no runtime capabilities and adds no permission kinds.

- **REQ-LINK-60**: No clause of this document **MUST** be read as granting file, network, process, or environment access; grant, declaration, and enforcement of permissions follow the [permission model](../permissions/README.md).

## 7. Quantitative Metrics

| Metric | Target | Measurement method | Sample | Counting rule | Fallback |
|---|---|---|---|---|---|
| Paired clauses and headings | Clause ID sets equal across languages; heading depth sequences identical | Run the check script in §9 | All documents | Exact counts; any miss fails | Any mismatch fails the gate |
| Error-code citations | Every cited code is registered | Run the check script in §9 | All error codes | Exact counts | Any unregistered code fails the gate |
| Performance thresholds | None in this document | Given by `BENCH-*` clauses of the [benchmark specification](../benchmarks/README.md) | Per benchmark spec | Per benchmark spec | Unmeasured claims MUST NOT be reported as passing |

- **BENCH-LINK-01**: This document has 11 clauses and 6 contract subsections; the counts **MUST** be equal in both languages. Measured by the §9 script over all documents; fallback is failure on unequal counts.

## 8. Compatibility and Versions

- This document is frozen at M0 (`spec_version: 0.1.0`, status `frozen`); semantic changes are introduced only by a new edition, with a deprecation warning at least one edition in advance.
- Error codes and error behavior are stable before 1.0.0; adding or changing a code **MUST** update the [error-code registry](../diagnostics/codes.en.md) and stay paired across languages.
- **REQ-LINK-80**: Version changes **MUST** record evidence per the [gate specification](../gates/README.md); a target not declared in the target matrix **MUST NOT** be claimed as supported.

## 9. Acceptance Cases

| Case | Type | Test | Pass criterion |
|---|---|---|---|
| AC-LINK-01 | Automated script | Run the §9 script to compare clause IDs, acceptance-case IDs, and heading depth sequences across languages | Prints `ok=True` |
| AC-LINK-02 | Explicit test item | Linking the same input twice yields byte-identical output; malformed object files are rejected with the §7 codes and no artifact is written | All cases pass with no unexpected failure |
| AC-LINK-03 | Automated script | Check every error code cited in the body is registered | 0 unregistered codes |

### 9.1 Verification focus

- Object-format unit tests **should** at least cover: `LIOBJ1` round-trip encoding/decoding; rejection of invalid header fields (`magic`/`version`/`arch`/`reserved`); rejection of truncation and trailing bytes; symbol-record `binding`/`section`/`offset` constraints; relocation offset, symbol index, kind, and architecture-matching constraints.
- Linker tests **should** cover: rejection paths for null objects, architecture mismatch, duplicate global definitions, missing definitions, undefined local symbols, and non-global-defined entry symbols; 16-byte-aligned merge in input order with zero fill; `X86_64_PC32` overflow and `AARCH64_CALL26` alignment/range rejection.
- Artifact tests **should** verify the static ELF64 `ET_EXEC` layout: `e_machine`, `e_entry`, one `PT_LOAD` (`PF_R | PF_X`), `LINK_BASE = 0x400000`, `p_align = 0x1000`, code-area start `0x401000`, no section header table or dynamic linking information, and POSIX mode `0755`.
- Runtime tests **should** cover exact bytes, symbols, and relocations of the startup object and minimal runtime object, and verify that the entry return code takes effect as the process exit code using only the `exit_group` syscall.
- Generation-path tests **should** confirm no external tools are invoked, no `PATH` lookup is needed, no process is spawned, and out-of-subset programs exit with code 2 reporting `IR lowering unsupported`.
- Determinism tests **should** link repeatedly with the same input object sequence and entry and compare output images byte for byte.

### 9.2 Appendix A: Normative Invariant Audit Checklist (Non-Normative)

This table only restates the normative invariants of §2–§6 for item-by-item auditing; the normative text governs if there is any conflict.

| Audit item | Clause | Expected result |
|---|---|---|
| Header `magic` equals `4C 49 4F 42 4A 31 00 00` | §2.2 | Otherwise reject |
| `version = 1`, `reserved = 0` | §2.2 | Otherwise reject |
| `arch` is `1` or `2` and all input objects agree | §2.2, §3.1 | Otherwise reject |
| File ends exactly at the end of the last record | §2.1 | Reject truncation or trailing bytes |
| `binding` is `0` or `1`; `section` is `0` or `-1` | §2.3 | Otherwise reject |
| Defined symbol `offset < text_size` (including rejecting `offset == text_size`) | §2.3 | Reject out-of-range in encoding/decoding/linking |
| Undefined symbol `offset` does not participate in resolution (implementation writes `0`) | §2.3 | Linking ignores its offset |
| Relocation `offset + 4 <= text_size` (overflow-safe check) | §2.4 | Otherwise reject |
| Relocation `symbol < symbol_count` | §2.4 | Otherwise reject |
| Relocation `kind` matches object architecture | §2.4 | Otherwise reject |
| `X86_64_PC32` writes signed 32-bit `S + A - P` | §2.4 | Reject outside `INT32_MIN..INT32_MAX` |
| `AARCH64_CALL26` writes 26-bit signed `(S + A - P) >> 2` | §2.4 | Reject if not 4-byte aligned or outside `[-2^27, 2^27-4]` |
| Inputs processed in caller object order, object starts aligned to 16 bytes, gaps zero-filled | §3.1 | Merged code area starts at `0x1000` |
| Undefined global symbols uniquely resolved; undefined local/missing definition/duplicate global rejected | §3.2 | Otherwise reject |
| Entry symbol is a global defined symbol; M4 `li build` entry is `_start` | §3.2 | Otherwise reject |
| Same inputs and entry produce byte-identical image; no env/clock/randomness/filesystem-order reads | §3.3 | Reproducible |
| Link failure writes no partial image | §3.4 | No partial artifact |
| Static ELF64 `ET_EXEC`, `e_machine`, `e_entry`, and single `PT_LOAD` | §4 | Matches layout table |
| Zero fill from end of headers to `0x1000`; no section header table or dynamic linking info | §4 | Matches layout table |
| First code-area byte is first byte of startup object's `.text`; POSIX mode `0755` | §4 | Consistent |
| Symbols, bytes, and relocations of startup and minimal runtime objects | §5 | Match the §5 tables |
| Generation path invokes no external tools and needs no `PATH`; out-of-subset exits 2 | §6 | Consistent |

### 9.3 Acceptance check script

```sh
python3 - <<'PY'
import re, sys
en = open('docs/linker/README.md', encoding='utf-8').read()
zh = open('docs/linker/README.zh-CN.md', encoding='utf-8').read()
def ids(t, p):
    return sorted(set(re.findall(p + r'-\d+', t)))
def heads(t):
    d, f = [], False
    for l in t.splitlines():
        if l.startswith('```'):
            f = not f
            continue
        if not f:
            m = re.match(r'^(#{1,6})\s', l)
            if m:
                d.append(len(m.group(1)))
    return d
rc = 'REQ-LINK'
ac = 'AC-LINK'
ok = (ids(en, rc) == ids(zh, rc) and len(ids(en, rc)) == 11
      and ids(en, ac) == ids(zh, ac)
      and heads(en) == heads(zh))
print(f"req={len(ids(en, rc))}/{len(ids(zh, rc))} ac={len(ids(en, ac))}/{len(ids(zh, ac))} "
      f"heads={len(heads(en))}/{len(heads(zh))} ok={ok}")
sys.exit(0 if ok else 1)
PY
```
