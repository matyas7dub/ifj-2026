"""Fixtures for prebuilt binaries.

pytest never compiles anything; run `make drivers` before running the tests.
Missing binaries are handled gracefully with XFAIL.
"""

import warnings
from pathlib import Path

import pytest

import helpers

TEST_DIR = Path(__file__).resolve().parent
ROOT = TEST_DIR.parent
BUILD_DIR = TEST_DIR / "build"
COMPILER_BINARY = BUILD_DIR / "ifj-compiler"
CASE_DIR = TEST_DIR / "cases"


def pytest_addoption(parser):
    parser.addoption(
        "--memcheck",
        action="store_true",
        default=False,
        help="run test binaries under valgrind and fail on memory leaks",
    )


def pytest_configure(config):
    helpers.set_memcheck(config.getoption("--memcheck"))


@pytest.fixture(scope="session")
def compiler_binary() -> Path:
    """Full compiler binary built by the root makefile (`make build`)."""
    if not COMPILER_BINARY.exists():
        pytest.fail("compiler binary missing; run `make drivers` first")
    return COMPILER_BINARY


@pytest.fixture(scope="session")
def interpreter_binary() -> Path:
    """Reference interpreter from the build directory (distributed separately)."""
    path = next(BUILD_DIR.glob("ic26int*"), None)
    if path is None:
        pytest.fail("interpreter binary missing; download from Moodle first")
    else:
        return path


@pytest.fixture(scope="session")
def build_driver():
    """Locator for component drivers built by `make drivers` into test/build.

    Usage inside a test:  binary_path = build_driver("scanner")
    """

    def _locate(name: str) -> Path:
        driver_src = TEST_DIR / "drivers" / f"{name}_driver.c"
        if not driver_src.exists():
            pytest.xfail(
                f"{name} doesn't have an implemented driver"
                + f"\n({driver_src.relative_to(TEST_DIR)} missing)"
            )

        binary = BUILD_DIR / f"{name}_driver"
        if not binary.exists():
            pytest.xfail(f"{name}_driver not built; run `make drivers` first")
        return binary

    return _locate


def lint_cases():
    for file in CASE_DIR.glob("**/*"):
        if not file.is_file():
            continue

        if file.parent.stem == "e2e":
            # e2e tests don't have to be finished yet
            continue

        relative = file.relative_to(CASE_DIR)
        case = str(relative.with_suffix(""))
        is_err = file.stem.startswith("err_")

        if file.read_text() == "":
            warnings.warn(f"file {relative} is empty")

        match file.suffix:
            case ".ifj":
                out = file.with_suffix(".out")
                code = file.with_suffix(".code")

                if is_err and not code.exists():
                    warnings.warn(f"error case {case} is missing a return code")
                elif not is_err and code.exists():
                    warnings.warn(f"error case {case} is missing the err_ prefix")

                if not out.exists() and not code.exists():
                    warnings.warn(f"case {case} has no expected outputs")
            case ".out" | ".code":
                parent = file.with_suffix(".ifj")
                if not parent.exists():
                    warnings.warn(f"file {relative} has no parent .ifj file")
            case _:
                warnings.warn(f"file {relative} has an unexpected extension")


lint_cases()
