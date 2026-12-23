# CPakParser

## Goals

- Build the fastest practical C++ parser for cooked Unreal Engine archives and assets. Prove correctness on Fortnite first, then broaden support to other games and engine versions.
- Expose the native parser through a C ABI so higher-level languages can use it without reimplementing serialization.

## Conventions

- Stay true to the original structure and style. Keep `Dataminer` as the entry point, Unreal-style `F` and `U` types, the existing C++ module layout, and the `FArchive` / `Ar << Value` serialization pattern. Match the naming and formatting of nearby code.
- Bring over only the Unreal logic CPakParser needs to parse the data correctly. A large engine function and its helpers can often become a short parser function. Keep the serialized layout, version checks, and behavior the parser relies on, and omit engine runtime plumbing and boilerplate.
- Before recreating an Unreal function or class, check for an existing CPakParser utility, a C++ standard library equivalent, or a Win32 API. Prefer those when they provide the behavior the parser needs.
- Extend the existing readers and serializers with focused changes. Put version-specific logic where the corresponding format is read. When a layout is unclear, check the relevant Unreal source, use CUE4Parse as a cross-check, and verify against actual asset bytes where possible.
- Immediately before each changed code block, add a short comment pointing to the corresponding Unreal Engine source. Cite the UE-relative file path and the relevant function or type. If the block has no Unreal equivalent, say so briefly in the comment.
- Preserve known working behavior. Compare performance on the same assets and equivalent decoded output.
- Commit and push from the checkout Visual Studio opens. If a push comes from another checkout, sync the Visual Studio branch with the pushed commit and verify that pending local edits are preserved.

## Current state

- `CPakParserTests` builds and runs on Windows x64 with the v145 toolset. The Fortnite smoke test mounts and indexes the game files, loads the `.usmap` mappings, and completes the full outfit sweep. A reported run loaded 3,019 `AthenaCosmeticItemDefinition` packages in 1,417.54 ms. That timing covers the package-loading loop.
- The harness uses the `UE6_0` version setting. The parser handles Fortnite's IoStore TOC v11, Pak v15, and updated Zen packages, with `.usmap`-backed unversioned property serialization in place.
- Native struct handling is partial. Texture platform-data parsing is started, and bulk payload serialization is a stub.
- `CPakParserDLL` exposes file listing, single and bulk loading, properties, native structs and texture decoding through a C API, and `CPakParser.NET` wraps it for C#. Run `CPakParser.NET.Tests` from `CPakParserTests` to check both.

## Checklist

- [x] Build and run `CPakParserTests` for x64 with v145. Mount the Fortnite files, load the mappings, and complete the outfit sweep with a count and timing.
- [x] Have the harness report initialization and mapping failures and exit after the run.
- [x] Add native struct serializers as needed for verified assets. Finish texture mip and bulk payload serialization once the outfit sweep is stable.
- [ ] Benchmark equivalent workloads, expand the C ABI with clear ownership and errors, and extend coverage beyond Fortnite.
- [ ] Deferred until the essentials are stable. Revisit `GContext::ObjectArray` for custom garbage collection and measure the performance value of object reuse. It currently supports reuse of mapped types and script objects.
