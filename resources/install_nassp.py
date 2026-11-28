"""Install the NASSP 9 preview as data using the Orbiter NASSP installer's checks."""
# Adapted from Utils/NASSP/install_addon.py in dcajacob/orbiter-cross-platform.
# The catalog pins the manifest, which in turn pins every host and payload file.

import argparse
import fcntl
import hashlib
import json
import os
from pathlib import Path
import shutil
import sys
import tempfile
import zipfile


REGISTRY = 'assets/Config/MFD/ScriptMFD.cfg'
AGC_ENTRY = rb'MFD\AGCDECMFD.cfg'
AGC_FILES = ('assets/Config/MFD/AGCDECMFD.cfg', 'assets/Config/MFD/AGCDECMFD.lua')


def register_agc(data):
    """Append the active instrument without reserializing existing lines."""
    if any(line.replace(b'/', b'\\').lower() == AGC_ENTRY.lower() for line in data.splitlines()):
        return data
    newline = b'\r\n' if b'\r\n' in data else b'\n'
    separator = newline if data and not data.endswith(b'\n') else b''
    return data + separator + AGC_ENTRY + newline


def digest(path):
    with path.open('rb') as stream:
        return hashlib.file_digest(stream, 'sha256').hexdigest()


def local(root, name):
    path = root / name
    if Path(name).is_absolute() or '..' in Path(name).parts or path.resolve() != path:
        raise ValueError(f'Unexpected installation path: {name}')
    return path


def checked_manifest(archive):
    info = archive.getinfo('nassp.json')
    if info.file_size > 1024 * 1024:
        raise ValueError('Unexpected NASSP manifest size')
    data = archive.read(info)
    if hashlib.sha256(data).hexdigest() != '3de0ce967e97aa53c793cb18e2f4fcd490465af3f00874e5d9c96eb2f9f2431c':
        raise ValueError('Choose the NASSP 9 package for the supported unified Ubuntu 26.04 x86-64 build')
    return json.loads(data)


def install(archive, manifest, root, verify_only):
    for name, checksum in manifest['runtime'].items():
        path = local(root, name)
        if not path.is_file() or digest(path) != checksum:
            raise ValueError(f'This NASSP package needs the matching Orbiter runtime ({name})')
    profile_file = local(root, 'Launchpad profile.json')
    profile = json.loads(profile_file.read_bytes())
    for key, value in {'assets': 'assets', 'modules': 'runtime/NativeModules', 'data': 'data',
                       'executable': 'runtime/orbiter-production'}.items():
        if profile.get(key) != value:
            raise ValueError(f'Unexpected {key} in {profile_file}')
    if REGISTRY in manifest['files'] or not all(name in manifest['files'] for name in AGC_FILES):
        raise ValueError('The NASSP payload must supply both AGCDECMFD files and leave the shared registry in place')
    registry = local(root, REGISTRY)
    if not registry.is_file():
        raise ValueError(f'Missing stock registry: {registry}')
    if verify_only:
        contents = registry.read_bytes()
        if register_agc(contents) != contents:
            raise ValueError(f'Missing AGCDECMFD registration in {registry}')
    missing = []
    for name, checksum in manifest['files'].items():
        path = local(root, name)
        if not path.exists():
            missing.append(name)
        elif not path.is_file() or digest(path) != checksum:
            raise ValueError(f'Existing file differs: {name}')
    if verify_only and missing:
        raise ValueError(f'Missing installed file: {missing[0]}')
    if not verify_only:
        # Verify the entire payload before publishing files. Existing files are
        # never replaced; a retry can finish an interrupted publication.
        with tempfile.TemporaryDirectory(dir=root, prefix='.nassp-') as work:
            stage = Path(work)
            for name in missing:
                staged = stage / name
                staged.parent.mkdir(parents=True, exist_ok=True)
                with archive.open('payload/' + name) as source, staged.open('wb') as output:
                    shutil.copyfileobj(source, output, 1024 * 1024)
                if digest(staged) != manifest['files'][name]:
                    raise ValueError(f'Archive checksum differs: {name}')
                staged.chmod(0o644)
            for name in missing:
                path = local(root, name)
                path.parent.mkdir(parents=True, exist_ok=True)
                os.link(stage / name, path)
            # Payload extraction can take time. Merge into the current registry.
            registry = local(root, REGISTRY)
            contents = registry.read_bytes()
            registered = register_agc(contents)
            if registered != contents:
                updated = stage / 'ScriptMFD.cfg'
                updated.write_bytes(registered)
                shutil.copymode(registry, updated)
                os.replace(updated, registry)
            if 'xrsoundAssets' not in profile:
                profile['xrsoundAssets'] = 'assets'
                updated = stage / 'profile.json'
                updated.write_text(json.dumps(profile, indent=2) + '\n')
                shutil.copymode(profile_file, updated)
                os.replace(updated, profile_file)
    print(f"Verified {len(manifest['files']):,} NASSP package files in {root}")
    if not verify_only:
        print('Open the usual Launchpad. In Modules, enable ApolloRTCCMFD and ProjectApolloMFD.')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('package', type=Path, help='Prebuilt NASSP package')
    parser.add_argument('installation', type=Path, help='Directory containing Launch Orbiter.sh')
    parser.add_argument('--verify-only', action='store_true')
    args = parser.parse_args()
    if sys.version_info < (3, 12):
        parser.exit(1, 'NASSP needs Python 3.12 or later.\n')
    root = args.installation.resolve()
    try:
        with zipfile.ZipFile(args.package) as archive:
            lock = os.open(root, os.O_RDONLY | os.O_DIRECTORY)
            try:
                fcntl.flock(lock, fcntl.LOCK_SH if args.verify_only else fcntl.LOCK_EX)
                install(archive, checked_manifest(archive), root, args.verify_only)
            finally:
                os.close(lock)
    except (OSError, ValueError, KeyError, RuntimeError, zipfile.BadZipFile) as exc:
        parser.exit(1, f'NASSP: {exc}\n')


if __name__ == '__main__':
    main()
