"""Install optional mission files or stage a verified Linux OpenGL player package."""
import argparse
from contextlib import contextmanager
import fcntl
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tarfile
import tempfile
from urllib.request import urlopen


BUNDLE = "Gemini-VIII-Linux-OpenGL-x86_64"
ARCHIVE = BUNDLE + ".tar.zst"
URL = "https://github.com/dcajacob/gemini4orbiter/releases/download/gemini-viii-linux-opengl-20261123/"
ARCHIVE_HASH = "dfbe03b50f27885f2f24299abbbb52480d56bf21ee16ae18ba8c23da27663c2b"
PARTS = (("d8793e999b91252b0c4b52e8b679bf354f2a9829495e79f8756e6226d0d83ab9", 1887436800),
         ("dfbe9cf3ed6e2d62d1082ad5983405c11f8fa95d6d7540f27d05f12511ed6145", 1820784605))


class PackageFolderRequired(ValueError):
    """The Qt launcher can resume installation with a different source folder."""
    exit_code = 3


def digest(path):
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def local(root, name):
    path = root / name
    if Path(name).is_absolute() or ".." in Path(name).parts or path.resolve() != path:
        raise ValueError(f"Unexpected installation path: {name}")
    return path


@contextmanager
def locked(directory):
    fd = os.open(directory, os.O_RDONLY | os.O_DIRECTORY)
    try:
        fcntl.flock(fd, fcntl.LOCK_EX)
        yield
    finally:
        os.close(fd)


@contextmanager
def verified_archive(package, work):
    if package and not package.name.endswith(".part01"):
        with package.open("rb") as archive:
            if hashlib.file_digest(archive, "sha256").hexdigest() != ARCHIVE_HASH:
                raise ValueError("Choose the November 23 Gemini VIII OpenGL release archive or its first part.")
            archive.seek(0)
            yield archive
        return

    with tempfile.TemporaryFile(dir=work) as archive:
        combined = hashlib.sha256()
        total = sum(size for _, size in PARTS)
        received = 0
        for i, (expected, size) in enumerate(PARTS, 1):
            suffix = f".part{i:02d}"
            print(f"{'Checking' if package else 'Downloading'} release part {i} of {len(PARTS)}…", flush=True)
            part = package.with_suffix(suffix).open("rb") if package else urlopen(URL + ARCHIVE + suffix, timeout=60)
            with part:
                checksum = hashlib.sha256()
                count = 0
                for chunk in iter(lambda: part.read(1024 * 1024), b""):
                    count += len(chunk)
                    if count > size:
                        raise ValueError(f"Incorrect size for {suffix}")
                    checksum.update(chunk)
                    combined.update(chunk)
                    archive.write(chunk)
                    received += len(chunk)
                    if not package and received // (64 << 20) != (received - len(chunk)) // (64 << 20):
                        print(f"Downloading Gemini VIII: {received // 1_000_000:,} of {total // 1_000_000:,} MB", flush=True)
            if count != size or checksum.hexdigest() != expected:
                raise ValueError(f"Incomplete or incorrect Gemini release part {i}")
        if combined.hexdigest() != ARCHIVE_HASH:
            raise ValueError("Gemini archive checksum mismatch")
        archive.seek(0)
        yield archive


