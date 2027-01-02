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

## 1. Scope

This specification freezes the self-built object file format `LIOBJ1`, deterministic link rules, static ELF64 image layout, and startup-code/minimal-runtime contract used by the M4 first native backend (`x86_64-unknown-linux-gnu`). When M6 extends to other Tier 1 targets it **MUST** reuse this specification or extend it with an explicit version; system assemblers, C compilers, and system linkers must not substitute for it.

The terms **MUST / MUST NOT / SHOULD / MAY** are interpreted per RFC 2119 and `AGENTS.md` R9. All multi-byte integers are little-endian.

## 2. LIOBJ1 Object File Format

### 2.1 Header (32 bytes)

| Offset | Width | Field | Constraint |
|---|---|---|---|
| 0 | 8 | `magic` | Fixed bytes `4C 49 4F 42 4A 31 00 00` (`LIOBJ1\0\0`) |
| 8 | 4 | `version` | MUST be `1` |
| 12 | 4 | `arch` | `1` = x86_64, `2` = AArch64; other values are invalid |
| 16 | 4 | `text_size` | Number of `.text` bytes |
| 20 | 4 | `symbol_count` | Number of symbols |
| 24 | 4 | `reloc_count` | Number of relocations |
| 28 | 4 | `reserved` | MUST be `0` |

The header is followed by `text_size` bytes of `.text`, `symbol_count` symbol records, and `reloc_count` relocation records. The file must end exactly after the last record; truncation, trailing bytes, invalid fields, or out-of-range indices **MUST** be rejected.

### 2.2 Symbol Records

A symbol record consists of `name_len: u32`, `name_len` bytes of symbol name (no NUL required), `binding: u32`, `section: i32`, and `offset: u32`.

- `binding` may only be `0` (local, LOCAL) or `1` (global, GLOBAL). Local symbols are visible only within their defining object; global symbols participate in cross-object resolution.
- `section` may only be `0` (`.text`) or `-1` (undefined import, UNDEFINED).
- A symbol defined in `.text` **MUST** satisfy `offset < text_size`; encoding, decoding, and linking **MUST** reject a defined symbol with `offset == text_size` or greater.
- The `offset` of an undefined symbol does not participate in link resolution (the implementation writes `0`).

### 2.3 Relocation Records (16 bytes)

A relocation record consists of `offset: u32`, `symbol: u32`, `kind: u32`, and `addend: i32`.

- `offset` is the byte offset of the relocation field in `.text` and **MUST** satisfy `offset + 4 <= text_size` (equivalently, checking `offset <= text_size` and `text_size - offset >= 4` without unsigned overflow).
- `symbol` **MUST** be less than `symbol_count`.
- `kind = 1` is `X86_64_PC32`, writing the signed 32-bit result `S + A - P` into the 4-byte field; `kind = 2` is `AARCH64_CALL26`, writing the signed 26-bit immediate `(S + A - P) >> 2` into the 4-byte instruction. `S` is the target symbol virtual address, `A` is `addend`, and `P` is the relocation-field virtual address.
- The relocation kind **MUST** match the object architecture: x86_64 objects allow only `X86_64_PC32`, and AArch64 objects allow only `AARCH64_CALL26`.
- Linking **MUST** reject an `X86_64_PC32` result outside `INT32_MIN..INT32_MAX`, and an `AARCH64_CALL26` result that is not 4-byte aligned or outside `[-2^27, 2^27-4]`.

## 3. Deterministic Linking Rules

1. The linker processes inputs in the object order supplied by the caller; objects **MUST NOT** be null, and all objects **MUST** share one supported architecture. Null object pointers and missing `.text`/symbol/relocation backing storage **MUST** be rejected.
2. Each object's `.text` is placed in sequence into the merged code area, aligned up to 16 bytes at its start, with zero-filled gaps. The merged code area starts at file and virtual offset `0x1000`.
3. Symbol resolution:
   - A symbol defined in an object's `.text` resolves to that position in the same object after merging (both local and global definitions first use the local definition).
   - An undefined global symbol is looked up by name among global defined symbols in all input objects; a unique definition is required. Undefined local symbols, missing definitions, and duplicate global definitions **MUST** be rejected.
   - The entry symbol **MUST** be a global defined symbol; the linker sets the ELF entry to its virtual address. M4 `li build` fixes the entry to `_start` in the startup object.
4. Linking **MUST** be deterministic: the same input object sequence and entry produce a byte-identical image; the linker must not read environment variables, clocks, randomness, filesystem ordering, or invoke an external linker.
5. On failure the linker must not write a partial executable image; failure is returned to the caller and reported by the CLI.

## 4. Static ELF64 Image Layout

- The file is a static little-endian ELF64 `ET_EXEC`; `e_machine = 62` for `x86_64` and `e_machine = 183` for `AArch64`; `e_entry` is the entry symbol's virtual address.
- There is exactly one `PT_LOAD` program header with flags `PF_R | PF_X`; file offset `0` maps to virtual address `LINK_BASE = 0x400000`, `p_filesz = p_memsz =` total image size, and `p_align = 0x1000`.
- The ELF header is 64 bytes and the program header is 56 bytes; bytes between the end of the headers and the `0x1000` code area are zero-filled. The image contains no section header table (`e_shoff = 0`, `e_shnum = 0`) and no dynamic linking information.
- The code area starts at virtual address `0x401000`, whose first byte is the first byte of the startup object's `.text`. On POSIX, `li build` sets the output file mode to `0755`.

## 5. Startup Code and Minimal Runtime

- The startup object exports the global symbol `_start` (`.text` offset 0) and declares undefined global symbols for the entry function name and `li_rt_exit`. The x86_64 startup bytes are: `xor ebp, ebp` (`31 ED`); `call rel32` entry function (relocation at offset 3, `X86_64_PC32`, `addend = -4`); `mov edi, eax` (`89 C7`, moving the entry return value as the exit code); `call rel32 li_rt_exit` (relocation at offset 10, `X86_64_PC32`, `addend = -4`); `ud2` (`0F 0B`, unreachable trap).
- The minimal runtime object exports the global symbol `li_rt_exit` (`.text` offset 0), wrapping the Linux x86_64 `exit_group` syscall: `mov eax, 231` (`B8 E7 00 00 00`), `syscall` (`0F 05`), `ud2` (`0F 0B`). The syscall does not return; if it returned, execution would fall into the trap.
- The entry function takes no parameters per frontend contract; its `i32` return value is passed to `li_rt_exit` through EAX and takes effect per Linux process-exit semantics. The only syscall used by M4-generated programs is the minimal runtime's `exit_group` wrapper; no libc, dynamic loader, or system library is linked.

## 6. Generation Path and Capability Boundary

- The `li build` generation path **MUST** be: lex/parse/semantic checks -> M1-subset IR -> self-built x86_64 object -> self-built startup object and minimal runtime object -> self-built linker -> write ELF. It **MUST NOT** invoke a system C compiler, assembler, system linker, or external process, and must not rely on `PATH` to locate tools.
- M2 syntax or types outside the M1 IR subset **MUST** fail explicitly (exit code 2, reporting `IR lowering unsupported`) and **MUST NOT** silently emit a wrong artifact; code generation or link failure exits with code 2.
- The generation path adds no external capabilities: it only reads the source file and writes the output file (`fs.read`/`fs.write`), does not spawn processes (`proc.spawn`), access the network, read environment variables/clocks/randomness. Object encoding/decoding and linking are in memory; the `LIOBJ1` byte-stream codec provides an auditable object-format boundary covered by unit tests.
