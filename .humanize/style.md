---
name: nlang-comment-style
description: Comment and code style profile for nlang; read before writing or rewriting code there
updated: 2026-05-13
---

# Comment style: nlang

## General
- Comment language: English for code/comments; Russian for docs and user-facing CLI/diagnostic text where the project already uses Russian.
- Density: sparse (public API: short purpose comment only when non-obvious; internals: comment only tricky invariants, ABI/layout hacks, or non-local constraints).
- Avoid: emoji, decorative banners, section dividers, commented-out code, narrating comments ("now we..."), restating the next line.

## Tier A: large opening comment (file/module header)
- Used: purpose summary only (1-2 lines) when the file's role is not obvious from its name/path; otherwise none.
- Contents: what the file owns and one key constraint/WIP boundary if relevant.
- Syntax: `//` lines.
- Size: 1-3 lines.
- Example:
  // Loads @add/@def directives and merges modules into one translation unit.
  // Search order: source dir, cwd, then stdlib.

## Tier B: 3-line explanatory comment
- When: non-obvious algorithm, ABI/layout workaround, README-compat hack, or a bug-prone invariant.
- Voice: impersonal, states why/constraint; mentions WIP only when the behavior is intentionally incomplete.
- Syntax: 1-3 `//` lines (prefer 1; use up to 3 only when needed).
- Example:
  // later body is lowered as i8*; snake stores 3 i32 fields per element.
  // Stride is fixed to 12 bytes until typed later-array lowering exists.

## Tier C: 1-line brief comment
- Position: above the line; trailing only for very small local clarifications.
- Form: short, capitalized or lowercase is fine, no final period unless it's a sentence.
- Frequency: rare.
- Example:
  // Arrow/function keys: 0/224 prefix + code.

## Docstrings
- Format: none; use short `//` comments.
- Required for: nothing; public API gets a brief comment only when the signature is not enough.

## Markers
- TODO/FIXME format: avoid TODOs; either fix now or record a concrete WIP note with the missing behavior. If a TODO is unavoidable: `TODO(scope): concrete missing behavior`.

## Other (optional)
- Naming: follow existing C++/N names; do not rename public symbols during cleanup.
- Commit messages: short imperative summary, local commits only.
- Policy notes: never touch/commit `.secretForRootTool0`, `build/`, `.idea`; keep WIP notes factual.
