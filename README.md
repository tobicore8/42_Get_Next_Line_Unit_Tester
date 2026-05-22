# get_next_line — Unit Test

A test suite for the 42 `get_next_line` project.  
Tests cover common cases, edge cases, and the critical buffer overflow bug that causes SIGSEGV under Moulinette.

---

## Setup

Copy `gnl_test.c` into your `get_next_line` project folder:

```
your_gnl_project/
├── get_next_line.c
├── get_next_line.h
├── get_next_line_utils.c
└── gnl_test.c        ← paste here
```

---

## Compile & Run

Always test with multiple `BUFFER_SIZE` values. The Moulinette does.

```bash
# BUFFER_SIZE 1 — one byte per read, slowest path
cc -Wall -Wextra -Werror -D BUFFER_SIZE=1 \
   get_next_line.c get_next_line_utils.c gnl_test.c -o gnl_test && ./gnl_test

# BUFFER_SIZE 5 — triggers the two-newlines-in-one-chunk bug
cc -Wall -Wextra -Werror -D BUFFER_SIZE=5 \
   get_next_line.c get_next_line_utils.c gnl_test.c && ./gnl_test

# BUFFER_SIZE 42 — default used in many evaluations
cc -Wall -Wextra -Werror -D BUFFER_SIZE=42 \
   get_next_line.c get_next_line_utils.c gnl_test.c -o gnl_test && ./gnl_test

# BUFFER_SIZE 9999 — large buffer
cc -Wall -Wextra -Werror -D BUFFER_SIZE=9999 \
   get_next_line.c get_next_line_utils.c gnl_test.c -o gnl_test && ./gnl_test
```

---

## With AddressSanitizer (recommended)

AddressSanitizer catches buffer overflows that would otherwise cause silent memory corruption or a delayed SIGSEGV.

```bash
cc -Wall -Wextra -Werror -D BUFFER_SIZE=5 \
   -fsanitize=address,undefined \
   get_next_line.c get_next_line_utils.c gnl_test.c -o gnl_test && ./gnl_test
```

If your code is correct, no `ERROR: AddressSanitizer` output appears.

---

## What is tested

| # | Test | What it catches |
|---|------|-----------------|
| 1 | Normal file, multiple lines | Basic functionality |
| 2 | No `\n` at end of file | EOF handling |
| 3 | Empty file | NULL return on empty input |
| 4 | Single `\n` | Empty line handling |
| 5 | Multiple consecutive `\n` | Empty lines in sequence |
| 6 | Invalid fd (`-1`, `999`) | Error handling |
| 7 | Two `\n` in one read chunk | **Critical buffer overflow** |
| 8 | Line longer than `BUFFER_SIZE` | Multi-read line assembly |
| 9 | stdin | Manual test, see note in output |
| 10 | Exactly `BUFFER_SIZE` chars before `\n` | Boundary condition |
| 11 | 100 short lines | Consistency over many calls |

---

## The critical bug (Test 7)

If your static buffer is declared as `static char buf[BUFFER_SIZE]`, your implementation has a buffer overflow that Moulinette will find.

**How it happens:**  
When a single `read()` call delivers two `\n` characters, the remainder after the first `\n` gets stored back into `buf`. That remainder can contain a `\n` itself. On the next call, `read()` appends new data — and the total content after extracting the next line can be exactly `BUFFER_SIZE` bytes long. Writing that plus a null terminator into `buf[BUFFER_SIZE]` writes one byte out of bounds.

Moulinette reports this as:
```
basic_tests: Execution ended by unrecoverable error (SIGSEGV)
```

**The fix:** Use `static char *buf` (a pointer to heap-allocated memory) instead of `static char buf[BUFFER_SIZE]` (a fixed-size array). The stash has no fixed size limit — it must grow dynamically.

---

## Note

`gnl_test.c` is not submitted with your project. It is a development tool only.  
Do not add it to your git repository for the 42 evaluation.
