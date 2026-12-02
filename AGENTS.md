# Project Notes

- This is a standalone WLED usermod; do not modify WLED core source files.
- `WLED/` is a submodule pinned to tag `v16.0.1` (commit `29b389df1c1aaec6ff53aea742d17063b985906c`).
- Native verification: `g++ -std=c++11 -Wall -Wextra -Werror -pedantic tests/test_clock_math.cpp -o build/test_clock_math && ./build/test_clock_math`.
- If Node.js is unavailable, install it locally with `uvx --from nodeenv nodeenv --node=20.18.3 build/node` and prepend `build/node/bin` to `PATH`.
- Before firmware builds, copy `platformio_override.ini.example` to `WLED/platformio_override.ini`, then run `npm ci && npm run build` inside `WLED/`.
- Firmware verification: `uvx --with pip --from platformio==6.1.17 pio run -d WLED -e esp32dev_adaptive_clock`.
- Never perform OTA updates or change settings on the live clock without separate explicit user confirmation.
- Respond to the user in German; keep source code and source comments in English.
