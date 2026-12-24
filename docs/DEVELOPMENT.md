# Development workflow

## Build and test

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

## Issue-driven execution

1. Read the canonical Issue and ROADMAP before starting.
2. Check dependencies and duplicate work.
3. Freeze scope, acceptance criteria, configuration, and seeds where applicable.
4. Create/use the Phase branch; do not work directly on main.
5. Record compiler, runtime, CPU, device, gpu_name, cuda_available, runtime_environment, commands, timings, and test results.
6. Open a PR with exact changed-file and validation summaries.
7. Never merge without explicit user authorization.

## Change control

- New material work may receive a new Issue after duplicate/dependency checks.
- Existing Issue and ROADMAP edits are proposal-first and require explicit approval.
- If a fixed design decision must change, stop and propose the change before implementation expands.
- Do not claim engine strength from unit tests, perft, or a small self-play sample.
