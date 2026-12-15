# Release packaging checklist

- Windows x64: ship the required MSVC runtime and SDK DLLs, then recursively audit imports from the game, ReXGlue, and nested bundled DLLs.
- macOS arm64: inspect all Mach-O objects, ignore only a dylib's own install ID, and resolve every private dependency inside the archive.
- Linux x64 and arm64: audit every ELF object with `ldd`, fail on unresolved imports, and record the GLIBC symbol ceiling.

A platform is not considered packaged successfully until its dependency audit and archive smoke test both pass.
