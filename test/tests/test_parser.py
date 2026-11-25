"""Parser tests: run the parser driver over a source file, compare the
AST dump.
"""

import pytest

from helpers import compare_outputs, load_cases, run_program


@pytest.mark.parametrize("src,out,expected_code", load_cases("parser"))
def test_parser(src, out, expected_code, build_driver):
    print(src.read_text().rstrip())
    binary = build_driver("parser")
    proc = run_program(binary, src)
    compare_outputs(proc, out, expected_code)
