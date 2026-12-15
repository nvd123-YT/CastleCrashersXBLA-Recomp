# Portable release packaging

The release archive must remain self-contained for project-owned runtime dependencies.

## Platform checks

- **Windows x64:** bundle the MSVC CRT and every non-Windows DLL required by the game or bundled tools. The PowerShell audit walks PE imports recursively, including nested Vulkan DLLs. A missing CRT or SDK DLL is a packaging failure.
- **macOS arm64:** inspect every Mach-O executable and dylib in the archive. System libraries may remain external; private load dependencies must resolve inside the archive. A dylib's own install ID is metadata, not a load dependency.
- **Linux x64/arm64:** run `ldd` against every ELF executable and shared object in the archive, fail on unresolved dependencies, and record the highest GLIBC symbol version found.

The build workflow runs these audits before uploading an artifact and then extracts the archive for a wrong-input smoke test. A green compile alone is not a portable-package pass.
