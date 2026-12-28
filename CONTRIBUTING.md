# Contributing to AudioVision

1. Create a branch from `main`: `feature/<short-name>`, `fix/<short-name>`, or `hotfix/<short-name>`.
2. Follow [docs/engineering/standards.md](docs/engineering/standards.md) and [docs/engineering/real-time-rules.md](docs/engineering/real-time-rules.md).
3. Build and test locally with a preset (see [README.md](README.md)).
4. Format changed files with `clang-format -i`.
5. Open a pull request into `main`. CI must pass.
6. Core architecture changes need an ADR in `docs/architecture/`.

Do not commit build output, proprietary SDK files, or audio assets without distribution rights.
