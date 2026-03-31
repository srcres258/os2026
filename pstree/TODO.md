# TODO: M2 - pstree Implementation Plan

## Overview
Implement a `pstree` program that displays the process tree in Linux using the `/proc` filesystem, following the specified output format.

## Task 1: Modify `pstree.c`

### 1.1 Data Structures
- [ ] Create `Process` struct to hold process info:
  - `pid_t pid`: process ID
  - `pid_t ppid`: parent process ID
  - `char comm[256]`: command name
  - Dynamic array of children pointers
  - Depth level for printing

### 1.2 Core Functions
- [ ] `read_all_processes()`: Scan `/proc` and read all process info
  - Iterate directories named with digits (PIDs)
  - Read `/proc/<pid>/comm` for process name
  - Parse `/proc/<pid>/stat` for PID, PPID, and state
  - Handle errors gracefully (skip processes that disappear)

- [ ] `build_process_tree()`: Build tree from flat list
  - Find root process (usually pid=1, systemd, or ancestor with ppid=0)
  - Link children to parents

- [ ] `print_tree()`: Print tree with proper formatting
  - Use the second format (vertical lines):
    ```
    systemd
     |
     +--accounts-daemon-
     |
     ...
    ```
  - Handle depth-based indentation
  - First child vs. last child differentiation for `|` and ` `

### 1.3 Command Line Options
- [ ] `getopt_long()` for option parsing
  - `-p, --show-pids`: Show PIDs in parentheses, e.g., `systemd(1)`
  - `-n, --numeric-sort`: Sort children by PID numerically (ascending)
  - `-V, --version`: Print version info and exit
  - Handle invalid options with usage message

### 1.4 Memory Management
- [ ] Allocate process array dynamically
- [ ] Free all allocated memory before exit

---

## Task 2: Configure Build System

### 2.1 Modify Makefile
- [ ] Update `Makefile` to:
  - Build `pstree` executable from `pstree.c`
  - Build `pstree-test` executable from `tests.c` + `testkit.c` + `pstree.c`
  - Add `test` target to run tests with `TK_VERBOSE=1`
  - Add `clean` target

### 2.2 Build Targets
```
pstree      - main executable (pstree.c)
pstree-test - test executable (tests.c + testkit.c + pstree.c)
test        - run tests (TK_VERBOSE=1 ./pstree-test)
clean       - remove build artifacts
```

---

## Task 3: Test Execution

### 3.1 Build and Run
```bash
make clean && make
./pstree           # Run without args
./pstree -p        # Show PIDs
./pstree -n        # Numeric sort
./pstree -V        # Version
./pstree -p -n     # Combined options
```

### 3.2 Run Tests
```bash
make test
# or
TK_VERBOSE=1 ./pstree-test
```

---

## Output Format Details

The second format (vertical lines):
```
process_name
 |
 +--child1-
 |
 +--child2-
```

- Root process: just name (optionally with PID)
- First child prefix: ` |` then newline, then ` +--`
- Last child prefix: `  ` (spaces) then newline, then ` +--`
- Middle child prefix: ` |` then newline, then ` +--`
- When showing PIDs: `name(pid)` or `name(pid)-` for children

---

## Dependencies
- `/proc/<pid>/comm` - process command name
- `/proc/<pid>/stat` - process status with PPID
- Standard C library: `stdio.h`, `stdlib.h`, `dirent.h`, `ctype.h`, `string.h`, `unistd.h`, `getopt.h`
