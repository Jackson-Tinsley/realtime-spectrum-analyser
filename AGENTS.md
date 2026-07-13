# Project guidance

- Treat this directory as an independent Git repository.
- Use paths relative to the repository root in source-controlled files.
- Never commit `.env` files, credentials, tokens, or private keys.
- Keep databases, uploads, large datasets, caches, and runtime state outside Git.
- Prefer `./scripts/setup`, `./scripts/run`, and `./scripts/test` as stable project
  entry points when those scripts exist.
- Before declaring work complete, run the project's documented verification
  commands and report their results.
- Do not modify generated files when their source can be changed instead.
- Keep platform integration behind small interfaces; the DSP core must remain
  testable without SDL3, miniaudio, audio hardware, or a graphical display.
- Do not allocate, block, log, or throw exceptions in the audio callback.
- Preserve the three-stage I/O, Math, and Display pipeline described in the
  approved design specification.
- Use C++20 and CMake, and maintain Windows, macOS, and Linux portability.
