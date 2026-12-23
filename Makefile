.DEFAULT_GOAL := help
.PHONY: help configure build dev test test-one check format lint screenshots clean

help:
	@echo "make build            build Keek"
	@echo "make dev              build Keek and use it in Dolphin until Ctrl+C"
	@echo "make test             build and run every test"
	@echo "make test-one T=zoom  build and run one test"
	@echo "make check            format, lint and run the unit tests"
	@echo "make format           format the C++"
	@echo "make lint             lint the QML"
	@echo "make screenshots      render every sample file to one page"
	@echo "make clean            delete the build folder"

configure:
	cmake --preset dev

build:
	cmake --workflow --preset build

dev: build
	@build/bin/keek quit 2>/dev/null || true
	KEEK_SHORTCUT_SCRIPT=$(CURDIR)/scripts/dolphin-shortcut.sh build/bin/keekd

test:
	cmake --workflow --preset test

test-one:
	@test -n "$(T)" || { echo "Name a test, such as: make test-one T=zoom" >&2; exit 1; }
	$(MAKE) build
	ctest --preset dev --no-tests=error -R '^$(T)$$'

check:
	$(MAKE) format
	$(MAKE) lint
	$(MAKE) build
	ctest --preset dev -L unit

format: configure
	cmake --build --preset dev --target clang-format

lint: configure
	cmake --build --preset dev --target all_qmllint

screenshots: configure
	cmake --build --preset dev --target screenshot-page

clean:
	rm -rf build
