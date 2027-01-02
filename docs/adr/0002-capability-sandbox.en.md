# ADR-0002: Capability Sandbox Without Virtual Machines

English | [简体中文](0002-capability-sandbox.zh-CN.md)

## 1. Status

Accepted.

## 2. Context

Untrusted inputs (procedural macros, build hooks, package scripts, and programs under test) need isolation. Virtual machines are prohibited as a runtime, sandbox, or acceptance environment; the isolation mechanism must be a native process boundary with explicit permissions.

## 3. Decision

- `li sandbox run` uses a native process sandbox. On x86_64 Linux it applies seccomp-BPF syscall filtering with `open*` flag filtering and an `execve` trampoline for the child entry.
- Permission kinds, grant syntax, and denial behavior are normative in the [permission model](../specification/permissions/README.md); the sandbox grants only what the invocation declares.
- On platforms where the syscall boundary is unavailable, the command fails with an explicit error instead of silently running without isolation.
- Toolchain tools declare their own IO capabilities in the permission specification and tests.

## 4. Consequences

- The sandbox boundary is Linux/x86_64-specific in the current implementation; other platforms are unsupported until a native isolation mechanism is implemented and documented.
- The seccomp denylist and open-flag filtering are not a full LSM or formal verification; the specification states this limit and requires tests for denial cases.
- Adding a capability or a syscall class requires updating the permission specification, sandbox code, and tests together.
