# AudioVision

Professional Digital Audio Workstation for **Windows x64** and **Linux x64**.

- Language: C++20 (C++23 where justified)
- Build system: CMake 3.21+ (Ninja recommended)
- Framework: fully custom. **JUCE is strictly prohibited.**
- Plugin formats (planned): VST3 hosting + AV Native SDK

> Status: **M00 — Project Foundation** (in progress). No audio device or UI is
> implemented yet. See [docs/roadmap.md](docs/roadmap.md).

## Quick start (Linux)

```bash
cmake --preset linux-gcc-debug
cmake --build --preset linux-gcc-debug
ctest --preset linux-gcc-debug
./build/linux-gcc-debug/applications/audiovision/audiovision --version
```

Windows (MSVC, Visual Studio 2022):

```bat
cmake --preset windows-msvc-release
cmake --build --preset windows-msvc-release
ctest --preset windows-msvc-release
```

## Repository layout

| Path | Purpose |
| --- | --- |
| `frameworks/` | Independent reusable frameworks (`av-core`, later `av-audio`, `av-dsp`, …) |
| `engine/`, `modules/`, `plugins/`, `platform/` | Placeholders for later milestones |
| `applications/audiovision/` | Desktop application entry point |
| `tests/` | Unit, integration, DSP, audio and regression tests |
| `docs/` | Architecture, engineering standards, roadmap, dependency audit |
| `.github/workflows/` | CI: Windows and Linux builds, formatting, security |

## Documentation

- [Architecture overview](docs/architecture/overview.md)
- [Engineering standards](docs/engineering/standards.md)
- [Real-time audio rules](docs/engineering/real-time-rules.md)
- [Dependency policy and audit](docs/dependencies.md)
- [Roadmap](docs/roadmap.md)
- [Contributing](CONTRIBUTING.md) · [Security](SECURITY.md)

## Licence

MIT for original project code. Third-party components keep their own licences;
see [LICENSE](LICENSE) and [docs/dependencies.md](docs/dependencies.md).
