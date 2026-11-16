PY := .venv/bin/python

.PHONY: all format lint clean

all:
	$(PY) -m pytest || true

memcheck:
	$(PY) -m pytest --memcheck

format:
	ruff format .

lint: format
	ruff check .

clean:
	rm -rf build .pytest_cache __pycache__ ./**/__pycache__
