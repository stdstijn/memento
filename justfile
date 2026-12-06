# Shortcuts for building, flashing and testing. Run `just` to list them.

# PlatformIO is not always on the PATH; its own install is used when it exists.
pio := if path_exists(home_directory() / ".platformio/penv/bin/pio") == "true" { home_directory() / ".platformio/penv/bin/pio" } else { "pio" }
tool := "tools"

default:
    @just --list

# Build the firmware.
build:
    {{ pio }} run -e memento_app

# Build the hardware bring-up firmware.
build-poc:
    {{ pio }} run -e memento_poc

# Build and flash the hardware bring-up firmware.
flash-poc:
    {{ pio }} run -e memento_poc -t upload

# Build and flash the firmware.
flash:
    {{ pio }} run -e memento_app -t upload

# Show the device log.
monitor:
    {{ pio }} device monitor -b 115200

# Unit tests on the host.
test-native:
    {{ pio }} test -e native

# Syntax checks, converter, time-zone and page-load tests of the portal's browser code.
test-web:
    for script in web/js/*.js; do node --check $script; done
    node --test web/test/*_test.js

# Tests of the prepare_images tool (needs its virtual environment).
test-tools:
    cd {{ tool }} && .venv/bin/python -m unittest discover -p "*_test.py"

# All tests.
test: test-native test-web test-tools

# Check the formatting of the C++ sources and lint the Python tool, without changing anything.
lint:
    cd {{ tool }} && ruff check
    clang-format --dry-run --Werror $(git ls-files 'lib/*.cpp' 'lib/*.hpp' 'src/*.cpp' 'test/*.cpp')

# Everything to run before a commit. The PlatformIO runs follow one another, because the
# environments share build metadata.
check: test-native build build-poc test-web test-tools lint

# Remove build output and caches. Keeps the downloaded libraries and the tool's virtual environment.
clean:
    rm -rf .pio/build
    find . \( -path ./.pio -o -path '*/.venv' \) -prune -o -type d -name __pycache__ -prune -exec rm -rf {} +

# Also remove the downloaded libraries; the next build downloads them again.
clean-all: clean
    rm -rf .pio
