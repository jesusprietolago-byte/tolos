# TOLOS Handheld — Verified Pin Assignments

Board: **Waveshare ESP32-S3-Touch-LCD-3.5** (SKU 30733), 16 MB flash, 8 MB octal PSRAM.
Sources used for verification:
- Waveshare schematic `ESP32-S3-Touch-LCD-3.5-Schematic.pdf` (net labels `NLIOx`, `NLEXIOx`).
- Waveshare / xiaozhi-esp32 board support file `main/boards/waveshare/esp32-s3-touch-lcd-3.5/config.h` (commit `417f52d7`).
- Waveshare wiki pinout / product page.

Rule: a pin is listed here only if it is corroborated by at least one of the
sources above. Anything not yet corroborated is marked **TBD** — do not guess.

Shared I2C bus (all on-board I2C peripherals): **SDA = GPIO8, SCL = GPIO7**.

## Display — ST7796, SPI (3.5", 320x480, used landscape 480x320)

| Signal | ESP GPIO | Notes |
|---|---|---|
| SCLK | GPIO5 | Verified (config + schematic `NLIO5 ... NLLCD0SPI0SCLK`) |
| MOSI | GPIO1 | Verified |
| MISO | GPIO2 | Verified (optional for ST7796 reads) |
| DC   | GPIO3 | Verified |
| CS   | — (not routed to ESP GPIO) | Tied active on board; `cs_gpio_num = NC` in config |
| RST  | TCA9554 EXIO1 | Reset is on the I/O expander, not an ESP GPIO |
| Backlight (PWM) | GPIO6 | Verified (`DISPLAY_BACKLIGHT_PIN`) |

## Touch — FT6336, I2C

| Signal | ESP GPIO / Expander | Notes |
|---|---|---|
| SDA | GPIO8 | Shared I2C bus |
| SCL | GPIO7 | Shared I2C bus |
| INT  | TCA9554 EXIO2 | Polled in xiaozhi (`int_gpio_num = NC`) |
| RST  | — | Not routed (NC) |

## Audio — ES8311 codec + I2S

| Signal | ESP GPIO | Notes |
|---|---|---|
| I2C SDA | GPIO8 | Shared I2C bus |
| I2C SCL | GPIO7 | Shared I2C bus |
| MCLK | GPIO12 | Verified |
| BCLK | GPIO13 | Verified |
| WS / LRCK | GPIO15 | Verified |
| DOUT (ESP -> codec DIN) | GPIO16 | Verified |
| DIN (codec DOUT -> ESP) | GPIO14 | Verified |
| PA (speaker amp) enable | TCA9554 EXIO7 | `AUDIO_CODEC_PA_PIN = NC` in config; amp on expander |
| Codec I2C address | 0x18 | ES8311 default (not a pin) |

## PMIC — AXP2101

| Signal | ESP GPIO / Expander | Notes |
|---|---|---|
| I2C SDA | GPIO8 | Shared I2C bus |
| I2C SCL | GPIO7 | Shared I2C bus |
| I2C address | 0x34 | AXP2101 |
| IRQ | TCA9554 EXIO5 | Schematic net `NLEXIO5 NLAXP0IRQ` |
| PWR button | AXP2101 PWRON | Not an ESP GPIO; handled by PMIC (lock/wake) |
| Battery sense | AXP2101 internal | — |

## IMU — QMI8658

| Signal | ESP GPIO | Notes |
|---|---|---|
| I2C SDA | GPIO8 | Shared I2C bus |
| I2C SCL | GPIO7 | Shared I2C bus |
| INT1 | TBD | Schematic net suggests GPIO0, but GPIO0 is the BOOT button; not corroborated by xiaozhi (IMU unused there). Verify before use. |
| INT2 | TBD | Not verified |

## RTC — PCF85063

| Signal | ESP GPIO / Expander | Notes |
|---|---|---|
| I2C SDA | GPIO8 | Shared I2C bus |
| I2C SCL | GPIO7 | Shared I2C bus |
| INT | TCA9554 EXIO4 | Schematic net `NLEXIO4 NLRTC0INT` |

## I/O expander — TCA9554 (I2C addr 0x20)

| EXIO | Function | Notes |
|---|---|---|
| 0 | Camera PWDN (active high) | Schematic net `NLEXIO0 NLCAM0PWDN` |
| 1 | LCD RST | |
| 2 | Touch INT | |
| 3 | SD card CS | |
| 4 | RTC INT | |
| 5 | AXP2101 IRQ | |
| 6 | SYS_OUT (power rail control) | TBD exact semantics |
| 7 | Audio PA enable | |

## Storage — TF card (microSD)

| Signal | ESP GPIO / Expander | Notes |
|---|---|---|
| MISO | GPIO9 | Schematic net `NLIO9 NLSD0MISO` |
| MOSI | GPIO10 | Schematic net `NLIO10 NLSD0MOSI` |
| SCLK | GPIO11 | Schematic net `NLIO11 NLSD0SCLK` |
| CS | TCA9554 EXIO3 | |
| Card detect | TBD | V2 feature; not verified in schematic net list |

## Camera — OV5640 (optional, on -C variant / connector)

From xiaozhi config (not used by TOLOS in Phase A0; listed for reference):

| Signal | ESP GPIO | Notes |
|---|---|---|
| XCLK | GPIO38 | |
| PCLK | GPIO41 | |
| VSYNC | GPIO17 | |
| HREF | GPIO18 | |
| D0 | GPIO45 | |
| D1 | GPIO47 | |
| D2 | GPIO48 | |
| D3 | GPIO46 | |
| D4 | GPIO42 | |
| D5 | GPIO40 | |
| D6 | GPIO39 | |
| D7 | GPIO21 | |
| SIOD / SIOC | GPIO8 / GPIO7 | Shared I2C bus (config sets NC, reuses bus) |
| PWDN | TCA9554 EXIO0 | |
| RESET | — (NC) | |

## USB / debug

| Signal | ESP GPIO | Notes |
|---|---|---|
| USB D- | GPIO19 | Standard ESP32-S3 USB OTG |
| USB D+ | GPIO20 | Standard ESP32-S3 USB OTG |
| UART TX/RX | GPIO43 / GPIO44 | Standard `ESP_TXD` / `ESP_RXD` nets (header) |

## Not verified / TBD summary

- IMU INT1/INT2 (GPIO0 suggested by schematic but conflicts with BOOT; verify).
- SD card detect (V2).
- TCA9554 EXIO6 exact function (SYS_OUT).
- LCD CS as an ESP GPIO (it is not; tied on board).
- Any pin not listed above. Do not assume.