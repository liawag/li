# li Documentation

English | [简体中文](README.zh-CN.md)

This tree contains the specification, architecture notes, development guide, benchmark methods, architecture decision records (ADRs), and terminology for the li project. All documents are maintained as Chinese/English pairs in the same directory.

## 1. Directory Map

| Directory | Content | Entry point |
|---|---|---|
| `guide/` | Practical syntax guide for the currently implemented language subset | [guide/README.md](guide/README.md) |
| `specification/` | Normative language, library, linker, diagnostics, permissions, manifest, target, domain, and bilingual specifications | [specification/README.md](specification/README.md) |
| `architecture/` | Compiler pipeline, module boundaries, data flow, ABI and memory model references, implementation boundaries | [architecture/README.md](architecture/README.md) |
| `development/` | Build, test, debug, release, versioning, CI, and release gates | [development/README.md](development/README.md) |
| `benchmarks/` | Benchmark environment, reproducible measurement methods, threshold status | [benchmarks/README.md](benchmarks/README.md) |
| `adr/` | Architecture decision records | [adr/README.md](adr/README.md) |
| `glossary/` | Terms and clause-ID conventions | [glossary/README.md](glossary/README.md) |

## 2. Reading Order

1. Read the [glossary](glossary/README.md) for terminology and RFC 2119 conventions.
2. Read the [architecture overview](architecture/README.md) for the compiler structure and current implementation boundary.
3. Read the [language specification](specification/language/README.md) and the module relevant to your work from [specification/README.md](specification/README.md).
4. Read the [development guide](development/README.md) and [gates](development/gates.en.md) before changing build, test, or release behavior.
5. Read the [benchmark specification](benchmarks/README.md) before publishing performance numbers.

## 3. Validation Commands

| Command | What it checks |
|---|---|
| `python3 scripts/check_docs.py` | Pairing, relative links, heading structure, forbidden wording, and registration of cited error codes |
| `<build>/li bilingual-check --root .` | Paired files, keyword tables, error-code registries, CLI help, and public API doc comments |
| `<build>/li site --check` | Documentation links and bilingual page pairing used by the generated site |

## 4. Document Rules

- Every document is plain Markdown without YAML metadata; naming is `README.md`/`README.zh-CN.md` or `<name>.en.md`/`<name>.zh-CN.md`; `README.en.md` is not used.
- Paired files keep matching heading levels, clause IDs, error codes, commands, and numbers; translations may differ in wording but not in contract.
- Measured values include the machine, command, sample, and statistic; unmeasured thresholds are marked `TBD（缺少测量依据）`.
- Link and wording checks run in the repository CI workflow; see [development/README.md](development/README.md).
