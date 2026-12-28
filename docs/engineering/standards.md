# Engineering standards

## Language and build

- C++20 baseline. C++23 features only where justified in an ADR.
- CMake 3.21+ with presets. Ninja on Linux; Visual Studio 2022 on Windows.
- Compilers: GCC and Clang on Linux, MSVC on Windows.
- Warnings are enabled on every target (`av_warnings`). CI builds Linux presets with `-Werror`.
- No compiler-specific extensions (`CMAKE_CXX_EXTENSIONS OFF`).

## Style

- Formatting is enforced by `.clang-format` (LLVM base, 4-space indent, 100 columns).
- Namespaces: `av::<framework>`, for example `av::core`.
- Headers use `#pragma once`.
- Public headers live under `include/av/<framework>/`.
- Ownership is explicit: prefer value types, `std::unique_ptr` and references over raw owning pointers.

## Testing

- Every framework has unit tests under `tests/unit/<framework>/`.
- Tests run through CTest. The M00 test framework is `tests/support/MiniTest.hpp` (dependency-free).
- A bug fix adds a regression test.

## Review and workflow

- `main` is protected. Changes arrive by pull request.
- Core architecture changes need architecture review and an ADR in `docs/architecture/`.
- Never commit build folders, generated binaries, audio test assets without rights, or proprietary SDK files.

## Definition of done

A change is done when it compiles on its supported platforms, passes its tests, has
documentation where relevant, has been reviewed, and meets its acceptance criteria.
