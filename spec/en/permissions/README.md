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

## 1. Principles

- **Deny by default**: the compiler, toolchain, build scripts, procedural macros, package hooks, scripts, plugins, and test targets must not access the filesystem, network, processes, environment variables, clocks/randomness, or other external resources without an explicit capability declaration.
- **Capability-based grants**: a permission is a named capability plus parameter constraints (paths, hosts, ports, commands, environment variable names, resource limits), declared in `li.toml` (normal packages) or explicitly granted by the caller (tools/tests/procedural macros); declarations enter the lockfile, build provenance, and audit records.
- **Non-VM isolation**: untrusted code (procedural macros, build extensions, package hooks, scripts, plugins, fuzz targets, programs under test) runs in non-virtual-machine sandboxes — restricted processes, restricted syscalls, resource caps, explicit grants; VMs or bytecode virtual machines are strictly forbidden as sandboxes (`AGENTS.md` R5).
- Permissions cannot escalate: child processes/tasks inherit a subset of the parent's permissions; procedural macros, build scripts, and test targets have independent permission sets and are not widened by host-process privileges.

## 2. Capability List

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
- Build scripts `build.li`, procedural macros, and package hooks have the empty permission set by default; publications must show declared permissions and require signer confirmation.

## 3. Enforcement

- The compiler's and toolchain's own IO/process capabilities must be declared item by item in the implementation and covered by tests (R12); new capabilities update this specification and tests together.
- Sandboxing uses restricted processes + syscall filtering/capability trimming + resource limits (no VMs); every grant, denial, and limit violation records an audit event (timestamps may be omitted for reproducibility; events contain capability, target, and result).
- Path resolution inside the sandbox uses a virtual root; symlinks, mount points, and `..` must not escape the granted root. Network access must resolve and verify target hosts; redirect/DNS bypasses are forbidden.
- Permission denial is a **diagnosable error** (stable error code `LI-PERM-*`, registered in M8), never a crash or a silent downgrade to allow; denied operations must produce no side effects.
- Minimum device line (1 core/512MB): sandboxing and permission checks must not depend on large allocations; allocation failures are recoverable/diagnosable per 06.

## 4. Audit and Publication

- Lockfiles and build provenance record each package's permission summary, target description hash, and signer; publication audit displays permission diffs against the previous version.
- Signing and supply-chain auditing carry no paywall; the commercial layer may offer extra policies but must not weaken deny-by-default or least privilege in this specification.
- Malicious package/over-privileged hook tests (attempting out-of-bounds read/write, network exfiltration, process spawning, environment reads, resource exhaustion) must be rejected by the sandbox and actually run in M8/M9/M10 gates.
- The permission model is linked with `spec/bilingual/`, `spec/manifest/`, and `spec/gates/`; changing the capability list requires updating Chinese and English docs, manifest fields, diagnostic codes, and tests together.
