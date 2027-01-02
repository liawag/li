# Architecture Decision Records

English | [简体中文](README.zh-CN.md)

## 1. Purpose

ADRs record decisions about the compiler architecture, object/link model, security boundaries, and repository structure that are expensive to reverse. Each ADR has a status (`Proposed`, `Accepted`, `Superseded`, or `Rejected`), context, decision, and consequences. Normative behavior remains in the [specification](../specification/README.md); an ADR explains why a contract exists and links to the governing document.

## 2. Index

| ADR | Title | Status |
|---|---|---|
| [0001](0001-object-format.en.md) | LIOBJ1 object format and self-built static linking | Accepted |
| [0002](0002-capability-sandbox.en.md) | Capability sandbox without virtual machines | Accepted |
| [0003](0003-single-docs-tree.en.md) | Single documentation tree with paired files | Accepted |

## 3. Change Rule

A new ADR is added as a paired `.en.md`/`.zh-CN.md` file and registered in §2 in the same change. Changing the decision in an accepted ADR requires a new ADR that marks the old one `Superseded`; the old file is not deleted. Decision changes that affect a specification must also update the specification and `CHANGELOG.md`.
