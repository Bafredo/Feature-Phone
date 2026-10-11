# FeaturePhone OS - Master Build & Emulation Makefile

all: arm

# Fast cross-compile of all C++ apps and daemons for ARMv6 + auto-repack (< 2s)
arm:
	@./os/tools/build_arm.sh

# Sub-100ms ext4 rootfs disk image pack
pack:
	@./os/tools/pack_rootfs.sh

# Run QEMU in interactive serial console mode
qemu:
	@./os/tools/run_qemu.sh

# Run QEMU with graphical window
qemu-gui:
	@./os/tools/run_qemu.sh --gui

# Automated boot test & screenshot verification
test-qemu:
	@./os/tools/run_qemu.sh --screenshot /tmp/qemu_verify.ppm
	@echo "Test completed successfully."

# Flash to physical microSD card (runs with sudo)
flash:
	@sudo ./os/tools/flash_sdcard.sh

clean:
	@$(MAKE) -C os/launcher clean
	@$(MAKE) -C os/services/telephonyd clean
	@$(MAKE) -C os/services/wifid clean

.PHONY: all arm pack qemu qemu-gui test-qemu flash clean
