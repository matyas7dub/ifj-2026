"""Scanner tests: run the scanner driver over a source file, compare the
token dump.
"""

import pytest

from helpers import compare_outputs, load_cases, run_program


@pytest.mark.parametrize("src,out,expected_code", load_cases("scanner"))
def test_scanner(src, out, expected_code, build_driver):
    print(src.read_text().rstrip())
    binary = build_driver("scanner")
    proc = run_program(binary, src)
    compare_outputs(proc, out, expected_code)
