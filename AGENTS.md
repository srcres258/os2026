# AGENTS.md

This guide is for coding agents working in this repository.
It is based on the current code and build files in this repo.

## Repository Scope

- Primary module: `pstree/`
- Shared testing library: `testkit/`
- Course-level make fragment: `oslab.mk`
- Mirror directory: `.shadow/` (reference snapshot; do not treat as active source)

## Source of Truth

When instructions conflict, prefer this order:

1. Actual source code in `pstree/` and `testkit/`
2. `pstree/Makefile`
3. This `AGENTS.md`

## Build & Run Commands

Run commands from `pstree/` unless noted otherwise.

### Build main program

```bash
make
```

Equivalent compiler invocation from `pstree/Makefile`:

```bash
gcc -Wall -Wextra -D_DEFAULT_SOURCE -I../testkit -o pstree pstree.c
```

### Build test binary

```bash
make pstree-test
```

Equivalent compiler invocation:

```bash
gcc -Wall -Wextra -D_DEFAULT_SOURCE -I../testkit -o pstree-test tests.c ../testkit/testkit.c pstree.c
```

### Run program manually

```bash
./pstree
./pstree -p
./pstree -n
./pstree -V
./pstree --show-pids --numeric-sort
```

### Run tests

```bash
make test
```

`test` target runs:

```bash
TK_VERBOSE=1 ./pstree-test
```

### Clean artifacts

```bash
make clean
```

## Single-Test Execution (Important)

There is currently **no built-in single-test filter** in TestKit.

- `SystemTest(...)` and `UnitTest(...)` cases auto-register via constructor macros.
- Running with `TK_RUN` or `TK_VERBOSE` executes all enabled tests.
- `make test` always runs the full suite.

If you must isolate one test, current options require source changes (for example, temporarily disabling other tests or adding a filter feature in TestKit).
Do not document `make test TEST=...` or similar patterns; they are unsupported today.

## Lint / Typecheck / Static Analysis

No dedicated linter or typechecker config exists in this repo (no ESLint, Prettier, mypy, etc.).
Quality gate is compiler warnings and test execution:

```bash
make
make test
```

Compiler flags currently enforced:

- `-Wall`
- `-Wextra`
- `-D_DEFAULT_SOURCE`

## Style Guidelines (C)

These conventions are inferred from `pstree/pstree.c`, `pstree/tests.c`, and `testkit/*`.
Match them when editing.

### Formatting

- Use 4 spaces for indentation.
- Put opening brace on the same line for functions and control statements.
- Keep a space after keywords (`if (...)`, `for (...)`, `while (...)`, `switch (...)`).
- Keep line lengths reasonable; break long assertions/messages over multiple lines.

### Includes and headers

- Keep feature macros at top when needed (example: `#define _GNU_SOURCE`).
- Then include standard headers.
- Use local header include style consistent with file context:
  - `#include "testkit.h"` inside `testkit/`
  - `#include <testkit.h>` in `pstree/tests.c` with include path from Makefile

### Naming

- Functions and variables: `snake_case`
  - Examples: `read_all_processes`, `build_process_tree`, `show_pids`
- Macros/constants: `UPPER_SNAKE_CASE`
  - Examples: `MAX_PROCESSES`, `TK_VERBOSE`, `TK_OUTPUT_LIMIT`
- Struct typedef names can be PascalCase-like (`Process`), fields remain `snake_case`.

### Types and APIs

- Prefer standard/idiomatic C types (`int`, `pid_t`, pointers, fixed char arrays).
- Use `static` for file-local helpers and globals.
- Keep function responsibilities narrow (parse/read/build/print split).
- For command-line parsing, use `getopt_long` with matching short/long options.

### Memory and resource handling

- Always free heap allocations on normal exit paths (`free_processes`).
- Close descriptors/streams (`closedir`, `fclose`, `close`) when done.
- Handle partial failures gracefully (skip disappearing `/proc` entries, return error code where appropriate).

### Error handling

- Return status codes (`0` success, non-zero failure).
- Print user-facing failures to `stderr`.
- Use `perror(...)` for syscall-level failures when errno context helps.
- For invalid CLI args, print usage and exit non-zero.

### Testing conventions

- Add CLI behavior tests in `pstree/tests.c` via `SystemTest(name, argv_array) { ... }`.
- Assertions must use `tk_assert(...)` with clear failure messages.
- Check both exit status and output semantics where relevant.
- Keep tests deterministic and independent.

## Files Agents Will Commonly Touch

- `pstree/pstree.c`: application logic and CLI options
- `pstree/tests.c`: system tests for behavior
- `pstree/Makefile`: build/test targets
- `testkit/testkit.h`: testing macros and contracts
- `testkit/testkit.c`: test runner behavior

## Agent Rules Discovery

Checked locations for extra agent policy files:

- `.cursor/rules/`
- `.cursorrules`
- `.github/copilot-instructions.md`

Current status: **none of these files exist** in this repository.
No additional Cursor/Copilot-specific instructions are currently defined.

## Safety & Change Discipline for Agents

- Make minimal, targeted changes.
- Preserve existing CLI behavior unless task explicitly asks to change it.
- Do not edit `.shadow/` as primary implementation source.
- Prefer updating tests together with behavior changes.
- After code edits, run `make` and `make test` in `pstree/`.
- If introducing new commands or workflows, update this file accordingly.
