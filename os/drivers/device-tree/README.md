# Device Tree Overlays

This directory holds the Device Tree Source (`.dts`) overlays for the Raspberry Pi Zero W hardware peripherals.

## Overlays Included:

1. **`tft240x320-spi.dts`**:
   * Configures SPI0 pins (MOSI, SCLK, CE0) for ST7789 or ILI9341 display controller.
   * Defines DC (Data/Command), Reset, and Backlight GPIOs.
   * Enables the Linux DRM/KMS or `fbtft` driver to expose `/dev/fb1` or `/dev/dri/card0`.

2. **`matrix-keypad.dts`**:
   * Uses Linux kernel `matrix_keypad` driver.
   * Configures 3 Columns (driven outputs) and 4 Rows (pulldown inputs) directly in the kernel.
   * Maps keypresses to standard Linux input event codes (`KEY_1`, `KEY_2`, etc.) on `/dev/input/event*`.

3. **`nav-buttons.dts`**:
   * Uses `gpio-keys` driver for D-Pad (Up, Down, Left, Right, OK) and Softkeys.
