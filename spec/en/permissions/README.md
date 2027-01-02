---
title: Permission Model
document_id: LI-SPEC-PERM-001
status: frozen
milestone: M0
spec_version: 0.1.0
normative: true
language: en
---

# Permission Model

## Abstract

This specification defines the li permission model (权限模型): deny by default, capability-based grants, non-VM isolation, no privilege escalation, together with the capability list, sandbox enforcement, and audit and publication requirements. The model covers the compiler, toolchain, build scripts, procedural macros, package hooks, scripts, plugins, tests, and fuzz targets.

## 1. Scope, Non-Goals, and Audience

### 1.1 Scope

- Defines external-access constraints for untrusted code (procedural macros, build extensions, package hooks, scripts, plugins, fuzz targets, programs under test) and for the compiler/toolchain itself.
- Defines the capability list and its parameter constraints, denial and audit semantics, resource limits, and minimum-device-line requirements.
- This specification uses RFC 2119 terms (**MUST**, **MUST NOT**, **SHOULD**, **MAY**); paragraphs marked "non-normative" (非规范说明) add no requirements.

### 1.2 Non-Goals

- This specification does not replace operating-system privilege control for ordinary processes; process capabilities of normal li programs are described in §3.
- This specification does not define the full manifest-field syntax (see [`spec/manifest/li-toml.md`](../manifest/li-toml.md)) or a specific syscall-filter implementation.

### 1.3 Audience

Compiler and toolchain implementers, sandbox and runtime implementers, package authors and publishers, security auditors, and specification reviewers.

### 1.4 Terminology

| Chinese | English | Meaning |
|---|---|---|
| 能力 | capability | Explicitly granted unit of access to resources such as files, network, processes, environment variables, clocks/randomness, syscalls, or compile-time IO. |
| 能力式权限 | capability-based permission | Grant form consisting of a named capability plus parameter constraints. |
| 默认拒绝 | deny by default | No external access is granted before an explicit capability declaration. |
| 沙箱 | sandbox | Non-VM isolation environment restricting untrusted code via restricted processes, restricted syscalls, and resource limits. |
| 授予 / 拒绝 | grant / denial | Result of allowing or denying a capability request. |
| 审计事件 | audit event | Record of a grant, denial, or limit violation containing capability, target, and result. |
| 资源上限 | resource limit | Limits on CPU, memory, file size, process count, and duration. |
| 虚拟根 | virtual root | Granted-root view used for path resolution inside the sandbox. |
| 构建来源证明 | build provenance | Verifiable record of source, toolchain, options, permissions, unsafe statistics, and artifact hashes. |
| 模糊测试目标 | fuzz target | Test entry taking arbitrary input to find crashes or diagnostic defects; classified as untrusted code. |

## 2. Principles

- **Deny by default**: the compiler, toolchain, build scripts, procedural macros, package hooks, scripts, plugins, and test targets **MUST NOT** access the filesystem, network, processes, environment variables, clocks/randomness, or other external resources without an explicit capability declaration.
- **Capability-based grants**: a permission is a named capability plus parameter constraints (paths, hosts, ports, commands, environment variable names, resource limits), declared in `li.toml` (normal packages) or explicitly granted by the caller (tools/tests/procedural macros); declarations enter the lockfile, build provenance, and audit records.
- **Non-VM isolation**: untrusted code (procedural macros, build extensions, package hooks, scripts, plugins, fuzz targets, programs under test) runs in non-virtual-machine sandboxes — restricted processes, restricted syscalls, resource caps, explicit grants; VMs or bytecode virtual machines are strictly forbidden as sandboxes (`AGENTS.md` R5).
- **No privilege escalation**: child processes/tasks inherit a subset of the parent's permissions; procedural macros, build scripts, and test targets have independent permission sets and are not widened by host-process privileges.

## 3. Capability List

