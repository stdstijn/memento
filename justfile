# Shortcuts for building, flashing and testing. Run `just` to list them.

# PlatformIO is not always on the PATH; its own install is used when it exists.
pio := if path_exists(home_directory() / ".platformio/penv/bin/pio") == "true" { home_directory() / ".platformio/penv/bin/pio" } else { "pio" }
tool := "tools/prepare_images"

default:
    @just --list

# Build the firmware.
build:
    {{pio}} run -e memento_app

# Build the hardware bring-up firmware.
build-poc:
    {{pio}} run -e memento_poc

# Build and flash the firmware.
flash:
    {{pio}} run -e memento_app -t upload

# Show the device log.
monitor:
    {{pio}} device monitor -b 115200

# Unit tests on the host.
test-native:
    {{pio}} test -e native

# Syntax check and converter tests of the portal's browser code.
test-web:
    node --check web/portal.js
    node --test web/convert_test.js

# Tests of the prepare_images tool (needs its virtual environment).
test-tools:
    cd {{tool}} && .venv/bin/python -m unittest discover -p "*_test.py"

# All tests.
test: test-native test-web test-tools

# Check the formatting of the C++ and Python sources without changing them.
lint:
    clang-format --dry-run --Werror $(git ls-files 'lib/*.cpp' 'lib/*.hpp' 'src/*.cpp' 'test/*.cpp')
    ruff check tools hardware/case && ruff format --check tools hardware/case

# Everything to run before a commit. The PlatformIO runs follow one another, because the
# environments share build metadata.
check: test-native build build-poc test-web test-tools lint

# Remove build output and caches. Keeps the downloaded libraries, the tool's virtual environment,
# and the generated case files.
clean:
    rm -rf .pio/build
    find . \( -path ./.pio -o -path '*/.venv' \) -prune -o -type d \( -name __pycache__ -o -name .ruff_cache \) -prune -exec rm -rf {} +
    rm -f hardware/case/*.FCBak

# Also remove the downloaded libraries; the next build downloads them again.
clean-all: clean
    rm -rf .pio
