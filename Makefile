.PHONY: all native arm pack qemu qemu-gui test test-qemu sanitize
all: native
native:
	$(MAKE) -C os/launcher
	$(MAKE) -C os/services/telephonyd
	$(MAKE) -C os/services/wifid
	$(MAKE) -C os/services/alarmd
	$(MAKE) -C os/services/supervisor
arm:
	./os/tools/build_arm.sh
pack:
	./os/tools/pack_rootfs.sh
qemu:
	./os/tools/run_qemu.sh
qemu-gui:
	./os/tools/run_qemu.sh --gui
test: native
	python3 os/tests/test_os.py
sanitize:
	./os/tests/sanitize.sh
test-qemu: arm
	./os/tools/run_qemu.sh --screenshot /tmp/qemu_verify.ppm