| Capability | Parameter constraints | Description |
|---|---|---|
| `fs.read` | path patterns (package-relative/explicit absolute roots) | Read files and directories; symlink escape and `..` traversal forbidden |
| `fs.write` | path patterns | Write/create/delete; by default only package `target/` or declared output directories |
| `net.connect` | host (optional port/protocol) | Outbound network connections; DNS must not resolve to undeclared hosts |
| `net.listen` | address/port | Listen on ports; off by default |
| `proc.spawn` | executable path/command name and argument patterns | Spawn child processes; no implicit shell |
| `env.read` / `env.write` | variable-name allowlists | Read/set environment variables; empty by default |
| `clock` | none (optional monotonic/wall clock) | Read clocks; forbidden by default in build scripts for reproducibility |
| `random` | none | Obtain randomness; forbidden by default in build scripts without an explicit seed |
| `ffi.dynamic` | library path allowlist | Dynamically load external libraries |
| `inspect` | target types (processes/threads/file descriptors) | Introspection/debugging; scope-limited |
| `resource` | CPU, memory, file size, process count, duration | Resource caps; exceeding terminates with a diagnostic |

- Normal li programs hold the capabilities granted by the OS to their process (determined by the runtime and how the user launches them); mandatory enforcement here focuses on **compile-time and untrusted execution** (build scripts, procedural macros, plugins, package hooks, test runners, fuzz targets).
- Build scripts `build.li`, procedural macros, and package hooks have the empty permission set by default; publications **MUST** show declared permissions and require signer confirmation before publishing.
- The sandbox launcher and manifest permissions currently use the capability names `read`, `write`, `exec`, `network`, and `env`, corresponding to the file-read, file-write, process-spawn, network-access, and environment-variable capability classes in the table above; the table fields of `[permissions]` and `[permissions.build]` map one-to-one to them (see [`spec/manifest/li-toml.md`](../manifest/li-toml.md)).

## 4. Enforcement

- The compiler's and toolchain's own IO/process capabilities **MUST** be declared item by item in the implementation and covered by tests (R12); new capabilities update this specification and tests together.
- Current `li build` IO declaration: reads the `<file.li>` source; writes the output file given by `-o`; reads and writes the incremental-compile cache `<output>.liinc` **in the same output directory** (within the `fs.write` output-directory scope, including the temp file `<output>.liinc.tmp` and atomic rename); beyond these paths it must not read or write any other file, access the network, or spawn processes. A missing or corrupt cache silently falls back to a cold compile and must never fail the build. Test coverage: `tests/test_cache.c` and the end-to-end `build_cache` case.
- The non-VM capability sandbox implemented so far is `li sandbox run` (M8): `--allow read,write,exec,network,env` grants capabilities on demand (omitted means the empty set, i.e. deny by default; unknown capability names are rejected with `LI-PERM-0001`), `--timeout <sec>` sets a wall-clock limit, and `--audit <file>` appends audit events recording capability grants, denials, and limit violations; denials and limit violations report `LI-PERM-0001` and no virtual machine is used. Resource limits are enforced with `RLIMIT_CPU`, `RLIMIT_AS`, `RLIMIT_FSIZE`, and `RLIMIT_NOFILE`; syscall trimming is enforced with seccomp-BPF.
- Implemented IO/process-capability declarations of the toolchain itself (R12, M8–M10): `li fmt`/`li lint`/`li doc`/`li lsp`/`li dap` only read the source file named by the caller and write the output named by the caller; `li manifest check`, `li lock`, `li pkg`, `li update`, `li publish`, and `li keygen` read and write package directories, index directories, and lockfiles; `li site` reads and writes the documentation tree and output directory; `li audit` only reads the repository tree; `li bilingual-check` only reads the repository tree and `libs/`; none of these tools accesses the network or spawns processes. Test coverage: `tests/run_tools_tests.py` and `tests/run_pkg_tests.py`.
- Sandboxing uses restricted processes + syscall filtering/capability trimming + resource limits (no VMs); every grant, denial, and limit violation records an audit event (timestamps may be omitted for reproducibility; events contain capability, target, and result).
- Path resolution inside the sandbox uses a virtual root; symlinks, mount points, and `..` **MUST NOT** escape the granted root. Network access **MUST** resolve and verify target hosts; redirect/DNS bypasses are forbidden.
- Permission denial is a **diagnosable error** (stable error code `LI-PERM-*`, registered in M8), **MUST NOT** crash or silently downgrade to allow; denied operations **MUST NOT** produce side effects.
- Minimum device line (1 core/512MB): sandboxing and permission checks **MUST NOT** depend on large allocations; allocation failures are recoverable/diagnosable per 06.

