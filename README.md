# magnetometer_node

The node logs one QMC5883P on an ESP32-S3. It stores samples on a microSD card. A phone joins the SoftAP and sends CBOR commands on TCP. The build has no display. Bluetooth is off in [`sdkconfig.defaults`](sdkconfig.defaults).

## Contents

- [Prototype hardware](#prototype-hardware)
- [Software dependencies](#software-dependencies)
- [How to build and flash](#how-to-build-and-flash)
- [How to use the node](#how-to-use-the-node)
- [Data on the card](#data-on-the-card)
- [Check from the host](#check-from-the-host)
- [Firmware map](#firmware-map)

## Prototype hardware

| Part | Interface | Detail |
|------|-----------|--------|
| ESP32-S3 DevKitC-1 | USB | Board `esp32-s3-devkitc-1`. Flash size 8 MB. No PSRAM. |
| QMC5883P | I2C | Address `0x2C`. Chip id `0x80`. Clock `kMagI2cHz` (400 kHz). |
| microSD card | SPI | Session files `mag.bin` and `fft.bin`. |

Pins come from [`docs/pinout_gpio_mag_only.json`](docs/pinout_gpio_mag_only.json).

| Signal | GPIO |
|--------|------|
| SDA | 46 |
| SCL | 8 |
| DRDY | 10 |
| MOSI | 35 |
| MISO | 37 |
| SCK | 36 |
| CS | 38 |

The firmware stores `kPinMagDrdy`. The driver polls the status bit. No ISR is attached.

## Software dependencies

| Package | Source | Role |
|---------|--------|------|
| PlatformIO `espressif32 @ 7.0.1` | [`platformio.ini`](platformio.ini) | ESP-IDF build. Environment `esp32-s3-devkitc-1`. |
| `ESP32-S3_Libraries` | GitHub branch `dev` | I2C, SPI, SD, and QMC5883P drivers. |
| `espressif/esp-dsp` `^1.6.0` | [`src/idf_component.yml`](src/idf_component.yml) | Device FFT. |
| PlatformIO CLI | Host | Build, upload, and the serial monitor. |
| Python 3 | Host | [`tool/wifi_smoke.py`](tool/wifi_smoke.py) and [`tool/bin_to_csv.py`](tool/bin_to_csv.py). Standard library only. |

## How to build and flash

Run these commands from the project root.

```bash
pio run
pio run -t upload
pio device monitor
```

The port in `platformio.ini` is `/dev/ttyACM0`. The baud rate is 115200. Close the serial monitor before upload when the port is busy.

More PlatformIO targets are in [`docs/platformio-cli.md`](docs/platformio-cli.md).

## How to use the node

1. Wire the sensor and the card. Use the pin table above.
2. Flash the firmware. Then reset the board.
3. Wait 3 seconds. The constant is `kWifiStartDelayMs`.
4. Join the SoftAP. The name is `ProtoMag`. The passphrase is `protomag1`.
5. Open TCP port 3333. [`tool/wifi_smoke.py`](tool/wifi_smoke.py) uses host `192.168.4.1`.

The firmware listens on `kWifiTcpPort`. It does not set a custom IP address. The channel is `kWifiApChannel` (1). The access point accepts `kWifiApMaxClients` (1).

The chip stays in suspend after boot. The `start` command writes the measure mode. The `stop` command writes suspend again.

The default log mode is operative. An operative `start` stops the radio. A reboot is required before Wi-Fi can start again. Tester mode keeps the radio. Set `log_mode` to `tester` in the config map.

| Command | Effect |
|---------|--------|
| `config` | Apply `rate_hz`, `range_ga`, `full_rate`, or `log_mode`. |
| `start` | Open a card session and enter measure mode. |
| `stop` | Enter suspend and close the session. |
| `save` | Flush both open files. The session stays open. |

`config` snaps `rate_hz` to 200 or 1500. It snaps `range_ga` to 2, 8, 12, or 30. The boot range is 8 gauss. The boot rate is 200 Hz.

A missing microSD card does not stop the sensor or the SoftAP. Later card calls do nothing.

The selected transmit-power code is `kWifiTxPower` (`eWifiTx20Dbm`) in [`include/config.hpp`](include/config.hpp). The PHY cap is `CONFIG_ESP_PHY_MAX_WIFI_TX_POWER` in [`sdkconfig.defaults`](sdkconfig.defaults).

## Data on the card

Each `start` creates `/sdcard/sNNNN/`. The files are `mag.bin` and `fft.bin`. The sequence file is `/sdcard/SEQ.TXT`.

Convert one session on the host:

```bash
python3 tool/bin_to_csv.py /path/to/s0001
```

The script writes `mag.csv` and `fft.csv` in that directory. `mag.csv` columns are `t_ms`, `x_uT`, `y_uT`, `z_uT`, and `rate_hz`.

## Check from the host

Join the SoftAP first. The script does not change the host Wi-Fi network.

```bash
python3 tool/wifi_smoke.py
python3 tool/wifi_smoke.py 192.168.4.1 3333 --rate 1500 --range 30
```

The script sends `config`, `start`, and `stop`. It expects chip id `80` and `fft_n` 128. The default check uses 200 Hz and 8 gauss.

## Firmware map

Tasks, queues, and flags are in [`docs/rtos_fsm.md`](docs/rtos_fsm.md). The application entry is [`src/main.cpp`](src/main.cpp). The change history is in [`CHANGELOG.md`](CHANGELOG.md).
