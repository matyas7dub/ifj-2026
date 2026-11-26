"""Semantic tests: run the semantic driver over a source file, compare the
symtable dump and the type-annotated AST.
"""

import pytest

from helpers import compare_outputs, load_cases, run_program


@pytest.mark.parametrize("src,out,expected_code", load_cases("semantic"))
def test_semantic(src, out, expected_code, build_driver):
    print(src.read_text().rstrip())
    # the driver source is test/drivers/sem_driver.c
    binary = build_driver("sem")
    proc = run_program(binary, src)
    compare_outputs(proc, out, expected_code)
