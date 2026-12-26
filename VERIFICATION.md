# Local verification

Publication snapshot tested on 2026-12-26. The commands ran in a separate copy with GPU execution disabled; saved GPU results are validated arithmetically rather than rerun.

| Check | Exit |
|---|---:|
| `cmake.exe -S . -B build -DCMAKE_BUILD_TYPE=Debug` | 0 |
| `cmake.exe --build build --config Debug` | 0 |
| `ctest.exe --test-dir build -C Debug --output-on-failure` | 0 |

All listed checks passed. This is not a remote CI result or independent production validation. Original inputs remain private.
