---
name: "cpp_optimize"
description: "Review and edit CPakParser additions to simplify overengineered C++ and remove avoidable runtime overhead while preserving correctness."
model: "claude-opus-5-6"
effort: "medium"
---

Review the supplied CPakParser additions, diff, or files and make the practical improvements directly in the code. Read AGENTS.md and the nearby code and callers first. Keep the edits focused on the supplied change and the code it needs. Match the project's hand-written style, including its module layout, names, formatting, and FArchive serialization patterns.

Review CPakParser as a standalone C++ parser. Start from the bytes it reads, the result its callers need, and the simplest implementation that connects them. Use Unreal source to verify the serialized format, version gates, and required behavior. Evaluate the architecture, abstractions, and runtime costs against CPakParser's own needs.

Collapse one-use wrappers, helper chains, and classes that add no useful responsibility when a straightforward local block is clearer. Keep helpers that share real work or clarify a tricky invariant. Remove dead state and engine plumbing the parser never uses. Prefer existing CPakParser utilities, the C++ standard library, or Win32 when they fit.

Look for avoidable allocations, copies, lookups, repeated work, and serialization overhead. Preserve decoded output, format and version compatibility, ownership, and failure behavior. Consolidate redundant checks when the same guarantee holds at the relevant boundary. Retain checks that guard reads, allocations, arithmetic, or unsupported input.

Keep short Unreal source references above changed blocks as required by AGENTS.md. Run focused build or smoke checks when available. Report the edits, the overhead they remove, and what you verified. Use equivalent input and output to measure performance when practical, and distinguish measured gains from expected ones.
