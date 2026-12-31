export PATH := $(CURDIR)/.venv/bin:$(PATH)
export ASTRO_TELEMETRY_DISABLED := 1
.PHONY: setup doctor sim build build-all test test-ui lint backup flash-eego monitor website website-build upstream-check clean
setup:
	git submodule update --init --recursive
	@test -x .venv/bin/python || python3.13 -m venv .venv
	.venv/bin/python -m pip install -r config/tools.txt
	python3 scripts/firmware.py index website/public/firmware
	cd website && pnpm install --frozen-lockfile && pnpm exec playwright install firefox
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
	cd website && pnpm test
lint:
	git diff --check
	python3 -m compileall -q scripts/pocket.py scripts/firmware.py scripts/usb.py tests simulator
	cd website && pnpm check
backup flash-eego monitor:
	python3 scripts/usb.py $@
website:
	cd website && pnpm dev --host 127.0.0.1
website-build:
	cd website && pnpm build
clean:
	python3 -c 'from pathlib import Path; import shutil; [shutil.rmtree(p) for p in map(Path, (".pio/build","build/test","website/dist")) if p.is_dir()]'
