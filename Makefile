# Local equivalent of the GitHub Actions release.yml and dotests.yml workflows.
#
# Bootstrap compiler downloads:
#
#   Static x86-64 FTLC/LZCC compiler:
#     - https://github.com/robang74/ftlc/releases/latest
#   GCC C++ toolchain (g++ 14+):
#     - https://anaconda.org/conda-forge/gxx_linux-64
#   LLVM/Clang C++ toolchain (clang 15+ recommended):
#     - https://apt.llvm.org/
#
# Use CXX=/path/to/g++-14, clang, or clang++ as appropriate. Compiler family
# is detected from CXX --version so the host flags can match each frontend.
# A static FTLC/LZCC binary may also be selected as CXX when suitable.
#
#   make tests    Build x64-linux/normal and run/package the CI test suites.
#   make release  Build the complete release target/variant matrix.
#   make asan CXX=g++|clang++  Build an ASan-instrumented lzcc for compiler debugging.
#   make all      Run tests first, then append only the missing release assets.
#
.DEFAULT_GOAL := all
SHELL := /bin/bash
.SHELLFLAGS := -euo pipefail -c
.ONESHELL:
.NOTPARALLEL:
.DELETE_ON_ERROR:

ifeq ($(origin CXX),default)
CXX := $(shell command -v g++-14 >/dev/null 2>&1 && echo g++-14 || echo g++)
endif

DESTDIR ?= output
BUILD_DIR ?= build
EXPECTED_OK ?= 414
HOST_CXXFLAGS ?= -std=$(HOST_CXX_STD) -O2
STAGE0_CXXFLAGS ?= -std=$(HOST_CXX_STD) -O0 -w
FTLC_FLAGS ?= -std=c++23 -O3 -Wall -Wextra
WARN_FLAGS ?= -Wno-unused-parameter -Wno-padding -Wno-unused-function -Wno-unused-field

GEN_DIR := $(BUILD_DIR)/gen
ASAN_BUILD_DIR ?= $(BUILD_DIR)/asan
ASAN_GEN_DIR := $(ASAN_BUILD_DIR)/gen
ASAN_CXXFLAGS ?= -std=$(HOST_CXX_STD) -O1 -g -fsanitize=address -fno-omit-frame-pointer -fno-optimize-sibling-calls
RTMEMO_DIR := $(BUILD_DIR)/rtmemo
TESTS_OUT := $(DESTDIR)/tests
TESTS_LOGS := $(TESTS_OUT)/logs
TESTS_META := $(TESTS_OUT)/meta

VERSION := $(shell sed -n 's/.*ftlc_public_version = "\([^"]*\)".*/\1/p' src/version.h | head -n1)
HEAD_SHA := $(shell git rev-parse HEAD 2>/dev/null || echo unknown)
BRANCH_NAME := $(shell git symbolic-ref --quiet --short HEAD 2>/dev/null || printenv GITHUB_HEAD_REF || printenv GITHUB_REF_NAME || printf '%s' detached)
SHORT_SHA := $(shell printf '%s' "$(HEAD_SHA)" | cut -c1-7)
TEST_PACKAGE := lzcc-$(VERSION)-$(SHORT_SHA)-x86_64-linux
TEST_LOG_ARCHIVE := tests-$(VERSION)-$(SHORT_SHA)-logs.tgz
# Detect Clang from its own --version banner. GCC-compatible compiler drivers
# that do not identify themselves as Clang use the GCC dumpversion interface.
CXX_BANNER := $(shell $(CXX) --version 2>/dev/null | head -n1)
CXX_FAMILY := $(shell if echo "$(CXX_BANNER)" | grep -qi clang; then echo clang; elif test -n "$$($(CXX) -dumpfullversion -dumpversion 2>/dev/null)"; then echo gcc; else echo other; fi)
ifeq ($(CXX_FAMILY),clang)
CXX_VERSION := $(shell echo "$(CXX_BANNER)" | grep -oE '[0-9]+([.][0-9]+)*' | head -n1)
HOST_CXX_STD ?= c++2b
HOST_WARN_FLAGS ?= -Wno-unused-parameter -Wno-padded -Wno-unused-function -Wno-unused-private-field
else
CXX_VERSION := $(shell $(CXX) -dumpfullversion -dumpversion 2>/dev/null | head -n1)
HOST_CXX_STD ?= c++23
HOST_WARN_FLAGS ?= -Wno-unused-parameter -Wno-padding -Wno-unused-function -Wno-unused-field
endif
CXX_MAJOR := $(shell echo "$(CXX_VERSION)" | cut -d. -f1)

