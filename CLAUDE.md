# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Project Overview

OpenDTU is an ESP32-based firmware that replaces the Hoymiles DTU (Data Transfer Unit) for solar inverters. It enables local control and monitoring of Hoymiles inverters without cloud dependency, using reverse-engineered wireless protocols (NRF24 and CMT2300a radios).

## Build System

### PlatformIO-based ESP32 firmware

Build the firmware:
```bash
pio run -e generic_esp32
```

Build for specific hardware targets (see `platformio.ini` for all environments):
```bash
pio run -e generic_esp32s3_usb
pio run -e olimex_esp32_poe
pio run -e opendtufusionv2
```

Upload to device:
```bash
pio run -e generic_esp32 -t upload
```

Monitor serial output:
```bash
pio device monitor
```

### Vue.js-based web frontend

The webapp lives in `webapp/` and is built separately, then embedded into the firmware.

Install dependencies:
```bash
cd webapp
yarn install
```

Development server with hot reload:
```bash
yarn dev
```
Note: Configure the ESP IP in `vite.user.ts` (template in `vite.config.ts`) to proxy API requests to actual hardware during development.

Build for production (includes type checking):
```bash
yarn build
```

The build output goes to `webapp_dist/` and gets embedded into the ESP32 firmware as gzipped files (see `board_build.embed_files` in `platformio.ini`).

Linting:
```bash
yarn lint
yarn format
```

## Architecture

### Firmware Structure (C++/Arduino)

**Core initialization** (`src/main.cpp`):
- Uses TaskScheduler for cooperative multitasking
- Initializes subsystems in sequence: filesystem (LittleFS), configuration, networking, NTP, MQTT, WebAPI, display, LEDs
- Main loop runs `scheduler.execute()` which handles all tasks

**Configuration System**:
- JSON-based config stored in LittleFS (`Configuration.cpp`)
- Migration system handles version upgrades (see `CONFIG_VERSION` in code)
- Breaking changes are tracked in commit history (see README)

**WebAPI Architecture** (`src/WebApi*.cpp`):
- Modular design with separate files per API domain (device, inverter, MQTT, network, etc.)
- `WebApi.cpp` initializes all sub-APIs and provides shared utilities
- Uses ESPAsyncWebServer for async HTTP handling
- Authentication via `checkCredentials()` and optional read-only mode
- WebSockets for live data (`WebApi_ws_live.cpp`) and console (`WebApi_ws_console.cpp`)

**MQTT Handlers**:
- Separate handlers for DTU, inverters, inverter totals, and Home Assistant auto-discovery
- Event-driven publishing using TaskScheduler

**Radio Communication** (`lib/Hoymiles/`):
- Custom library for Hoymiles inverter protocol
- Command queue system with different insertion strategies (RemoveOldest, ReplaceExistent, RemoveNewest, AllowMultiple)
- Abstract radio interface supporting both NRF24 and CMT2300a radios
- See `HoymilesRadio.h` for queue management logic

**Custom Libraries** (`lib/`):
- `Hoymiles`: Core inverter communication protocol
- `CMT2300a`: Radio driver for CMT2300a-based communication
- `SpiManager`: Thread-safe SPI bus management
- `ThreadSafeQueue`: Queue implementation for inter-task communication
- Various utility libraries (TimeoutHelper, Every, Frozen, etc.)

### Frontend Structure (Vue 3 + TypeScript)

**Tech Stack**:
- Vue 3 with Composition API
- TypeScript
- Vue Router for navigation
- Vue I18n for internationalization
- Bootstrap 5 for UI components
- Vite for build tooling

**Directory Layout**:
- `webapp/src/components/`: Reusable Vue components
- `webapp/src/views/`: Page-level components
- `webapp/src/types/`: TypeScript type definitions
- `webapp/src/locales/`: Translation files
- `webapp/src/router/`: Route configuration
- `webapp/src/utils/`: Utility functions

**Build Process**:
- Vite builds and minifies the Vue app
- `vite-plugin-compression` creates gzipped assets
- Output files are written to `webapp_dist/`
- Firmware build embeds these files into the ESP32 flash

## Pin Mappings

Different hardware targets have different GPIO pin assignments for the radio modules. Pins are defined via build flags in `platformio.ini`:
- `HOYMILES_PIN_MISO/MOSI/SCLK/CS`: SPI pins for radio
- `HOYMILES_PIN_IRQ/CE`: Control pins for radio
- `CMT_*`: Pins for CMT2300a radio (on fusion boards)
- `W5500_*`: Ethernet pins for PoE boards

Generic targets use `-DPIN_MAPPING_REQUIRED=1` and configure pins via web interface.

## Important Configuration Files

- `platformio.ini`: Build configurations for all hardware targets
- `platformio_override.ini`: Local overrides (not in git, customize serial ports, etc.)
- `partitions_custom_*.csv`: Flash partitions for 4MB/8MB/16MB ESP32 variants
- `webapp/vite.config.ts`: Frontend build configuration
- `webapp/vite.user.ts`: Local development proxy settings (create from template)

## Testing

Currently no automated test suite exists. Testing is manual via:
1. Building firmware and webapp
2. Uploading to ESP32 hardware
3. Connecting to inverters and verifying functionality

## Documentation

Full documentation: https://tbnobody.github.io/OpenDTU-docs/

API documentation: https://tbnobody.github.io/OpenDTU-docs/firmware/web_api/

## Partition Upgrade Note

If upgrading from versions before 15.03.2023, the ESP32 partition table must be upgraded. See `docs/UpgradePartition.md`.

## Code Style

- C++ standard: C++17 (specified in `platformio.ini`)
- Compiler warnings enabled: `-Wall -Wextra -Wunused -Wmisleading-indentation -Wduplicated-cond -Wlogical-op -Wnull-dereference`
- Frontend: ESLint + Prettier configured in `webapp/`
- Use ESP-IDF logging macros (`ESP_LOGI`, `ESP_LOGD`, etc.) not Serial.print()
- run "npm run build" before building the firmware to build the current frontend package for the firmware