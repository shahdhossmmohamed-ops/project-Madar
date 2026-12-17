# ---------------------------------------------------------------------------
#  Madar -- build file
#    make test      build + run the unit tests (needs only g++)
#    make console   build the console application
#    make wasm      build the WebAssembly core (needs clang with the wasm32-wasi
#                   target, e.g. wasi-sdk:  make wasm WASI_SDK=/path/to/wasi-sdk)
#    make web       wasm + embed it into web/js/wasm_data.js
# ---------------------------------------------------------------------------
CXX      ?= g++
CXXFLAGS ?= -std=c++17 -O2 -Wall -Wextra
CORE      = src/orbit.cpp src/catalog.cpp src/demo_data.cpp src/conjunction.cpp
WASI_SDK ?=

all: test console

build:
	mkdir -p build

test: build
	$(CXX) $(CXXFLAGS) -Isrc $(CORE) tests/test_all.cpp -o build/tests
	./build/tests

console: build
	$(CXX) $(CXXFLAGS) -Isrc $(CORE) src/main.cpp -o build/madar

wasm: build
	@test -n "$(WASI_SDK)" || { echo "Set WASI_SDK=/path/to/wasi-sdk (see README)"; exit 1; }
	$(WASI_SDK)/bin/clang++ --target=wasm32-wasi --sysroot=$(WASI_SDK)/share/wasi-sysroot -std=c++17 -O2 \
	  -fno-exceptions -fno-rtti -Isrc -mexec-model=reactor \
	  -Wl,--no-entry -Wl,--export-dynamic -Wl,--allow-undefined \
	  -Wl,-z,stack-size=1048576 -Wl,--initial-memory=33554432 -Wl,--max-memory=268435456 \
	  $(CORE) src/wasm_api.cpp -o web/madar_core.wasm

web: wasm
	python3 tools/embed_wasm.py

clean:
	rm -rf build web/madar_core.wasm web/js/wasm_data.js

.PHONY: all test console wasm web clean
