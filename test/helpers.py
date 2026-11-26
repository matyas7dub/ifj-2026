"""Shared utilities for the test suite.

Case file convention (both for drivers and end-to-end tests):

    <name>.ifj   -- input source, piped to the binary's stdin
    <name>.out   -- expected stdout (optional, defaults to empty)
    <name>.code  -- expected exit code (optional, defaults to 0)
"""

import difflib
import re
import shutil
import subprocess
from pathlib import Path

import pytest

TEST_DIR = Path(__file__).resolve().parent
RUN_TIMEOUT = 15  # seconds
MEMCHECK_TIMEOUT = 120  # valgrind is much slower than a native run

MEMCHECK = False
VALGRIND_LEAK_RECORD = re.compile(
    r"^==\d+==\s+[\d,]+ bytes in [\d,]+ blocks? are "
    r"(?:definitely|indirectly|possibly) lost\b"
)


def set_memcheck(enabled: bool) -> None:
    """Enable/disable wrapping every run_program() invocation in valgrind."""
    global MEMCHECK
    if enabled and shutil.which("valgrind") is None:
        raise pytest.UsageError("--memcheck requires valgrind to be installed")
    MEMCHECK = enabled


def load_cases(relative_dir: str):
    """Collect test cases from test/cases/<relative_dir>/ for use with parametrize."""
    directory = TEST_DIR / "cases" / relative_dir
    cases = []
    for src in sorted(directory.glob("*.ifj")):
        code_file = src.with_suffix(".code")
        expected_code = int(code_file.read_text().strip()) if code_file.exists() else 0
        cases.append(
            pytest.param(src, src.with_suffix(".out"), expected_code, id=src.stem)
        )
    return cases


def load_e2e_cases():
    """Collect test cases from test/cases/e2e/ for use with parametrize."""
    directory = TEST_DIR / "cases" / "e2e"
    cases = []
    for src in sorted(directory.glob("*.ifj")):
        code_file = src.with_suffix(".code")
        expected_code = int(code_file.read_text().strip()) if code_file.exists() else 0
        cases.append(
            pytest.param(
                src,
                src.with_suffix(".in"),
                src.with_suffix(".out"),
                expected_code,
                id=src.stem,
            )
        )
    return cases


def diff_out(expected: str, run: subprocess.CompletedProcess) -> None:
    """Compare program stdout to the expected text; raise a compact diff.

    Raises AssertionError directly (instead of `assert a == b, msg`) so
    pytest doesn't append its own redundant inline comparison.
    """
    if expected == run.stdout:
        return

    if expected.rstrip("\n") == run.stdout.rstrip("\n"):
        raise AssertionError("matches except for trailing newline(s)")

    msg: str = "mismatched outputs\n"
    if expected == "":
        msg = "unexpected output\n"
    elif run.stdout == "":
        msg = "no output\n"

    if run.returncode != 0:
        msg += f"exit code: {run.returncode}\n"

    if run.stderr:
        msg += f"stderr:\n{run.stderr}\n"

    lines = difflib.ndiff(expected.splitlines(), run.stdout.splitlines())
    raise AssertionError(msg + "\n".join(["diff:", *lines]))


def compare_outputs(
    run: subprocess.CompletedProcess, out: Path, expected_code: int
) -> None:
    """Compare program outputs to the expected outputs; raise a compact diff."""
    if expected_code == 0 and not out.exists():
        pytest.xfail("No expected output and success error code")

    if expected_code != 0:
        if run.stdout == "":
            assert run.returncode == expected_code, f"expected error {expected_code}"
        else:
            assert run.returncode == expected_code, (
                f"expected error {expected_code}, got output:\n{run.stdout}"
            )

    expected = out.read_text() if out.exists() else ""
    diff_out(expected, run)

    assert run.returncode == expected_code, "wrong exit code after correct output"


def wrap_command(binary: Path, args: tuple[str, ...]) -> list[str]:
    command = [str(binary), *map(str, args)]
    if not MEMCHECK:
        return command

    return [
        "valgrind",
        "--tool=memcheck",
        "--leak-check=full",
        "--show-leak-kinds=definite,indirect,possible",
        "--track-origins=yes",
        "--quiet",
        *command,
    ]


def check_leaks(binary: Path, result: subprocess.CompletedProcess) -> None:
    """Fail the current test if valgrind reported a leak."""
    leaks = [
        line for line in result.stderr.splitlines() if VALGRIND_LEAK_RECORD.match(line)
    ]
    if not leaks:
        return

    raise AssertionError(
        f"valgrind detected memory leaks in {binary.name}\n\n{result.stderr}"
    )


def run_program(
    binary: Path, src: Path, args: tuple[str, ...] = ()
) -> subprocess.CompletedProcess:
    """Run a binary as a filter: case source on stdin, results on stdout/stderr.

    Extra command-line arguments (e.g. driver flags for mocking
    dependencies) are passed through to the binary. When --memcheck is
    enabled, the binary is executed under valgrind and leaks fail the test.
    """
    result = subprocess.run(
        wrap_command(binary, args),
        input=src.read_text(encoding="utf-8") if src.exists() else "",
        capture_output=True,
        text=True,
        timeout=MEMCHECK_TIMEOUT if MEMCHECK else RUN_TIMEOUT,
        check=False,
    )
    if MEMCHECK:
        check_leaks(binary, result)

    return result
