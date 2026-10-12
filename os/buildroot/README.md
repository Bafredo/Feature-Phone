# Hardware image assembly

The directory is a Buildroot external tree for Pi Zero W / ARM1176 / ARMv6 hard-float musl. Use the pinned Buildroot 2024.02.12 source for the supplied configurations. The application toolchain must match the image toolchain; do not substitute a generic ARMv7 distribution cross-compiler.

```sh
# Set absolute paths to your extracted Buildroot source and this repository.
make -C /path/to/buildroot-2024.02.12 BR2_EXTERNAL=/path/to/FeaturePhone/os/buildroot raspberrypi0w_featurephone_defconfig
make -C /path/to/buildroot-2024.02.12 -j2 toolchain
for component in launcher services/telephonyd services/wifid services/alarmd services/supervisor; do
    make -C /path/to/FeaturePhone/os/$component arm -j2 ARM_CXX=/path/to/buildroot-2024.02.12/output/host/bin/arm-linux-g++
done
make -C /path/to/buildroot-2024.02.12 -j2
```

The post-build hook installs matching application binaries, networking scripts, alarm tone, boot configuration and compiled custom overlays. The post-image hook copies overlays into the firmware directory and runs genimage. `output/images/sdcard.img` contains FAT boot, read-only SquashFS system, and a 64 MiB ext4 data partition mounted at `/data`. Mount failure never triggers automatic formatting. Root/runtime configuration belongs to the overlay; user data belongs to `/data`.

The kernel is pinned to Raspberry Pi Linux commit `17f135b742c4edb340afb365873c3a574f7e16cb`, matching [Buildroot's Pi Zero W reference configuration](https://github.com/buildroot/buildroot/blob/2024.02.12/configs/raspberrypi0w_defconfig). Kernel fragments enable framebuffer ST7789V, matrix/GPIO keys, evdev, SPI, SquashFS and ext4. Firmware uses `zImage` and the supplied GPIO map. SSH is disabled. Audio packages are included but PWM audio is disabled because GPIO18 is the backlight; enable alarm tone only after qualifying a separate ALSA output.

CI separately builds the minimal ARMv6 musl C++ toolchain and cross-compiles all components. A full hardware image was assembled locally with the supplied external ARMv6 musl GCC 13.3 toolchain (4.19 headers) and Buildroot 2024.02.12. The supplied defconfig's internal toolchain uses 6.1 headers and was resolved but not built end to end; use a matching application toolchain when building that variant. A short QEMU boot of the assembled image mounted the SquashFS root read-only and the ext4 data partition. This does not qualify physical display, keypad, modem, Wi-Fi, audio or power behavior. Buildroot release/package versions are pinned for reproducibility; update and requalify them before a security-maintained production release. Hardware bring-up remains a qualification gate, documented in [QUALIFICATION.md](../QUALIFICATION.md).

`make arm` at the repository root instead uses the supplied local `os/toolchain`, installs into the existing QEMU rootfs and packs the simulation SD image. These are different deployment paths. See [OS operation](../README.md) for backup/restore and rollback. Do not flash a card containing user data without a verified backup.
