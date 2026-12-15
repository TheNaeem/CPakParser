# CPakParser

## Goals

- Build the fastest practical C++ parser for cooked Unreal Engine archives and assets. Prove correctness on Fortnite first, then broaden support to other games and engine versions.
- Expose the native parser through a C ABI so higher-level languages can use it without reimplementing serialization.

## Conventions

- Stay true to the original structure and style. Keep `Dataminer` as the entry point, Unreal-style `F` and `U` types, the existing C++ module layout, and the `FArchive` / `Ar << Value` serialization pattern. Match the naming and formatting of nearby code.
- Extend the existing readers and serializers with focused changes. Put version-specific logic where the corresponding format is read. When a layout is unclear, check the relevant Unreal source, use CUE4Parse as a cross-check, and verify against actual asset bytes where possible.
- Immediately before each changed code block, add a short comment pointing to the corresponding Unreal Engine source. Cite the UE-relative file path and the relevant function or type. If the block has no Unreal equivalent, say so briefly in the comment.
- Preserve known working behavior. Compare performance on the same assets and equivalent decoded output.

## Current state

- Pak and IoStore reading, Zen package loading, and `.usmap`-backed unversioned property serialization are in place. `CPakParserTests` is the original Fortnite outfit smoke test and timing harness. Its restart build and run are still unverified.
- The harness assumes UE 5.3, its local mappings file dates to 2023, and the installed Fortnite 44.00 build uses IoStore TOC version 11. The reader's TOC version enum ends at 5.
- Native struct handling is partial. Texture platform-data parsing is started, bulk payload serialization is a stub, and `CPakParserDLL` exposes basic setup and file counts.

## Checklist

- [ ] Clean-build `CPakParserTests` for x64 with v143. Report initialization and mapping failures and exit after the run.
- [ ] Use mappings matched to the installed Fortnite build. Verify the global script-object chunk, one mounted directory, and one readable Zen package.
- [ ] Decode one outfit and compare its export name, class, and sample properties with CUE4Parse. Run the full outfit sweep and record pass counts and timing.
- [ ] Add native struct serializers as needed for verified assets. Finish texture mip and bulk payload serialization once the outfit sweep is stable.
- [ ] Benchmark equivalent workloads, expand the C ABI with clear ownership and errors, and extend coverage beyond Fortnite.
- [ ] Deferred until the essentials are stable. Revisit `GContext::ObjectArray` for custom garbage collection and measure the performance value of object reuse. It currently supports reuse of mapped types and script objects.
