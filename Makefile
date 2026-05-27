SHELL := /bin/bash

IMAGE ?= cpp-grep:dev
GCC_MAJOR := $(shell if command -v gcc >/dev/null 2>&1; then (gcc -dumpfullversion 2>/dev/null || gcc -dumpversion) | cut -d. -f1; fi)
GCOV_TOOL ?= $(shell if [ -n "$(GCC_MAJOR)" ] && command -v gcov-$(GCC_MAJOR) >/dev/null 2>&1; then echo gcov-$(GCC_MAJOR); else echo gcov; fi)
COVERAGE_BUILD := build/coverage
COVERAGE_INFO := $(COVERAGE_BUILD)/coverage.info
COVERAGE_HTML := $(COVERAGE_BUILD)/coverage-html
COVERAGE_CAPTURE_DIRS := --directory $(COVERAGE_BUILD)/CMakeFiles/cppgrep_lib.dir --directory $(COVERAGE_BUILD)/CMakeFiles/cpp-grep.dir
LCOV_GCOV := --gcov-tool $(GCOV_TOOL)
LCOV_IGNORE := --ignore-errors mismatch,negative,gcov,source,unused

.PHONY: help
help:
	@echo "Available targets:"
	@echo "  make debug        Configure, build, and test Debug preset"
	@echo "  make test         Build and test Debug preset"
	@echo "  make release      Configure and build Release preset"
	@echo "  make asan         Configure, build, and test ASAN preset with clang-18"
	@echo "  make tsan         Configure, build, and test TSAN preset with clang-18"
	@echo "  make ubsan        Configure, build, and test UBSAN preset with clang-18"
	@echo "  make coverage     Configure, build, test, and print lcov coverage with gcc/g++ >= 14"
	@echo "  make docker       Build Docker image and run --help smoke test"
	@echo "  make checks       Run whitespace and conflict-marker checks"
	@echo "  make prepush      Run checks, Debug tests, and Docker smoke test"
	@echo "  make clean        Remove preset build directories"

.PHONY: debug
debug:
	cmake --workflow --preset debug

.PHONY: test
test:
	cmake --preset debug
	cmake --build --preset debug
	ctest --preset debug

.PHONY: release
release:
	cmake --workflow --preset release

.PHONY: asan
asan: check-clang18
	cmake --workflow --preset asan

.PHONY: tsan
tsan: check-clang18
	cmake --workflow --preset tsan

.PHONY: ubsan
ubsan: check-clang18
	cmake --workflow --preset ubsan

.PHONY: coverage
coverage: check-gcc-version check-lcov
	cmake --preset coverage
	cmake --build --preset coverage
	find $(COVERAGE_BUILD) -name '*.gcda' -delete
	ctest --preset coverage
	lcov --capture $(COVERAGE_CAPTURE_DIRS) $(LCOV_GCOV) $(LCOV_IGNORE) --output-file $(COVERAGE_BUILD)/coverage_full.info
	PROJECT_ROOT=$$(pwd); \
	lcov --extract $(COVERAGE_BUILD)/coverage_full.info "$$PROJECT_ROOT/src/*" "$$PROJECT_ROOT/include/*" $(LCOV_IGNORE) --output-file $(COVERAGE_INFO)
	lcov --summary $(COVERAGE_INFO)
	@if command -v genhtml >/dev/null 2>&1; then \
		genhtml $(COVERAGE_INFO) --output-directory $(COVERAGE_HTML) >/dev/null; \
		echo "HTML coverage report: $(COVERAGE_HTML)/index.html"; \
	else \
		echo "genhtml not found; text coverage report is available at $(COVERAGE_INFO)"; \
	fi

.PHONY: docker-build
docker-build:
	docker build -t $(IMAGE) .

.PHONY: docker-smoke
docker-smoke: docker-build
	docker run --rm $(IMAGE) --help

.PHONY: docker
docker: docker-smoke

.PHONY: checks
checks:
	git diff --check
	! rg -n "^(<<<<<<<|=======|>>>>>>>)" -g '!build*/' .

.PHONY: check-clang18
check-clang18:
	@command -v clang-18 >/dev/null || { echo "clang-18 is required for sanitizer presets"; exit 1; }
	@command -v clang++-18 >/dev/null || { echo "clang++-18 is required for sanitizer presets"; exit 1; }

.PHONY: check-gcc-version
check-gcc-version:
	@command -v gcc >/dev/null || { echo "gcc is required for coverage preset"; exit 1; }
	@command -v g++ >/dev/null || { echo "g++ is required for coverage preset"; exit 1; }
	@command -v $(GCOV_TOOL) >/dev/null || { echo "$(GCOV_TOOL) is required for coverage capture"; exit 1; }
	@gcc_major="$$(gcc -dumpfullversion 2>/dev/null || gcc -dumpversion)"; \
	gcc_major="$$(echo $$gcc_major | cut -d. -f1)"; \
	gxx_major="$$(g++ -dumpfullversion 2>/dev/null || g++ -dumpversion)"; \
	gxx_major="$$(echo $$gxx_major | cut -d. -f1)"; \
	if [ "$$gcc_major" -lt 14 ] || [ "$$gxx_major" -lt 14 ]; then \
		echo "GCC >= 14 is required for coverage preset, found gcc $$gcc_major g++ $$gxx_major"; \
		exit 1; \
	fi; \
	gcov_version="$$($(GCOV_TOOL) --version 2>/dev/null | head -n 1)"; \
	gcov_major="$$(echo "$$gcov_version" | sed -E 's/^[^0-9]*([0-9]+)\..*/\1/')"; \
	if [ "$$gcov_major" != "$$gcc_major" ]; then \
		echo "$(GCOV_TOOL) must match gcc major version $$gcc_major, found: $$gcov_version"; \
		echo "Try: GCOV_TOOL=gcov-$$gcc_major make coverage"; \
		exit 1; \
	fi

.PHONY: check-lcov
check-lcov:
	@command -v lcov >/dev/null || { echo "lcov is required for coverage target"; exit 1; }

.PHONY: prepush
prepush: checks test docker

.PHONY: clean
clean:
	rm -rf build/debug build/release build/asan build/tsan build/ubsan build/coverage
