#!/usr/bin/env python3
"""Offline data backup/restore. Never flashes a device or downloads an update."""
import argparse
import fcntl
import hashlib
import json
import os
from pathlib import Path
import shutil
import tarfile
import tempfile


def sync_dir(path):
    fd = os.open(path, os.O_DIRECTORY)
    try:
        os.fsync(fd)
    finally:
        os.close(fd)


def backup(data, archive):
    data = data.resolve(strict=True)
    archive = archive.resolve()
    if archive.is_relative_to(data):
        raise ValueError('Backup must be outside the data directory')
    archive.parent.mkdir(parents=True, exist_ok=True)
    with (data / '.lock').open('a+') as lock:
        fcntl.flock(lock, fcntl.LOCK_EX)
        with tempfile.NamedTemporaryFile(dir=archive.parent, delete=False) as staged:
            os.chmod(staged.name, 0o600)
            temporary = Path(staged.name)
        try:
            with tarfile.open(temporary, 'w:gz') as out:
                for file in sorted(data.rglob('*')):
                    if file.is_symlink():
                        raise ValueError('Symlinks are not supported in phone data')
                    if file.is_file() and file.name not in ('.lock', 'RESTORE_IN_PROGRESS') and not file.name.endswith('.tmp'):
                        out.add(file, arcname=str(file.relative_to(data)), recursive=False)
            with temporary.open('rb') as file:
                os.fsync(file.fileno())
            os.replace(temporary, archive)
            sync_dir(archive.parent)
        finally:
            temporary.unlink(missing_ok=True)
    print(f'Backup saved with private permissions: {archive}')


def restore(data, archive, offline):
    if not offline:
        raise ValueError('Stop all phone services and pass --offline before restoring')
    data = data.resolve(strict=True)
    archive = archive.resolve(strict=True)
    if archive.stat().st_size > 64 * 1024 * 1024:
        raise ValueError('Compressed backup exceeds size limit')
    if archive.is_relative_to(data):
        raise ValueError('Restore archive must be outside the data directory')
    for existing in data.rglob('*'):
        if existing.is_symlink():
            raise ValueError('Restore destination contains a symlink')
    with tempfile.TemporaryDirectory(dir=data.parent, prefix='phone-restore-') as temp:
        staged = Path(temp)
        with tarfile.open(archive, 'r:gz') as source:
            total = 0
            names = set()
            for member in source.getmembers():
                name = Path(member.name)
                if len(names) >= 2000 or not member.isfile() or not name.parts or name.is_absolute() or '..' in name.parts or str(name) in names or name.name in ('.lock', 'RESTORE_IN_PROGRESS'):
                    raise ValueError('Unsafe or duplicate backup entry')
                if member.size > 1024 * 1024:
                    raise ValueError('Backup entry exceeds collection size limit')
                names.add(str(name))
                total += member.size
                if total > 32 * 1024 * 1024:
                    raise ValueError('Backup exceeds data size limit')
                target = staged / name
                target.parent.mkdir(parents=True, exist_ok=True)
                payload = source.extractfile(member).read()
                if target.suffix == '.json':
                    document = json.loads(payload)
                    if document.get('schema') != 1 or 'data' not in document:
                        raise ValueError('Unsupported data schema in backup')
                target.write_bytes(payload)
                target.chmod(0o600)
        with (data / '.lock').open('a+') as lock:
            fcntl.flock(lock, fcntl.LOCK_EX)
            marker = data / 'RESTORE_IN_PROGRESS'
            marker.write_text(hashlib.sha256(archive.read_bytes()).hexdigest() + '\n')
            with marker.open('rb') as file:
                os.fsync(file.fileno())
            sync_dir(data)
            # The marker blocks service storage until every collection is installed.
            for file in staged.rglob('*'):
                if not file.is_file():
                    continue
                target = data / file.relative_to(staged)
                target.parent.mkdir(parents=True, exist_ok=True)
                if target.parent.is_symlink() or target.is_symlink():
                    raise ValueError('Restore destination contains a symlink')
                temporary = target.with_name(target.name + '.tmp')
                shutil.copyfile(file, temporary)
                temporary.chmod(0o600)
                with temporary.open('rb') as stream:
                    os.fsync(stream.fileno())
                os.replace(temporary, target)
                sync_dir(target.parent)
            for file in data.rglob('*'):
                if file.is_file() and file.name not in ('.lock', 'RESTORE_IN_PROGRESS') and str(file.relative_to(data)) not in names:
                    file.unlink()
            marker.unlink()
            sync_dir(data)
    print('Data restored. Phone services may now be started.')


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('action', choices=['backup', 'restore'])
    parser.add_argument('data', type=Path)
    parser.add_argument('archive', type=Path)
    parser.add_argument('--offline', action='store_true')
    args = parser.parse_args()
    if args.action == 'backup':
        backup(args.data, args.archive)
    else:
        restore(args.data, args.archive, args.offline)
