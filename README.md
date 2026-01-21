<div align="center">

# OSMP

**Operating System Message Passing** — an MPI-inspired message passing runtime for Linux, implemented in C.

</div>

OSMP is a small multi-process runtime that focuses on *operating-system primitives* rather than networking: a launcher process (`osmp_run`) creates $N$ worker processes, sets up shared memory, and runs an OSMP “executable” that communicates via the OSMP API.

This project is intended as a demonstration of systems programming topics like shared memory, synchronization, and process orchestration.

## Features

- **Process launcher**: one command starts $N$ processes and executes a target program via `fork()` + `execvp()`.
- **Shared-memory transport**: POSIX shared memory (`shm_open`, `mmap`) used as the communication substrate.
- **Synchronization**: semaphores + mutexes/condition variables to coordinate mailboxes (implemented as Ringbuffers) and collectives.
- **Core API surface**: MPI-style calls such as `OSMP_Init`, `OSMP_Send`, `OSMP_Recv`, `OSMP_Barrier`, plus non-blocking `OSMP_ISend`/`OSMP_IRecv` with `OSMP_Test`/`OSMP_Wait`.
- **Structured logging**: optional log file with verbosity levels.

## Quick Start

### Prerequisites

- Linux
- CMake (≥ 3.16)
- GCC or Clang
- `pthread` / POSIX APIs (provided by glibc)

For the test scripts:

- `jq`

On Ubuntu/Debian:

```sh
sudo apt-get update
sudo apt-get install -y build-essential cmake jq
```

### Build

```sh
cmake -S . -B cmake-build-debug
cmake --build cmake-build-debug
```

### Run

`osmp_run` expects:

```text
./osmp_run <numProcesses> [-L <logFile> [-V <logVerbosity>]] ./<osmp_executable> [args]
```

Examples:

```sh
./cmake-build-debug/osmp_run 4 ./cmake-build-debug/osmpExecutable_SendRecv
```

With logging:

```sh
./cmake-build-debug/osmp_run 8 -L demo.log -V 2 ./cmake-build-debug/osmpExecutable_SendToNeighbor 16
```

Notes on logging:

- The log file name must end in `.log` or `.txt`.
- Logs are written into the repository’s `log/` directory when running from `cmake-build-debug/`.
- Valid verbosity range is `1..3`.

## Adding a New OSMP Executable

OSMP “executables” live in `src/osmp_executables/` and are regular C programs that call the OSMP API.

To add a new executable:

1. Create your source file (e.g. `src/osmp_executables/osmpExecutable_MyDemo.c`).
2. Register it in `CMakeLists.txt` by:
   - adding a `set(SOURCES_FOR_EXECUTABLE_...)` block
   - adding an `add_executable(...)`
   - linking it with `target_link_libraries(... ${LIBRARIES})`

Existing executables in the repository serve as good templates.

## Testing

Tests are defined in `test/tests.json` and executed via shell scripts.

Run all tests:

```sh
./test/runAllTests.sh
```

Run all tests for one executable:

```sh
./test/runAllTestsForOneExecutable.sh osmpExecutable_SendRecv
```

Run a single test by name:

```sh
./test/runOneTest.sh "All Processes Send Messages to all Processes"
```

### Test Case Format

Each entry in `test/tests.json` describes one launcher invocation:

```json
{
  "TestName": "ExampleTest",
  "ProcAnzahl": 5,
  "PfadZurLogDatei": "example.log",
  "LogVerbositaet": 2,
  "osmp_executable": "osmpExecutable_SendRecv",
  "parameter": ["arg1", "arg2", "3"]
}
```

## Project Layout

```text
src/
  osmp_library/     OSMP API + implementation
  osmp_runner/      osmp_run launcher (spawns processes, sets up shared memory)
  osmp_executables/ example programs using the OSMP API
test/               JSON-driven test runner scripts
log/                runtime logs (optional)
```

## Non-Goals / Disclaimer

- OSMP is **not** a drop-in replacement for MPI/Open MPI.
- Communication is **single-machine** and based on shared memory (no network transport).
- The goal is to demonstrate solid systems engineering and OS concepts in a compact codebase.
