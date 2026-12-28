# Dependency policy and audit

## Policy

- **JUCE is prohibited.** No JUCE code, headers, or derived code may enter the repository.
- Dependencies must be necessary, documented here, and license-audited before use.
- Unnecessary dependencies are not added.
- Third-party code is vendored only when its licence allows redistribution.

## Current dependencies (M00)

| Dependency | Kind | Licence | Purpose | Status |
| --- | --- | --- | --- | --- |
| CMake | Build tool (not shipped) | BSD-3-Clause | Build system | Required |
| Ninja | Build tool (not shipped) | Apache-2.0 | Build backend | Recommended |
| GCC / Clang / MSVC | Toolchain (not shipped) | GPL with runtime exception / Apache-2.0 with LLVM exception / Proprietary (free to use) | Compilers | Required |
| Test framework | In-tree | MIT (project code) | `tests/support/MiniTest.hpp` | Implemented |

No runtime third-party libraries are linked in M00.

## Planned dependencies (to audit before adoption)

| Dependency | Milestone | Licence notes |
| --- | --- | --- |
| SDL3 or custom platform layer | M06 | Zlib licence; or custom abstraction |
| VST3 SDK (Steinberg) | M11 | Licence and distribution terms must be verified before shipping |
| ASIO SDK (Steinberg) | M02 | Licence and distribution terms must be verified before shipping |
| GoogleTest | M01+ (optional) | BSD-3-Clause; requires ADR |
| Tracy profiler | M16 (optional) | BSD-3-Clause |

## Notes

- Steinberg SDKs (VST3, ASIO) have their own distribution terms. Verify before shipping any backend.
- Do not vendor proprietary SDK files without distribution rights.
