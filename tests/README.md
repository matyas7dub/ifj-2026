# Test suite

Pytest based test suite for testing our IFJ26 compiler.

The core design is based on module drivers and test cases.

## Case files

Each test case is a set of files in `cases/<module>/`:

| file          | meaning                                    |
| ------------- | ------------------------------------------ |
| `<name>.ifj`  | input source, piped to the binary's stdin  |
| `<name>.out`  | expected stdout (optional, default: empty) |
| `<name>.code` | expected exit code (optional, default: 0)  |

Error cases: `.code` holds the error number and stdout **must** be empty.

## Drivers

Each module has a C driver which provides a text interface to the module.
The `drivers` target of the root makefile compiles these source files into
standalone binaries in `test/build/`.

Pytest never compiles anything; it only runs the prebuilt binaries and
xfails when one is missing. Editor tooling like clangd gets its flags from
`compile_commands.json`, generated with `bear -- make drivers` or similar.

The expected interface is IFJ source code on `stdin` and module state/output on
`stdout`. Arguments can be used to tweak behavior like verbosity or mocking other
modules. If you need to print other diagnostics, those should go on `stderr`.

## Workflow

```sh
python3 -m venv .venv
source .venv/bin/activate
pip install -r requirements.txt

make -C .. drivers                      # build compiler + drivers
python -m pytest              # everything
python -m pytest tests/test_scanner.py -v
python -m pytest -k unterm    # filter by case name
python -m pytest --memcheck   # run binaries under valgrind, fail on leaks
```

`--memcheck` requires valgrind and wraps every binary executed by
`run_program()` in it. A test fails if valgrind reports any definitely,
indirectly or possibly lost memory.

## Extending the test suite

Adding a test means adding `.ifj` (+ `.out` / `.code`) files.
No code changes are necessary, unless you are adding a whole module.
In that case you will need to also add:

- a driver for this module like `drivers/<module>_driver.c`
- a python test in `tests/test_<module>.py`

All binaries under test are filters: `stdin -> stdout/stderr`.
This is because the specification asks for the compiler to behave
like this, so modules can't print to stdout anyways.

To pass driver flags for specific cases, extend the test to call
`run_program(binary, src, args=("--flag",))` (see `helpers.py`).
