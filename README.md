# magnetometer_node

ESP32-S3 logger for one QMC5883P and one microSD card. The phone joins the SoftAP.

## Dependencies

| Package | How | Role |
|---------|-----|------|
| `ESP32-S3_Libraries` | `lib_deps` → GitHub `dev` | I2C, SPI, SD, and QMC5883P drivers |
| `espressif/esp-dsp` | `src/idf_component.yml` | Device FFT |

Pins are in [`docs/pinout_gpio_mag_only.json`](docs/pinout_gpio_mag_only.json). The app entry is [`src/main.cpp`](src/main.cpp).

## Build / upload

```bash
pio run
pio run -t upload
```

Close any serial monitor before upload if the port is busy.
