# AGENTS.md

Instructions for agents (and humans) writing module drivers and test cases.
Read `README.md` first for the overall design and the workflow commands.

## Golden rules

- **Cases are data.** A test case is only files in `cases/<module>/`; pytest
  never compiles anything. Adding a case must not require code changes.
- **Failures are information, not noise.** Do not skip, xfail or rename a
  failing case to make the suite green. A failing case is the tracker for a
  known bug or an unimplemented feature and turns green when the code catches
  up. There is no parking mechanism.
- **One case, one behavior.** Every case should isolate exactly one thing and
  be named after it, so `python -m pytest -k <name>` points straight at it.
- **Expected outputs are reviewed, never blindly accepted.** Generate `.out`
  with the driver, then read it against the grammar/specification before
  committing. If the output is wrong, the case (or the code) is wrong.

## Case files

| file          | meaning                                    |
| ------------- | ------------------------------------------ |
| `<name>.ifj`  | input source, piped to the binary's stdin  |
| `<name>.out`  | expected stdout (optional, default: empty) |
| `<name>.code` | expected exit code (optional, default: 0)  |

Naming conventions:

- The case name is the test id; make it describe the tested behavior
  (`unterminated_string`, `double_two_dots`, `call_nested`).
- **`err_` prefix**: the input is invalid and the binary under test must exit
  with a non-zero code (`.code` holds the expected error number, stdout must
  be empty). The prefix makes this contract visible at a glance.
- Do not use transient prefixes (`todo_`, `bug_`, `wip_`, leading `_`).
  A case is either passing or a deliberate, visible failure.

Writing cases:

- **Isolate behavior.** Do not combine unrelated features in one case; if it
  fails you shouldn't have to guess which feature broke. Split instead.
- **Beware unimplemented features.** If the parser doesn't support calls yet,
  a "declaration" case that happens to contain `f(1)` fails for the wrong
  reason. Keep cases clear of features outside the one under test; if you
  want to pin down the future behavior of an unimplemented feature, write a
  dedicated minimal case for it (it will fail until implemented).
- **Minimal reproducers.** When you find a bug, add the smallest program that
  triggers it, with the correct expected output. Trim everything the bug
  doesn't need. Keep it in the suite as a failing case.
- Error cases: assert only what the case is about (the exit code); their
  stdout must stay empty, diagnostics go to stderr and are not checked.
- Valid cases: default exit code is 0, no `.code` file needed.
- Keep `.ifj` files minimal: no dead code, no unnecessary comments unless the
  case tests comment handling.

## Writing a module driver

A driver is a standalone C binary exposing one module through a text
interface, living in `drivers/<module>_driver.c`. The root makefile's
`drivers` target compiles every `*_driver.c` into `build/<module>_driver`
(linking all of `src/`), so nothing needs to be registered anywhere.

Contract:

- **Filter semantics:** IFJ source on `stdin`, module state dumped on
  `stdout`, human diagnostics on `stderr`. Exit code is the module's error
  code (e.g. a parser driver that hits a syntax error dies via
  `error_exit(SYNTAX_ERR)` and prints nothing on stdout).
- **Determinism:** the stdout dump is the test oracle. One item per line,
  stable ordering, no addresses, no timings, no locale-dependent output.
  Prefix lines with what they are (`func f() -> Int`) so diffs stay readable.
- **Composition:** dump nested structures recursively (expressions as
  S-expressions like `(BinaryAdd (+) (IntegerLiteral 1) ...)`) so that
  composed inputs produce composable output.
- **Flags:** accept optional arguments for verbosity or mocking other
  modules, but the default invocation (what `run_program` does) must need no
  flags. Anything that is not the dump goes to `stderr`.
- Follow the existing pattern: read input with `string_malloc`/`string_input`
  from `input.h`, run the module, print the dump, then free. See
  `scanner_driver.c` and `parser_driver.c` for reference.
- Keep it warning-free under `-Wall -Wextra` and formatted with
  `clang-format` (the repo `.clang-format`).

Python side is one small file: `tests/test_<module>.py` mirroring
`test_scanner.py`, using `load_cases("<module>")`, `run_program` and
`build_driver("<module>")` (the fixture xfails cleanly while the driver
source or binary is missing).

## Changing a dump format

The dump format is part of the test contract. If you change it (driver or
module output), regenerate the affected `.out` files in the same commit —
`for f in cases/<module>/*.ifj; do test/build/<module>_driver < $f >
${f%.ifj}.out; done` — and re-read the diff to confirm the new format is
sane. Never mix a format change with unrelated case additions.

## Checklist: adding a whole module

1. `drivers/<module>_driver.c` — the text interface (see above).
2. `cases/<module>/` — cases, isolated per behavior, `err_` for error paths.
3. `tests/test_<module>.py` — parametrized runner using the helpers.
4. `make -C .. drivers && python -m pytest tests/test_<module>.py -v`.
