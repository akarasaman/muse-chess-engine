# Development workflow

## Build and test

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
./build/muse-engine --perft 5
```

The benchmark prints node count, elapsed time, NPS, OS, architecture, compiler, build type, hardware thread count, and the CPU-only execution flags. Run it on the target VM after building there; GitHub-hosted runner measurements are not substitutes for target-machine measurements.

Record the complete output alongside the exact commit SHA. The benchmark uses the initial position and is a throughput/correctness diagnostic, not a playing-strength measurement.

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


## Target VM environment capture

Run this on the existing CPU VM, from the checked-out Phase 0 branch. Keep the complete output with the commit SHA; do not substitute a GitHub-hosted runner.

```sh
{
  echo "commit=$(git rev-parse HEAD)"
  echo "=== kernel ==="
  uname -a
  echo "=== operating system ==="
  cat /etc/os-release
  echo "=== virtualization ==="
  (systemd-detect-virt || true)
  echo "=== CPU ==="
  (lscpu | grep -E 'Architecture|Model name|CPU\\(s\\)|Thread|Core|Socket' || true)
  echo "=== compiler ==="
  g++ --version | head -n 1
  echo "=== CMake ==="
  cmake --version | head -n 1
  echo "=== configure ==="
  cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
  echo "=== build ==="
  cmake --build build --parallel
  echo "=== tests ==="
  ctest --test-dir build --output-on-failure
  echo "=== Perft depth 5 ==="
  ./build/muse-engine --perft 5
} 2>&1 | tee phase0-target-vm.log
```

If the repository is not yet cloned on the VM:

```sh
git clone --branch phase/phase0-engine-foundation https://github.com/akarasaman/muse-chess-engine.git
cd muse-chess-engine
```

The executable reports device, GPU/CUDA flags, compiler, OS, architecture, hardware threads, elapsed time, and NPS. The shell capture adds the VM/container classification and CPU model where available.
