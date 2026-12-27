"""Compile and exercise the real device settings code against host hardware doubles.

Use the ArduinoJson version pinned by firmware/platformio.ini. The harness
simulates boot/NVS/HTTP and serial provisioning only; it never flashes or
accesses an ESP32, Wi-Fi network, or router.
"""
import argparse
import os
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
DEFAULT_LIBRARY = ROOT / "firmware/.pio/libdeps/esp32-crowpanel-28/ArduinoJson/src"
SCENARIOS = (
    "truncated", "trailing-record", "invalid-range", "valid-whitespace",
    "oversized", "valid", "open-legacy", "invalid-admin-fallback",
    "save-failure", "serial", "http", "invalid-request-types",
    "trailing-request", "embedded-nul", "retain", "explicit-open",
    "invalid-http", "null-credential", "invalid-open",
    "scan-start-failure", "scan-async-failure", "scan-timeout",
    "scan-empty-success", "scan-retry", "scan-stale-results",
)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--arduinojson-src", type=Path, default=DEFAULT_LIBRARY)
    parser.add_argument("--cxx", default=os.environ.get("CXX", "g++"))
    args = parser.parse_args()
    library = args.arduinojson_src.resolve()
    version = library / "ArduinoJson/version.hpp"
    if not version.is_file() or '#define ARDUINOJSON_VERSION "7.4.2"' not in version.read_text():
        parser.error("use the pinned ArduinoJson 7.4.2 src directory (pio run -d firmware downloads it)")
    with tempfile.TemporaryDirectory(prefix="routerdock-config-host-") as tmp:
        binary = Path(tmp) / "config-test"
        subprocess.run([
            args.cxx, "-std=c++17", "-DARDUINOJSON_ENABLE_ARDUINO_STRING=1",
            "-I" + str(ROOT / "tests/host"),
            "-I" + str(ROOT / "firmware/include"),
            "-I" + str(library),
            str(ROOT / "firmware/src/DeviceConfig.cpp"),
            str(ROOT / "tests/device_config_host.cpp"),
            "-o", str(binary),
        ], check=True, timeout=120)
        failures = []
        for scenario in SCENARIOS:
            result = subprocess.run([str(binary), scenario], timeout=10)
            if result.returncode != 0:
                failures.append(scenario)
        print(f"Host configuration scenarios: {len(SCENARIOS)-len(failures)}/{len(SCENARIOS)} passed")
        if failures:
            print("Failed:", ", ".join(failures))
            return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
