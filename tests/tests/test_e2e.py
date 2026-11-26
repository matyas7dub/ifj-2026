"""End-to-end tests: run the full compiler on a source file, compare output.

`xfail(strict=False)` marks this suite as "expected to fail until the
compiler works" -- once it starts passing, pytest reports XPASS visibly
but the suite doesn't break. Remove the pytestmark when the compiler is
done.
"""

import os

import pytest

from conftest import BUILD_DIR
from helpers import compare_outputs, load_e2e_cases, run_program


@pytest.mark.parametrize("src,input,out,expected_code", load_e2e_cases())
def test_e2e(src, input, out, expected_code, compiler_binary, interpreter_binary):
    print(src.read_text().rstrip())

    ifjcode_path = BUILD_DIR / "e2e" / (str(src.stem) + ".IFJcode")
    comp = run_program(compiler_binary, src)
    assert comp.returncode == 0, (
        f"failed to compile .ifj source code:\n{comp.stderr or 'empty stderr'}"
    )
    os.makedirs(ifjcode_path.parent, exist_ok=True)
    with open(ifjcode_path, "+w") as f:
        f.write(comp.stdout)

    intp = run_program(interpreter_binary, input, args=(str(ifjcode_path),))
    compare_outputs(intp, out, expected_code)
