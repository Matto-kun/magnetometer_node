# Changelog

All notable changes to **magnetometer_node** are documented in this file.

The format follows [Keep a Changelog](https://keepachangelog.com/en/1.1.0/).

## [Unreleased]

### Added

- The README lists the hardware, the dependencies, the build steps, and the host tools.
- `docs/rtos_fsm.md` shows the task graph, a simple task interaction, a symbol index with the task list, and the shared data.
- The `config` command accepts `rate_hz` values 200 and 1500.
- The same command accepts `range_ga` values 2, 8, 12, and 30.
- The config reply still reports `odr_hz` and `gain_ga`.
- Card lines sit in an internal DRAM buffer so the SDSPI DMA channel can move them.
- `tool/wifi_smoke.py` checks `range_ga` and both sample rates.
- The `save` command flushes both open CSV files to the card. The session remains open.
- The sample task flushes both files every 1 minute while a session is open.
- The `config` command accepts the boolean `full_rate`.
- When `full_rate` is true, the TCP task sends every raw sample.
- The mag sample map and each `mag.csv` row include `rate_hz`.

### Changed

- The README now opens with quick links and a getting-started path. Each section ends with links.
- The FreeRTOS tick is 1000 Hz. One tick lasts 1 ms.
- `mag_tcp` runs on core 0. `mag_sample` runs on core 1.
- `log_mode` is `operative` or `tester`. The default is `operative`.
- Operative `start` stops the radio. Tester `start` keeps the radio.
- The card stores `mag.bin` and `fft.bin`. `tool/bin_to_csv.py` writes CSV later.
- The tree keeps the QMC5883P, the microSD card, and Wi-Fi. BLE, the display, and the other sensors are gone.
- The logger takes `ESP32-S3_Libraries` from GitHub branch `dev`.
- The QMC5883P stays in suspend after boot. `start` writes the selected measure mode. `stop` writes suspend.
- A missing microSD card does not stop the sensor or the SoftAP. Later card calls do nothing.
- The SoftAP stays off for 3 seconds after boot. The default transmit power is 8 dBm.
- Above 200 Hz the TCP task sends about 50 raw frames each second.
- The TCP task still sends every FFT frame.
- `stop` flushes both files to the card before it closes them.
- A successful `config` change during a session flushes the previous block.
- At 1500 Hz the writer does not flush each 16-line block. `save` and `stop` flush that block.

## [2026-11-10]

### Added

- The logger reads the QMC5883P and writes samples to the microSD card.
- The board opens a SoftAP named ProtoMag and a TCP server on port 3333.
- Each TCP frame is one CBOR map with a big-endian length prefix.

## [2026-10-28]

### Changed

- The pin map moved to the magnetometer and microSD layout.
- The pin map is the magnetometer and microSD layout. The NimBLE example is not in this tree.

## [2026-08-26]

### Added

- The thermal camera image path reached its first version.
- Magnetometer plots support time and frequency views.

## [2026-05-09]

### Added

- Initial ESP32-S3 breadboard firmware.