def extract(package, stage, wanted=None):
    if not shutil.which("zstd"):
        raise ValueError("Install zstd to unpack the Gemini release.")
    with verified_archive(package, stage) as archive:
        print("Unpacking the verified Gemini VIII release…", flush=True)
        with subprocess.Popen(["zstd", "-dc"], stdin=archive, stdout=subprocess.PIPE) as decoder:
            try:
                with tarfile.open(fileobj=decoder.stdout, mode="r|") as tar:
                    for member in tar:
                        name = Path(member.name)
                        if name.parts[:1] != (BUNDLE,) or ".." in name.parts:
                            raise ValueError(f"Unexpected release path: {name}")
                        if member.isdir():
                            if wanted is None:
                                (stage / name).mkdir(parents=True, exist_ok=True)
                            continue
                        if not member.isfile():
                            raise ValueError(f"Unexpected release entry: {name}")
                        rel = name.relative_to(BUNDLE).as_posix()
                        if wanted is not None and rel not in wanted:
                            continue
                        out = stage / name
                        out.parent.mkdir(parents=True, exist_ok=True)
                        with out.open("xb") as dst, tar.extractfile(member) as src:
                            shutil.copyfileobj(src, dst, 1024 * 1024)
                        out.chmod(0o755 if member.mode & 0o111 else 0o644)
                # tarfile stops at the end marker. Drain any trailing tar padding.
                while decoder.stdout.read(1024 * 1024):
                    pass
                if decoder.wait():
                    raise ValueError("Could not decompress Gemini release")
            finally:
                decoder.stdout.close()
    return stage / BUNDLE


def stage_directory(package, stage, manifest, wanted):
    title = manifest["name"]
    if package is None or not package.is_dir():
        raise PackageFolderRequired(f"Choose the qualified native {title} package folder.")
    package = package.resolve(strict=True)
    verify_engine(package / "engine", manifest["engine"], title)
    source = stage / "player"
    player = manifest.get("playerFiles")
    if wanted is not None:
        names = wanted
    elif player is not None:
        # A complete SpaceX profile also contains independent vehicle add-ons.
        # Copy only the pinned host files and this mission's own payload.
        names = {str(Path(folder) / filename) for folder, filenames in player.items() for filename in filenames}
        names.update(manifest["files"])
    else:
        # Only these release trees participate in setup. Personal saves, logs and
        # qualification evidence are outside the player package fingerprint.
        names = ["Keymap.cfg", "Orbiter.cfg", "launch-orbiter", "orbiter-profile.json", "README-MERCURY.md"]
        for name in ("engine", "resources", "licenses", "celestial-data", "planet-archives"):
            folder = local(package, name)
            if not folder.is_dir() or folder in stage.resolve().parents:
                raise ValueError(f"Invalid {title} package directory: {folder}")
            for path in folder.rglob("*"):
                if path.is_symlink() or not (path.is_dir() or path.is_file()):
                    raise ValueError(f"Unexpected {title} package entry: {path}")
                if path.is_file():
                    names.append(path.relative_to(package).as_posix())
    print(f"Checking and copying {title} files…", flush=True)
    tree = hashlib.sha256()
    for name in sorted(names):
        original = local(package, name)
        if not original.is_file():
            raise PackageFolderRequired(f"Missing {title} package file: {name}")
        dest = source / name
        dest.parent.mkdir(exist_ok=True, parents=True)
        shutil.copyfile(original, dest)
        executable = bool(original.stat().st_mode & 0o111)
        dest.chmod(0o755 if executable else 0o644)
        if wanted is None:
            checksum = digest(dest)
            if player is not None and name in manifest["files"]:
                if checksum != manifest["files"][name]:
                    raise ValueError(f"Add-on payload differs: {name}")
            else:
                tree.update(name.encode() + b"\0" + bytes([executable]) + bytes.fromhex(checksum))
    if wanted is None:
        if tree.hexdigest() != manifest["directorySha256"]:
            raise ValueError(f"This folder differs from the qualified native {title} player package.")
        if player is not None:
            (source / "Orbiter.cfg").write_text(manifest["initialConfig"])

    return source


def stage_release(manifest, package, stage, wanted=None):
    if "directorySha256" in manifest:
        return stage_directory(package, stage, manifest, wanted)
    return extract(package, stage, wanted)


def verify_engine(engine, hashes, title):
    for name, checksum in hashes.items():
        path = local(engine, name)
        if not path.is_file() or digest(path) != checksum:
            raise ValueError(f"{title} requires the matching OpenGL engine ({name}).")


