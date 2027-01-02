# Security Policy

English | [简体中文](SECURITY.zh-CN.md)

## 1. Supported Versions

| Version | Supported |
|---|---|
| 1.0.x | Yes |
| Earlier versions | No |

## 2. Reporting a Vulnerability

Report vulnerabilities privately through GitHub Security Advisories: open the repository's **Security** tab and choose **Report a vulnerability**. Do not open a public issue for an unpatched vulnerability.

Include the affected version, platform, reproduction steps or proof-of-concept input, impact, and any suggested mitigation. Avoid including secrets or personal data.

## 3. Response Process

Maintainers triage reports on a best-effort basis: confirm the issue, determine affected versions, prepare a fix with tests, and publish an advisory and patched release when appropriate. Response times depend on maintainer availability; this project does not provide a service-level agreement.

## 4. Scope and Known Boundaries

The repository contains the compiler, native backends, object format and linker, runtime objects, C/POSIX compatibility layer, package manager, crypto primitives, capability sandbox, and toolchain servers. Relevant security boundaries include:

- Compiler and toolchain handling of untrusted source files and manifests.
- Package verification: content checksums, Ed25519 signatures, and lockfile validation.
- Capability sandbox enforcement on x86_64 Linux (`src/sandbox.c`).
- FFI boundary validation and generated symbol names.
- LSP/DAP servers processing untrusted editor/client messages.

Known limitations, documented in [`docs/architecture/README.md`](docs/architecture/README.md): the sandbox uses seccomp-BPF and `open*` flag filtering on x86_64 Linux only and is not a full LSM or formally verified; the self-built SHA-256/SHA-512/Ed25519 implementation passes standard vectors and tamper tests but has not undergone side-channel review; package index transport is local/content-addressed without remote transport.

## 5. Disclosure

Please allow maintainers time to prepare and release a fix before public disclosure. After a fix is available, the advisory and `CHANGELOG.md` entry describe the impact and fixed versions.
