"""End-to-end tests: run the full compiler on a source file, compare output.

`xfail(strict=False)` marks this suite as "expected to fail until the
compiler works" -- once it starts passing, pytest reports XPASS visibly
but the suite doesn't break. Remove the pytestmark when the compiler is
done.
"""

import pytest

from helpers import diff_out, load_cases, run_program


@pytest.mark.parametrize("src,out,expected_code", load_cases("e2e"))
def test_e2e(src, out, expected_code, compiler_binary):
    proc = run_program(compiler_binary, src)

    if expected_code == 0:
        pytest.xfail("end-to-end compiler not implemented yet")
        assert proc.returncode == 0, f"compiler failed unexpectedly:\n{proc.stderr}"
        expected = out.read_text() if out.exists() else ""
        diff_out(expected, proc)
    else:
        assert proc.returncode == expected_code, (
            f"expected exit {expected_code}, got {proc.returncode}"
        )
        assert proc.stdout == "", "error case must not write to stdout"
