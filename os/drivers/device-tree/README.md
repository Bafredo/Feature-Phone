# Pi Zero W hardware contract

These overlays target an **ST7789V 240×320 display** through the Linux fbtft framebuffer driver, a 4×3 matrix keypad and nine navigation/call buttons. ILI9341 and DRM output are not supported by this configuration. BCM GPIO numbers below are authoritative for the OS overlays; physical PCB wiring must be checked against them before flashing.

| Function | BCM GPIO |
| --- | --- |
| SPI MOSI / SCLK / CE0 | 10 / 11 / 8 |
| Display DC / reset / backlight | 24 / 25 / 18 |
| Matrix rows (pulldown inputs) | 5 / 6 / 12 / 13 |
| Matrix columns (active-high outputs) | 16 / 20 / 21 |
| Up / down / left / right / center | 17 / 27 / 22 / 23 / 4 |
| Left / right softkey | 26 / 19 |
| Call / End | **2 / 3** |
| Modem PL011 TX / RX | **14 / 15** |

Navigation inputs use pull-ups and active-low switches. GPIO 2/3 have board pull-ups and are reserved for Call/End, so I2C is disabled. GPIO18 is the backlight, so onboard PWM audio is disabled. The modem's analog voice path needs its own microphone/earpiece circuitry; system alarm audio needs a separate qualified ALSA device. GPIO14/15 must not connect to call buttons. UART is enabled and `miniuart-bt` leaves PL011 for the modem; the firmware overlays must be present in the boot FAT image.

Confirm the actual display controller, polarity, UART levels/baud, SIM800 firmware, power supply burst-current capability and every keypad line on the physical board. A DTS build validates syntax, not electrical behavior. See [hardware qualification](../../QUALIFICATION.md).
