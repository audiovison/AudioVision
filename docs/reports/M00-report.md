# M00 — Project Foundation report

_Status: filled in from the build and test runs on this branch. Items not executed are marked as pending._

## 1. Executive summary

M00 establishes the repository skeleton, the CMake build system (Windows MSVC and Linux GCC/Clang
presets), the first framework (AV Core: logging and version), a dependency-free unit test suite, CI
workflows, and engineering documentation.

## 2. Implemented features

- CMake project with C++20, warning policy, and presets for `linux-gcc-debug`, `linux-gcc-release`, `windows-msvc-release`.
- `av::core` framework: `Logger` (levels, pluggable sink) and `version()`.
- `applications/audiovision` with `--version`.
- Unit tests for logging and version constants (MiniTest).
- Documentation: architecture overview, engineering standards, real-time rules, dependency audit, roadmap, contributing, security policy.
- CI: Linux build (GCC and Clang), Windows build (MSVC), format check, cppcheck, secret scan.

## 3. Architecture changes

- Introduced the framework/application split (`frameworks/`, `applications/`) as the first concrete structure.
- Established the rule that real-time code must not log (documented in `docs/engineering/real-time-rules.md`).

## 4. Files created

See the M00 pull request diff for the complete list.

## 5. Files modified

- `README.md` (replaced the initial placeholder).

## 6. Dependencies added

None at runtime. Build tools only (CMake, Ninja). See `docs/dependencies.md`.

## 7. Tests executed

| Suite | Count | Result |
| --- | --- | --- |
| `av_unit_tests` (Logger levels, Off level, level names, version constants, product name) | 5 | 5 passed, 0 failed |

## 8. Test results

Executed locally on Debian 13 (x86_64, 2 vCPU). Output excerpt:

```
[       OK ] Logger delivers messages at or above the active level
[       OK ] Logger Off level suppresses all output
[       OK ] to_string returns stable level names
[       OK ] Version reports the CMake-provided project version
[       OK ] Product name is AudioVision
5 test(s) run, 0 failed, 0 assertion failure(s)
```

## 9. Build results

| Configuration | Compiler | Flags | Build | Tests |
| --- | --- | --- | --- | --- |
| `linux-gcc-debug` | GCC 14.2.0 | `-Wall -Wextra -Wpedantic -Wshadow -Wconversion -Werror` | Pass, 0 warnings | 5/5 |
| `linux-gcc-release` | GCC 14.2.0 | Release, `-Werror` | Pass | 5/5 |
| Clang debug | Clang 22.1.8 (via `ziglang`) | `-Werror` | Pass, 0 warnings | 5/5 |
| `windows-msvc-release` | MSVC | `/W4 /WX` | **Not executed** (no Windows host) | — |

Static and format checks:

| Check | Tool | Result |
| --- | --- | --- |
| Formatting | clang-format 23.1.8 `--dry-run --Werror` | Pass (after `clang-format -i`) |
| Static analysis | cppcheck 2.22.0 `--enable=warning,performance,portability` | Pass (one finding fixed: uninitialised member in test helper) |

Application smoke test: `audiovision --version` prints `AudioVision 0.0.1` and exits 0.

## 10. Performance results

Not applicable in M00 (no audio processing yet).

## 11. Known issues

- Windows build and tests are configured in CI but were **not executed in this environment** (no Windows host).
- CI workflows have not yet been executed on GitHub Actions at the time this report was written.
- The `gitleaks` secret-scan job depends on a third-party action; its licence and pinning should be reviewed before merge.
- CI action versions are pinned to major tags (`@v4`), not commit SHAs; pin before release.
- `Logger` uses a mutex and is not real-time safe by design; this is acceptable at M00 because nothing runs on the audio thread yet.
- Performance results are not applicable in M00.

## 12. Security findings

- No runtime attack surface yet.
- Dependency audit: no third-party runtime code is linked.

## 13. GitHub commits and pull requests

Branch `feature/m00-project-foundation` → pull request into `main` (see PR link in the pull request description).

## 14. Remaining tasks

- Execute the Windows build and tests on a Windows runner (CI).
- Confirm the GitHub Actions workflows pass on the pull request.
- Obtain architecture review of the M00 structure.

## 15. Next milestone recommendation

M01 — AV Core Framework: memory utilities, threading primitives, event system, configuration and error types.
