export PATH := $(CURDIR)/.venv/bin:$(PATH)
.PHONY: setup doctor sim build build-all test test-ui lint backup flash-eego monitor upstream-check clean
setup:
	git submodule update --init --recursive
	@test -x .venv/bin/python || python3.13 -m venv .venv
	.venv/bin/python -m pip install -r config/tools.txt
doctor:
	python3 scripts/doctor.py
sim: sim-eego
build: build-eego
sim-build-%:
	python3 scripts/pocket.py sim-build $*
sim-%:
	python3 scripts/pocket.py sim $*
build-all upstream-check:
	python3 scripts/pocket.py $@
build-%:
	python3 scripts/pocket.py build $*
test:
	PYTHONPATH=scripts python3 -m unittest discover -s tests
	cmake -S test -B build/test
	cmake --build build/test -j 6
	ctest --test-dir build/test --output-on-failure -j 6
test-ui: sim-build-eego
	PYTHONPATH=scripts python3 tests/ui.py
lint:
	git diff --check
	python3 -m compileall -q scripts/pocket.py scripts/firmware.py scripts/usb.py tests simulator
backup flash-eego monitor:
	python3 scripts/usb.py $@
clean:
	python3 -c 'from pathlib import Path; import shutil; [shutil.rmtree(p) for p in map(Path, (".pio/build","build/test")) if p.is_dir()]'
