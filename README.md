![Virtual Wafer Scheduler](docs/cover.svg)

# Virtual Wafer Equipment Scheduler

A C++17 discrete-time simulator for comparing simple dispatch rules in a **fictional wafer-lot flow shop**. It is an educational systems project: no real equipment, fab data, or control protocol is involved.

## Reproduce

Requirements: CMake 3.16+, C++17 compiler (MSVC, GCC, or Clang), Python 3.8+ (standard library only). Run from the repository root:

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build --config Debug
ctest --test-dir build -C Debug --output-on-failure
```

On Windows, use Developer PowerShell or a shell with CMake and a Visual Studio C++ toolchain available. On Linux/macOS, the single-config build places executables in `build/`; Visual Studio generators normally use `build/Debug/`. Set `-DBUILD_TESTING=OFF` if you only need the C++ programs and have no Python. No GPU or external runtime is needed.

Run a sample and write a CSV trace (POSIX shell):

```sh
./build/simulator_v2 7 40 4 30 50 > trace.csv
python tests/validate_v2.py --exe build/simulator_v2 --baseline results/validation_v2.json
```

On Windows with a Visual Studio generator, the executable path is `build/Debug/simulator_v2.exe`. Example PowerShell:

```powershell
& .\build\Debug\simulator_v2.exe 7 40 4 30 50 | Set-Content -Encoding utf8 trace.csv
python tests/validate_v2.py --exe build/Debug/simulator_v2.exe --baseline results/validation_v2.json
```

The validator accepts `--output path.json` to save fresh aggregates without overwriting the checked-in baseline by default. The initial fixed-scenario simulator is also built and checked by CTest. An archived workflow template in `docs/` illustrates the same CMake/CTest pipeline on Ubuntu and Windows; it is not enabled. See [local verification](VERIFICATION.md) for the Windows checks actually performed.

## Model and policy

- Three ordered stages, two interchangeable tools per stage. Lots must finish a stage before becoming eligible for the next.
- A seeded MT19937 drives arrival gaps, stage durations (4–20 ticks) and due-date slack (5–30 ticks on top of nominal processing time). The same generated workload is shared across policies.
- A single planned outage affects stage 1/tool 0 in the half-open interval `[bd_start, bd_start + bd_dur)`. Active operations pause during the outage and resume with remaining processing time unchanged.
- Dispatch examines stage/tool pairs in ascending order. FCFS chooses by stage-ready time, then original arrival, then lot ID. SPT chooses short next operation, then stage-ready time, then lot ID. EDD chooses earliest lot due date, then stage-ready time, then lot ID.
- Time is discrete; start and end are half-open intervals. No real processing time units are implied.

CLI: `simulator_v2 <seed> <n> <gap> <bd_start> <bd_dur>`

| Argument | Range |
|---|---|
| seed | 0..4,294,967,295 |
| n | 1..100 lots |
| gap | 1..30, maximum interarrival gap |
| bd_start | 0..500 ticks |
| bd_dur | 0..200 ticks; 0 disables the outage |

Output rows are CSV (without a single header, because row types have different schemas):

- `OP,policy,lot,stage,tool,start,end,required`
- `LOT,policy,lot,arrival,completion,due`
- `SUMMARY,policy,completed,makespan,mean_flow,mean_tardiness,late,paused_ticks`

The mean flow is completion minus arrival. Tardiness is max(0, completion minus due), averaged across completed lots. The validator reports late fraction and throughput (completed lots/makespan) as well.

## Recorded experiments and validation

The first fixed-scenario prototype used 12 lots and an outage at ticks 30–50. Its independently checked synthetic results were FIFO 106 makespan / 51.25 mean flow and shortest-next-operation 104 / 49.92. Both completed all lots. It is retained as a simple baseline.

V2 compares FCFS, SPT and EDD on 20 seeds (0–19) in each of four regimes. The aggregate JSON in `results/` is the recorded, reproducible synthetic output. Main design suite: 80 scenarios, 240 policy runs, 36,900 operations. Tests check identical workloads, arrival and duration bounds, every stage/tool assignment against a separate Python completion-time replay (work-conserving dispatch, tie-breaking, occupancy, precedence and pause/resume), exact processing and derived metrics, determinism, valid extreme cases, and input rejection.

| Regime | Lots | Max gap | Outage start | Outage duration |
|---|---:|---:|---:|---:|
| Light | 25 | 30 | 0 | 0 |
| Heavy | 40 | 3 | 0 | 0 |
| Breakdown | 40 | 4 | 30 | 50 |
| Max lots | 100 | 2 | 40 | 200 |

| Regime | Rule | Mean flow ticks | Mean tardiness ticks | Late fraction |
|---|---|---:|---:|---:|
| Heavy | FCFS | 129.66 | 77.16 | 88.6% |
| Heavy | SPT | 115.75 | 64.41 | 76.8% |
| Heavy | EDD | 124.92 | 72.11 | 90.3% |
| Breakdown | FCFS | 135.43 | 82.72 | 91.3% |
| Breakdown | SPT | 121.13 | 69.63 | 79.9% |
| Breakdown | EDD | 129.65 | 76.84 | 91.1% |

In these synthetic heavy cases, SPT had lower average flow and tardiness than FCFS. EDD did not necessarily lower tardiness for this multi-stage system. These averages are descriptive, not statistical significance claims or measured fab throughput. The full aggregate includes light/max-lot regimes and throughput.

## Structure

- `src/simulator.cpp` — initial fixed-scenario prototype
- `src/simulator_v2.cpp` — configurable simulator
- `tests/validate_v1.py` — baseline trace invariants
- `tests/validate_v2.py` — independent replay and scenario analysis
- `results/` — aggregate synthetic reference JSON, no raw traces
- `CMakeLists.txt` — portable build and tests

## Limitations and next steps

The model omits batching, setups, transport, queue limits, re-entrant routes, tool qualifications, maintenance/repair distributions, wafer yield, actual time units, and real scheduling constraints. The outage is deterministic and limited to one tool; the simulation scans every tick and is not optimized for production-scale events. The same fictional generator and seeds make comparisons reproducible but do not establish real-world optimality or generalization. Future work could use a discrete-event simulator, multiple failure distributions, realistic but publicly licensed workload data, and additional policies or statistical intervals.

The simulator source was initially drafted with Gemini and reviewed using a local language model; independent executable checks, not AI review alone, are the basis of the reported validation. This repository contains no prompts, private source materials, account/connection information, binaries, or raw model outputs. This public portfolio snapshot does not grant an open-source license for the original code.


## Publication scope
Personal educational home-lab project, AI-assisted implementation and verification. Results are limited to the stated experiments, not production guarantees. Original implementation and approved synthetic fixtures/aggregate measurements are published; private data and third-party model weights, binaries and media are not. Dependencies and upstream sources retain their own licenses. No open-source license is granted for the original code by this portfolio publication.

CI workflow templates are archived in `docs/`; no GitHub Actions workflow is enabled by this publication. Local verification is documented in VERIFICATION.md.

**Verification:** [local checks and limits](VERIFICATION.md).