FTLC_SOURCES := $(shell find src -type f 2>/dev/null)
TRAIN_SOURCES := $(wildcard src/tools/train/*.c src/tools/train/*.cpp)

export FTLC_CACHE := 0
export FTLC_BUILD_TRACE := 0

.PHONY: all tests release asan check-toolchain check-asan-toolchain check-test-submodule info clean distclean

check-toolchain:
	@if ! command -v "$(firstword $(CXX))" >/dev/null 2>&1 && [[ ! -x "$(firstword $(CXX))" ]]; then
		echo "error: CXX compiler not found: $(CXX)" >&2; exit 2
	fi
	if [[ -n "$(CXX_MAJOR)" ]]; then
		if (( $(CXX_MAJOR) < 14 )); then
			echo "error: CXX must be GCC/Clang 14 or newer; found $(CXX_BANNER)" >&2
			echo "See the GCC/Clang toolchain links in the Makefile header." >&2; exit 2
		fi
	elif [[ "$(CXX_BANNER)" =~ [Ff][Tt][Ll][Cc]|[Ll][Zz][Cc][Cc] ]]; then
		echo "Using static compiler bootstrap: $(CXX_BANNER)"
	else
		echo "error: cannot identify compiler version for CXX=$(CXX)" >&2
		echo "Use GCC/Clang 14+ or a static FTLC/LZCC compiler." >&2; exit 2
	fi
	echo "CXX: $(CXX)"
	echo "CXX family: $(CXX_FAMILY)"
	echo "CXX version: $(CXX_BANNER)"

check-asan-toolchain: check-toolchain
	@if [[ "$(CXX_FAMILY)" != gcc && "$(CXX_FAMILY)" != clang ]]; then
		echo "error: 'make asan' requires GCC or Clang; invoke it with CXX=g++ or CXX=clang++." >&2
		exit 2
	fi

check-test-submodule:
	@set -euo pipefail
	expected=$$(git ls-tree HEAD -- tests | awk '$$1 == "160000" { print $$3 }')
	test -n "$$expected" || { echo "error: tests is not a pinned submodule in HEAD." >&2; exit 2; }
	if [[ ! -f tests/tests/run.sh ]] || [[ "$$(git -C tests rev-parse HEAD 2>/dev/null || true)" != "$$expected" ]]; then
		echo "Initializing tests submodule at $$expected"
		git submodule update --init --recursive tests
	fi
	actual=$$(git -C tests rev-parse HEAD)
	printf 'Expected tests commit: %s\nCheckout tests commit: %s\n' "$$expected" "$$actual"
	test "$$actual" = "$$expected"
	for f in tests/tests/run.sh tests/tests/driver.sh tests/tests/compat/check.sh tests/tests/cpp_object/check.sh tests/tests/daemon/check.sh; do
		test -f "$$f" || { echo "error: missing test runner: $$f" >&2; exit 2; }
	done

$(BUILD_DIR):
	mkdir -p "$@"

$(BUILD_DIR)/mkembed: src/tools/mkembed.cpp src/tools/embed.h | $(BUILD_DIR)
	$(CXX) $(HOST_CXXFLAGS) $(HOST_WARN_FLAGS) $< -o "$@"

# Keep ASan host tools and generated files separate from the normal build.
# In particular, this prevents a previous CXX=lzcc build from being reused.
$(ASAN_BUILD_DIR):
	mkdir -p "$@"

$(ASAN_BUILD_DIR)/mkembed: src/tools/mkembed.cpp src/tools/embed.h | $(ASAN_BUILD_DIR)
	$(CXX) $(HOST_CXXFLAGS) $(HOST_WARN_FLAGS) $< -o "$@"

$(ASAN_BUILD_DIR)/generated.stamp: $(ASAN_BUILD_DIR)/mkembed $(FTLC_SOURCES)
	mkdir -p "$(ASAN_GEN_DIR)"
	"$(ASAN_BUILD_DIR)/mkembed" src "$(ASAN_GEN_DIR)"
	test -s "$(ASAN_GEN_DIR)/runtime_embed.cpp"
	test -s "$(ASAN_GEN_DIR)/ftlc_src_digest.h"
	touch "$@"

$(ASAN_BUILD_DIR)/mkimage: src/tools/mkimage.cpp src/tools/embed.h $(ASAN_BUILD_DIR)/generated.stamp
	$(CXX) -std=$(HOST_CXX_STD) -O1 $(HOST_WARN_FLAGS) -Isrc -I"$(ASAN_GEN_DIR)" $< -o "$@"

$(ASAN_BUILD_DIR)/host-tools.stamp: $(ASAN_BUILD_DIR)/mkimage
	"$(ASAN_BUILD_DIR)/mkimage" "$(ASAN_GEN_DIR)/libimage.bin" "$(ASAN_GEN_DIR)/libimage_embed.cpp"
	test -s "$(ASAN_GEN_DIR)/libimage.bin"
	test -s "$(ASAN_GEN_DIR)/libimage_embed.cpp"
	test -s "$(ASAN_GEN_DIR)/libimage_embed_literal.inc"
	touch "$@"

$(ASAN_BUILD_DIR)/lzcc: $(ASAN_BUILD_DIR)/host-tools.stamp $(FTLC_SOURCES)
	$(CXX) $(ASAN_CXXFLAGS) $(HOST_WARN_FLAGS) -Isrc -I"$(ASAN_GEN_DIR)" src/unity.cpp -o "$@"

asan: check-asan-toolchain $(ASAN_BUILD_DIR)/lzcc
	echo "ASan-instrumented LZCC: $(abspath $(ASAN_BUILD_DIR)/lzcc)"
	echo "Run it with: ASAN_OPTIONS=abort_on_error=1:halt_on_error=1:detect_leaks=0 $(ASAN_BUILD_DIR)/lzcc ..."

$(BUILD_DIR)/generated.stamp: $(BUILD_DIR)/mkembed $(FTLC_SOURCES)
	mkdir -p "$(GEN_DIR)"
	"$(BUILD_DIR)/mkembed" src "$(GEN_DIR)"
	test -s "$(GEN_DIR)/runtime_embed.cpp"
	test -s "$(GEN_DIR)/ftlc_src_digest.h"
	touch "$@"

$(BUILD_DIR)/mkimage: src/tools/mkimage.cpp src/tools/embed.h $(BUILD_DIR)/generated.stamp
	$(CXX) -std=$(HOST_CXX_STD) -O1 $(HOST_WARN_FLAGS) -Isrc -I"$(GEN_DIR)" $< -o "$@"

$(BUILD_DIR)/host-tools.stamp: $(BUILD_DIR)/mkimage
	"$(BUILD_DIR)/mkimage" "$(GEN_DIR)/libimage.bin" "$(GEN_DIR)/libimage_embed.cpp"
	test -s "$(GEN_DIR)/libimage.bin"
	test -s "$(GEN_DIR)/libimage_embed.cpp"
	test -s "$(GEN_DIR)/libimage_embed_literal.inc"
	touch "$@"

$(BUILD_DIR)/stage0: $(BUILD_DIR)/host-tools.stamp $(FTLC_SOURCES)
	$(CXX) $(STAGE0_CXXFLAGS) $(HOST_WARN_FLAGS) -Isrc -I"$(GEN_DIR)" src/unity.cpp -static -o "$@"

$(BUILD_DIR)/stage1: $(BUILD_DIR)/stage0 $(FTLC_SOURCES)
	"$(BUILD_DIR)/stage0" $(FTLC_FLAGS) $(WARN_FLAGS) -Isrc -I"$(GEN_DIR)" src/unity.cpp -static -o "$@"

$(BUILD_DIR)/rtmemo.stamp: $(BUILD_DIR)/stage1 $(BUILD_DIR)/mkembed $(TRAIN_SOURCES)
	rm -rf "$(RTMEMO_DIR)"
	mkdir -p "$(RTMEMO_DIR)"
	shopt -s nullglob
	sources=(src/tools/train/*.c src/tools/train/*.cpp)
	n=0
	for source in "$${sources[@]}"; do
		for opt in -O0 -O3; do
			n=$$((n + 1))
			mkdir -p "$(RTMEMO_DIR)/$$n"
			(
				cd "$(RTMEMO_DIR)"
				FTLC_RTMEMO_RECORD="$$PWD/$$n" FTLC_NOCACHE=1 "$(abspath $(BUILD_DIR)/stage1)" "$$opt" $(WARN_FLAGS) "$(CURDIR)/$$source" -o /dev/null
			)
		done
	done
	"$(BUILD_DIR)/mkembed" --rtmemo "$(RTMEMO_DIR)" "$(GEN_DIR)"
	test -s "$(GEN_DIR)/rtmemo.inc"
	touch "$@"
	sha256sum "$(GEN_DIR)/rtmemo.inc"

$(BUILD_DIR)/stage2: $(BUILD_DIR)/rtmemo.stamp $(FTLC_SOURCES)
	memo="-DFTLC_RTMEMO_IMAGE=$$(sha256sum "$(GEN_DIR)/rtmemo.inc" | cut -c1-64)"
	"$(BUILD_DIR)/stage1" $(FTLC_FLAGS) $(WARN_FLAGS) "$$memo" -Isrc -I"$(GEN_DIR)" src/unity.cpp -static -o "$@"
	mkdir -p seed
	cp "$@" seed/ftlc
	chmod +x seed/ftlc
	file "$@"
	sha256sum "$@"

$(BUILD_DIR)/stage3: $(BUILD_DIR)/stage2 $(FTLC_SOURCES)
	memo="-DFTLC_RTMEMO_IMAGE=$$(sha256sum "$(GEN_DIR)/rtmemo.inc" | cut -c1-64)"
	"$(BUILD_DIR)/stage2" $(FTLC_FLAGS) $(WARN_FLAGS) "$$memo" -Isrc -I"$(GEN_DIR)" src/unity.cpp -static -o "$@"
	cmp "$(BUILD_DIR)/stage2" "$@"
	echo "stage2 and stage3 are byte-identical."
	file "$(BUILD_DIR)/stage1" "$(BUILD_DIR)/stage2" "$@"
	sha256sum "$(BUILD_DIR)/stage1" "$(BUILD_DIR)/stage2" "$@"

# CI-equivalent package: build only x64-linux/normal, run tests and keep logs.
tests: check-toolchain check-test-submodule $(BUILD_DIR)/stage3
	export FTLC_CACHE=0 FTLC_BUILD_TRACE=0
	memo="-DFTLC_RTMEMO_IMAGE=$$(sha256sum "$(GEN_DIR)/rtmemo.inc" | cut -c1-64)"
	WARN_FLAGS="$(WARN_FLAGS)" MEMO="$$memo" tools/build-release.sh --stage2 "$(abspath $(BUILD_DIR)/stage2)" --mkembed "$(abspath $(BUILD_DIR)/mkembed)" --out "$(abspath $(DESTDIR))" --targets x64-linux --variants normal
	cp "$(DESTDIR)/lzcc-x64-linux" "$(BUILD_DIR)/ftlc"
	chmod +x "$(BUILD_DIR)/ftlc"
	cmp "$(BUILD_DIR)/ftlc" "$(BUILD_DIR)/stage2"
	cmp "$(BUILD_DIR)/stage2" "$(BUILD_DIR)/stage3"
	test_compiler="$(abspath $(BUILD_DIR)/ftlc)"
	echo "Testing compiler: $$test_compiler (FTLC personality)"
	mkdir -p "$(TESTS_LOGS)" "$(TESTS_META)"

	set +e
	bash tests/tests/run.sh "$$test_compiler" >"$(TESTS_LOGS)/language-issue-multifile-reject.log" 2>&1
	language_rc=$$?
	bash tests/tests/driver.sh "$$test_compiler" >"$(TESTS_LOGS)/driver.log" 2>&1
	driver_rc=$$?
	bash tests/tests/compat/check.sh "$$test_compiler" >"$(TESTS_LOGS)/compat.log" 2>&1
	compat_rc=$$?
	bash tests/tests/cpp_object/check.sh "$$test_compiler" >"$(TESTS_LOGS)/cpp-object.log" 2>&1
	cpp_object_rc=$$?
	: >"$(TESTS_LOGS)/dlopen.log"
	dlopen_rc=0
	shopt -s nullglob
	sources=(tests/tests/dlopen/*.cpp)
	for source in "$${sources[@]}"; do
		name=$$(basename "$$source" .cpp)
		for opt in -O0 -O3; do
			binary="$(BUILD_DIR)/dlopen/$$name-$${opt#-}"
			mkdir -p "$(BUILD_DIR)/dlopen"
			echo "== $$source $$opt ==" >>"$(TESTS_LOGS)/dlopen.log"
			FTLC_NOCACHE=1 "$$test_compiler" -std=c++23 "$$opt" -fdlopen -pthread "$$source" -o "$$binary" >>"$(TESTS_LOGS)/dlopen.log" 2>&1
			rc=$$?
			if [[ "$$rc" -ne 0 ]]; then
				echo "COMPILE FAILED: $$source $$opt (exit $$rc)" >>"$(TESTS_LOGS)/dlopen.log"
				dlopen_rc=1
				continue
			fi
			timeout --signal=TERM --kill-after=2s 20s "$$binary" >>"$(TESTS_LOGS)/dlopen.log" 2>&1
			rc=$$?
			if [[ "$$rc" -ne 0 ]]; then
				echo "RUN FAILED: $$source $$opt (exit $$rc)" >>"$(TESTS_LOGS)/dlopen.log"
				dlopen_rc=1
			fi
		done
	done
	if bash tests/tests/daemon/check.sh "$(abspath $(BUILD_DIR)/ftlc)" >"$(TESTS_LOGS)/daemon.log" 2>&1; then
		echo success >"$(TESTS_META)/daemon-status.txt"
	else
		echo failure >"$(TESTS_META)/daemon-status.txt"
	fi
	set -e

	passed=0
	total=0
	add_counts() {
		passed=$$((passed + $$1))
		total=$$((total + $$2))
	}
	count_pair_log() {
		local log=$$1 outcome=$$2 pair=""
		local pair_re='^([0-9]+) passed, ([0-9]+) failed$$'
		if [[ -f "$$log" ]]; then pair=$$(grep -Eo '[0-9]+ passed, [0-9]+ failed' "$$log" | tail -n1 || true); fi
		if [[ "$$pair" =~ $$pair_re ]]; then
			local ok=$${BASH_REMATCH[1]} bad=$${BASH_REMATCH[2]}
			add_counts "$$ok" "$$((ok + bad))"
		elif [[ "$$outcome" -eq 0 ]]; then
			add_counts 1 1
		else
			add_counts 0 1
		fi
	}
	count_pair_log "$(TESTS_LOGS)/language-issue-multifile-reject.log" "$$language_rc"
	count_pair_log "$(TESTS_LOGS)/driver.log" "$$driver_rc"

	compat_log="$(TESTS_LOGS)/compat.log"
	compat_ok=$$(grep -Ec '^compat: (ok |known limitation confirmed:)' "$$compat_log" || true)
	compat_bad=$$(grep -Ec '^compat: (FAIL|expected known limitation .* unexpectedly passed|known limitation .* failed|cross-C exception unexpectedly propagated)' "$$compat_log" || true)
	if [[ "$$compat_rc" -ne 0 && "$$compat_bad" -eq 0 ]]; then compat_bad=1; fi
	if (( compat_ok + compat_bad == 0 )); then
		if [[ "$$compat_rc" -eq 0 ]]; then compat_ok=1; else compat_bad=1; fi
	fi
	add_counts "$$compat_ok" "$$((compat_ok + compat_bad))"

	if [[ "$$cpp_object_rc" -eq 0 ]]; then add_counts 1 1; else add_counts 0 1; fi

	dlopen_total=$$(grep -Ec '^== .* ==$$' "$(TESTS_LOGS)/dlopen.log" || true)
	dlopen_bad=$$(grep -Ec '^(COMPILE|RUN) FAILED:' "$(TESTS_LOGS)/dlopen.log" || true)
	if (( dlopen_total > 0 )); then
		if (( dlopen_bad > dlopen_total )); then dlopen_bad=$$dlopen_total; fi
		add_counts "$$((dlopen_total - dlopen_bad))" "$$dlopen_total"
	elif [[ "$$dlopen_rc" -ne 0 ]]; then add_counts 0 1; fi

	if grep -q '^failure$' "$(TESTS_META)/daemon-status.txt"; then add_counts 0 1; else add_counts 1 1; fi

	test_summary="$$passed/$$total passed (expected $(EXPECTED_OK)/$$total)"
	printf '%s\n' "$$test_summary"
	{
		echo "version=$(VERSION)"
		echo "head=$(HEAD_SHA)"
		echo "branch=$(BRANCH_NAME)"
		echo "short_head=$(SHORT_SHA)"
		echo "compiler=$(TEST_PACKAGE)"
		echo "compiler_source=locally built stage2 / x64-linux normal release asset"
		echo "cxx=$(CXX)"
		echo "cxx_version=$(CXX_BANNER)"
		echo "stage1=success"
		echo "stage2=success"
		echo "stage3=success (byte-identical to stage2)"
		echo "asset_build=x64-linux/normal"
		echo "tests_suite=$$test_summary"
		echo "language_outcome=$$language_rc"
		echo "driver_outcome=$$driver_rc"
		echo "compat_outcome=$$compat_rc"
		echo "cpp_object_outcome=$$cpp_object_rc"
		echo "dlopen_outcome=$$dlopen_rc"
		printf "daemon_outcome="
		cat "$(TESTS_META)/daemon-status.txt"
		echo "jit_suite=excluded"
	} >"$(TESTS_META)/build-manifest.txt"
	{
		echo "FTLC/LZCC local test package"
		echo "version=$(VERSION)"
		echo "head=$(HEAD_SHA)"
		echo "branch=$(BRANCH_NAME)"
		echo "JIT suite=excluded"
		echo "test_submodule_expected=$$(git ls-tree HEAD -- tests | awk '$$1 == "160000" { print $$3 }')"
		echo "test_submodule_actual=$$(git -C tests rev-parse HEAD)"
		echo "compiler=$$test_compiler"
		echo "CXX=$(CXX)"
		echo "CXX version=$(CXX_BANNER)"
		echo "tests suite=$$test_summary"
		echo "expected minimum=$(EXPECTED_OK)"
	} >"$(TESTS_META)/test-status.txt"
	cat >"$(TESTS_META)/release-notes.md" <<EOF
	## LZCC/FTLC local test package

	- Version: $(VERSION)
	- Source branch/ref: $(BRANCH_NAME)
	- Source HEAD: $(HEAD_SHA)
	- Tested compiler: $(TEST_PACKAGE)
	- Architecture: x86_64-linux
	- Bootstrap compiler: $(CXX_BANNER)
	- Tests suite: $$test_summary

	The compiler asset is the x64-linux normal release binary, invoked as
	"ftlc" for the standalone frontend. Compatibility suites create an
	"lzcc" symlink to test the GCC-compatible driver personality.
	EOF
	cp LICENSE "$(TESTS_OUT)/LICENSE"
	cp "$(BUILD_DIR)/ftlc" "$(TESTS_OUT)/$(TEST_PACKAGE)"
	chmod +x "$(TESTS_OUT)/$(TEST_PACKAGE)"
	tar -czf "$(TESTS_OUT)/$(TEST_LOG_ARCHIVE)" -C "$(TESTS_OUT)" logs meta
	(
		cd "$(TESTS_OUT)"
		sha256sum "$(TEST_PACKAGE)" LICENSE "$(TEST_LOG_ARCHIVE)" > checksums.txt
		sha256sum -c checksums.txt
	)
	echo "Test artifacts: $(abspath $(TESTS_OUT))"
	if (( passed < $(EXPECTED_OK) )); then
		echo "error: only $$passed test cases passed; expected at least $(EXPECTED_OK)." >&2
		exit 1
	fi

release: check-toolchain $(BUILD_DIR)/stage3
	export FTLC_CACHE=0 FTLC_BUILD_TRACE=0
	memo="-DFTLC_RTMEMO_IMAGE=$$(sha256sum "$(GEN_DIR)/rtmemo.inc" | cut -c1-64)"
	WARN_FLAGS="$(WARN_FLAGS)" MEMO="$$memo" tools/build-release.sh --stage2 "$(abspath $(BUILD_DIR)/stage2)" --mkembed "$(abspath $(BUILD_DIR)/mkembed)" --out "$(abspath $(DESTDIR))"
	install -D -m 0644 LICENSE "$(DESTDIR)/LICENSE"
	install -D -m 0644 LICENSES/apache-2.0.txt "$(DESTDIR)/LICENSES/apache-2.0.txt"
	install -D -m 0644 LICENSES/LGPL-3.0-or-later.txt "$(DESTDIR)/LICENSES/LGPL-3.0-or-later.txt"
	install -D -m 0644 LICENSES/GPL-3.0-or-later.txt "$(DESTDIR)/LICENSES/GPL-3.0-or-later.txt"
	echo "Release artifacts: $(abspath $(DESTDIR))"

# 'all' runs tests first. Even if the test floor is missed, it completes the
# full release matrix and keeps both diagnostics and release binaries in DESTDIR.
all:
	@set -euo pipefail
	test_status=0
	$(MAKE) --no-print-directory tests || test_status=$$?
	if [[ -x "$(BUILD_DIR)/stage3" ]]; then
		export FTLC_CACHE=0 FTLC_BUILD_TRACE=0
		memo="-DFTLC_RTMEMO_IMAGE=$$(sha256sum "$(GEN_DIR)/rtmemo.inc" | cut -c1-64)"
		WARN_FLAGS="$(WARN_FLAGS)" MEMO="$$memo" tools/build-release.sh --append --stage2 "$(abspath $(BUILD_DIR)/stage2)" --mkembed "$(abspath $(BUILD_DIR)/mkembed)" --out "$(abspath $(DESTDIR))"
		install -D -m 0644 LICENSE "$(DESTDIR)/LICENSE"
		install -D -m 0644 LICENSES/apache-2.0.txt "$(DESTDIR)/LICENSES/apache-2.0.txt"
		install -D -m 0644 LICENSES/LGPL-3.0-or-later.txt "$(DESTDIR)/LICENSES/LGPL-3.0-or-later.txt"
		install -D -m 0644 LICENSES/GPL-3.0-or-later.txt "$(DESTDIR)/LICENSES/GPL-3.0-or-later.txt"
	else
		echo "error: compiler stage 3 is unavailable; release matrix not built." >&2
		test_status=1
	fi
	exit "$$test_status"

info:
	@echo "CXX=$(CXX)"
	@echo "CXX family=$(CXX_FAMILY)"
	@echo "CXX version=$(CXX_BANNER)"
	@echo "DESTDIR=$(DESTDIR)"
	@echo "BUILD_DIR=$(BUILD_DIR)"
	@echo "VERSION=$(VERSION)"
	@echo "BRANCH_NAME=$(BRANCH_NAME)"
	@echo "HEAD_SHA=$(HEAD_SHA)"
	@echo "EXPECTED_OK=$(EXPECTED_OK)"

clean:
	rm -rf "$(BUILD_DIR)" seed

distclean: clean
	rm -rf "$(DESTDIR)"