## 5. Audit and Publication

- Lockfiles and build provenance record each package's permission summary, target description hash, and signer; publication audit displays permission diffs against the previous version.
- Signing and supply-chain auditing carry no paywall; the commercial layer may offer extra policies but **MUST NOT** weaken deny-by-default or least privilege in this specification.
- Malicious package/over-privileged hook tests (attempting out-of-bounds read/write, network exfiltration, process spawning, environment reads, resource exhaustion) **MUST** be rejected by the sandbox and actually run in M8/M9/M10 gates.
- The permission model is linked with [`spec/bilingual/README.md`](../bilingual/README.md), [`spec/manifest/README.md`](../manifest/README.md), and [`spec/gates/README.md`](../gates/README.md); changing the capability list **MUST** update Chinese and English docs, manifest fields, diagnostic codes, and tests together.

## 6. Failure Modes and Error Behavior

| Situation | Required behavior | Outcome |
|---|---|---|
| Undeclared capability accessed | Deny the request; no crash, no silent downgrade to allow, no side effects | Stable error code `LI-PERM-*` (registered in M8) |
| Symlink, mount point, or `..` attempts to escape the granted root | Path resolution rejects the escape and stays within the granted root | Sandbox denial and audit event |
| DNS resolves to an undeclared host, or redirect/DNS bypasses verification | Deny network access; the target host must be resolved and verified | Sandbox denial and audit event |
| Resource limit exceeded (CPU, memory, file size, process count, duration) | Terminate and emit a diagnostic | Diagnostic and audit event |
| Allocation failure on the minimum device line (1 core/512MB) | Recoverable/diagnosable per 06, without depending on large allocations | Diagnostic |
| Publication declares broader permissions | Show in publication audit and require signer confirmation | Publication audit record |
| Build script, procedural macro, or package hook declares no permission | Default permission set is empty; any IO/process/network access is denied | Stable error code `LI-PERM-*` (registered in M8) |

## 7. Verification and Conformance (Non-Normative)

- Negative tests **should** cover undeclared access for each capability class, asserting denial without side effects or crashes and, from M8, the stable code `LI-PERM-*`.
- Path tests **should** cover symlink, mount-point, and `..` escape attempts; network tests **should** cover DNS resolution to undeclared hosts and redirect/DNS bypass attempts.
- Resource-limit tests **should** trigger CPU, memory, file-size, process-count, and duration limits separately, verifying termination, diagnostics, and audit events.
- Audit tests **should** verify that every grant, denial, and limit violation records capability, target, and result, and that publication audit displays permission diffs against the previous version and requires signer confirmation for broader permissions.
- Malicious-package/over-privileged-hook tests **should** cover out-of-bounds read/write, network exfiltration, process spawning, environment reads, and resource exhaustion, actually run in M8/M9/M10 gates, and have evidence recorded.
- Minimum-device-line tests **should** verify that sandboxing and permission checks do not depend on large allocations and that allocation failures are recoverable/diagnosable.
- Toolchain capability tests **should** cover the compiler's and toolchain's item-by-item declared IO/process capabilities (R12), with spec and test updates when capabilities are added.

## 8. Related Specifications

- [`spec/manifest/README.md`](../manifest/README.md) and [`spec/manifest/li-toml.md`](../manifest/li-toml.md): `[permissions]` and `[permissions.build]` declarations; permission summaries enter the lockfile.
- [`spec/manifest/lockfile.md`](../manifest/lockfile.md): lockfile records permission summaries and signers.
- [`spec/diagnostics/README.md`](../diagnostics/README.md) and [`spec/diagnostics/codes.md`](../diagnostics/codes.md): `LI-PERM-0001` (registered in M8) and diagnostic behavior.
- [`spec/bilingual/README.md`](../bilingual/README.md): bilingual documentation and API consistency.
- [`spec/gates/README.md`](../gates/README.md): M8/M9/M10 sandbox and over-privilege test gates.