def configure_earth(data, entry):
    lines = data.splitlines(keepends=True)
    for start, line in enumerate(lines):
        if line.strip().upper() != b"BEGIN_SURFBASE":
            continue
        for end in range(start + 1, len(lines)):
            if lines[end].strip().upper() == b"END_SURFBASE":
                if not any(existing.strip().lower().split() == entry.lower().split()
                           for existing in lines[start + 1:end]):
                    newline = b"\r\n" if line.endswith(b"\r\n") else b"\n"
                    lines.insert(start + 1, entry + newline)
                return b"".join(lines)
    raise ValueError("The installed Earth.cfg has no BEGIN_SURFBASE section for the mission launch sites.")


def install(root, layout, manifest, package):
    files = manifest["files"]
    entry = manifest["baseEntry"].encode("ascii")
    engine, assets = ("engine", "resources") if layout == "bundle" else ("runtime", "assets")
    destinations = {"engine": engine, "resources": assets, "planet-archives": "planet-archives" if layout == "bundle" else "planets"}
    with locked(root):
        verify_engine(root / engine, manifest["engine"], manifest["name"])
        missing = {}
        for rel, checksum in files.items():
            parts = Path(rel).parts
            prefix = destinations.get(parts[0], parts[0])
            dest = local(root, Path(prefix, *parts[1:]))
            if not dest.exists():
                missing[rel] = dest
            elif not dest.is_file() or digest(dest) != checksum:
                raise ValueError(f"Existing file differs: {dest}")
        earth = local(root, Path(assets, "Config/Earth.cfg"))
        configure_earth(earth.read_bytes(), entry)
        with tempfile.TemporaryDirectory(prefix=".orbiter-addon-", dir=root) as work:
            stage = Path(work)
            if missing:
                source = stage_release(manifest, package, stage, missing)
                for rel in missing:
                    if digest(source / rel) != files[rel]:
                        raise ValueError(f"Add-on payload differs: {rel}")
                for rel, dest in missing.items():
                    local(root, dest.relative_to(root))
                    dest.parent.mkdir(parents=True, exist_ok=True)
                    os.link(source / rel, dest)
            local(root, earth.relative_to(root))
            before = earth.read_bytes()
            after = configure_earth(before, entry)
            if before != after:
                update = stage / "Earth.cfg"
                update.write_bytes(after)
                shutil.copymode(earth, update)
                os.replace(update, earth)


def setup(root, manifest, package):
    root.parent.mkdir(parents=True, exist_ok=True)
    with locked(root.parent):
        if os.path.lexists(root):
            raise ValueError(f"Destination already exists: {root}. Select its profile in Setup or choose another installation.")
        with tempfile.TemporaryDirectory(prefix=".orbiter-addon-", dir=root.parent) as work:
            source = stage_release(manifest, package, Path(work))
            verify_engine(source / "engine", manifest["engine"], manifest["name"])
            # Preserve the release's bundled launcher and its original profile.
            # Register the scenario-capable engine in the unified OpenGL family.
            profile = json.loads((source / "orbiter-profile.json").read_text())
            profile["executable"] = "engine/orbiter-production"
            # Legacy engine uses OpenGL by default and does not accept --graphics.
            (source / "Launchpad profile.json").write_text(json.dumps(profile, indent=2) + "\n")
            (source / "user/Scenarios").mkdir(parents=True, exist_ok=True)
            source.rename(root)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("operation", choices=("setup", "bundle", "stock"))
    parser.add_argument("root", type=Path)
    parser.add_argument("package", nargs="?", type=Path)
    args = parser.parse_args()
    title = "Add-on installer"
    try:
        if sys.version_info < (3, 11):
            raise ValueError("Install Python 3.11 or later to install this add-on.")
        manifest = json.load(sys.stdin)
        title = manifest["name"]
        if args.operation == "setup":
            setup(args.root.absolute(), manifest, args.package)
        else:
            install(args.root.resolve(strict=True), args.operation, manifest, args.package)
    except PackageFolderRequired as exc:
        parser.exit(exc.exit_code, f"{title}: {exc}\n")
    except (OSError, ValueError, KeyError, tarfile.TarError) as exc:
        parser.exit(1, f"{title}: {exc}\n")


if __name__ == "__main__":
    main()
