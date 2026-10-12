#!/usr/bin/env python3
"""Assemble a partitioned QEMU SD image, preserving its existing data volume."""
import fcntl
import hashlib
import json
import os
from pathlib import Path
import shutil
import struct
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
QEMU = ROOT / "os/qemu"
ROOTFS = QEMU / "rootfs"
IMAGE = QEMU / "rootfs.ext4"
SECTOR = 512
ROOT_START, ROOT_SECTORS = 2048, 131072
DATA_START, DATA_SECTORS = ROOT_START + ROOT_SECTORS, 131072
DISK_SIZE = 256 * 1024 * 1024


def partition(start, size):
    return struct.pack("<B3sB3sII", 0, b"\xfe\xff\xff", 0x83, b"\xfe\xff\xff", start, size)


def copy_extent(source, destination, count):
    while count:
        data = source.read(min(count, 1024 * 1024))
        if not data:
            raise RuntimeError("Truncated data volume")
        destination.write(data)
        count -= len(data)


def main():
    QEMU.mkdir(exist_ok=True)
    with (QEMU / ".pack.lock").open("w") as lock:
        fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
        # QEMU takes a POSIX file lock on the backing disk. Refuse a live image.
        if IMAGE.exists():
            with IMAGE.open("r+b") as old:
                fcntl.lockf(old, fcntl.LOCK_EX | fcntl.LOCK_NB)
        for component, binary in [("launcher", "launcher"), ("services/telephonyd", "telephonyd"),
                                  ("services/wifid", "wifid"), ("services/alarmd", "alarmd"),
                                  ("services/supervisor", "phone-supervise")]:
            source = ROOT / "os" / component / "bin" / ("launcher_arm" if binary == "launcher" else binary + "_arm")
            if not source.is_file():
                raise RuntimeError(f"Missing ARM binary: {source}; run make arm")
            target = ROOTFS / "usr/bin" / binary
            target.parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(source, target)
            target.chmod(0o755)
        scripts = ROOTFS / "usr/libexec/wifid"
        scripts.mkdir(parents=True, exist_ok=True)
        for source in (ROOT / "os/services/wifid/scripts").glob("*.sh"):
            shutil.copy2(source, scripts / source.name)
            (scripts / source.name).chmod(0o755)
        shutil.copy2(ROOT / 'os/tools/soak.sh', ROOTFS / 'usr/bin/phone-soak')
        (ROOTFS / 'usr/bin/phone-soak').chmod(0o755)
        assets = ROOTFS / 'usr/share/featurephone'
        assets.mkdir(parents=True, exist_ok=True)
        shutil.copy2(ROOT / 'os/launcher/assets/alarm.wav', assets / 'alarm.wav')
        for folder in ["data", "tmp", "run", "dev/pts", "proc", "sys"]:
            (ROOTFS / folder).mkdir(parents=True, exist_ok=True)
        # /var writes belong to the bounded runtime tmpfs on the read-only root.
        for name, target in [("run", "/run"), ("log", "/run/log"), ("lock", "/run/lock")]:
            link = ROOTFS / "var" / name
            link.parent.mkdir(parents=True, exist_ok=True)
            if link.is_dir() and not link.is_symlink():
                if any(link.iterdir()):
                    raise RuntimeError(f"Nonempty runtime directory must be reviewed: {link}")
                link.rmdir()
            if not link.is_symlink():
                link.symlink_to(target)
        with tempfile.TemporaryDirectory(dir=QEMU, prefix="pack-") as tmp:
            tmp = Path(tmp)
            root_image, data_image, disk = tmp / "root.ext4", tmp / "data.ext4", tmp / "disk.img"
            subprocess.run(["/sbin/mke2fs", "-q", "-d", str(ROOTFS), "-t", "ext4", "-F", str(root_image), "64M"], check=True)
            preserved = False
            if IMAGE.exists():
                with IMAGE.open("rb") as old:
                    mbr = old.read(SECTOR)
                    if mbr[510:512] == b"\x55\xaa" and mbr[462:478] == partition(DATA_START, DATA_SECTORS):
                        old.seek(DATA_START * SECTOR)
                        with data_image.open("wb") as out:
                            copy_extent(old, out, DATA_SECTORS * SECTOR)
                        preserved = True
            if not preserved:
                subprocess.run(["/sbin/mke2fs", "-q", "-t", "ext4", "-L", "phone-data", "-F", str(data_image), "64M"], check=True)
            mbr = bytearray(SECTOR)
            mbr[446:462] = partition(ROOT_START, ROOT_SECTORS)
            mbr[462:478] = partition(DATA_START, DATA_SECTORS)
            mbr[510:512] = b"\x55\xaa"
            with disk.open("wb") as out:
                out.truncate(DISK_SIZE)
                out.write(mbr)
                for start, image in [(ROOT_START, root_image), (DATA_START, data_image)]:
                    out.seek(start * SECTOR)
                    with image.open("rb") as source:
                        copy_extent(source, out, image.stat().st_size)
                out.flush()
                os.fsync(out.fileno())
            os.replace(disk, IMAGE)
            directory_fd = os.open(QEMU, os.O_DIRECTORY)
            try:
                os.fsync(directory_fd)
            finally:
                os.close(directory_fd)
        (QEMU / "image-manifest.json").write_text(json.dumps({"format": 1, "root_partition": 1, "data_partition": 2,
             "mode": "simulation", "data_preserved": preserved, "kernel_sha256": hashlib.sha256((QEMU / "kernel/kernel-5.4.51.img").read_bytes()).hexdigest(), "binaries": {p.name: hashlib.sha256(p.read_bytes()).hexdigest() for p in (ROOTFS / "usr/bin").iterdir() if p.is_file() and p.name in ("launcher", "telephonyd", "wifid", "alarmd", "phone-supervise")}}, indent=2) + "\n")
        print(f"Packed {IMAGE}; existing data preserved: {preserved}")


if __name__ == "__main__":
    main()
