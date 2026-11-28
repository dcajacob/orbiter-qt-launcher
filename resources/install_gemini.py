"""Install Gemini VIII from the checksum-pinned Linux OpenGL player release."""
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
BASE_ENTRY = rb"DIR Earth\BaseGemini CONTEXT Gemini"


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


def verify_engine(engine, hashes):
    for name, checksum in hashes.items():
        path = local(engine, name)
        if not path.is_file() or digest(path) != checksum:
            raise ValueError(f"This Gemini package requires the matching OpenGL engine ({name}).")


def configure_earth(data):
    lines = data.splitlines(keepends=True)
    for start, line in enumerate(lines):
        if line.strip().upper() != b"BEGIN_SURFBASE":
            continue
        for end in range(start + 1, len(lines)):
            if lines[end].strip().upper() == b"END_SURFBASE":
                if not any(entry.strip().lower().split() == BASE_ENTRY.lower().split()
                           for entry in lines[start + 1:end]):
                    newline = b"\r\n" if line.endswith(b"\r\n") else b"\n"
                    lines.insert(start + 1, BASE_ENTRY + newline)
                return b"".join(lines)
    raise ValueError("The installed Earth.cfg has no BEGIN_SURFBASE section for the Gemini launch sites.")


def install(root, layout, manifest, package):
    files = manifest["files"]
    engine, assets = ("engine", "resources") if layout == "bundle" else ("runtime", "assets")
    with locked(root):
        verify_engine(root / engine, manifest["engine"])
        missing = {}
        for rel, checksum in files.items():
            parts = Path(rel).parts
            prefix = {"engine": engine, "resources": assets}.get(parts[0], parts[0])
            dest = local(root, Path(prefix, *parts[1:]))
            if not dest.exists():
                missing[rel] = dest
            elif not dest.is_file() or digest(dest) != checksum:
                raise ValueError(f"Existing file differs: {dest}")
        earth = local(root, Path(assets, "Config/Earth.cfg"))
        configure_earth(earth.read_bytes())
        with tempfile.TemporaryDirectory(prefix=".gemini-", dir=root) as work:
            stage = Path(work)
            if missing:
                source = extract(package, stage, missing)
                for rel in missing:
                    if digest(source / rel) != files[rel]:
                        raise ValueError(f"Gemini payload differs: {rel}")
                for rel, dest in missing.items():
                    local(root, dest.relative_to(root))
                    dest.parent.mkdir(parents=True, exist_ok=True)
                    os.link(source / rel, dest)
            local(root, earth.relative_to(root))
            before = earth.read_bytes()
            after = configure_earth(before)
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
        with tempfile.TemporaryDirectory(prefix=".gemini-", dir=root.parent) as work:
            source = extract(package, Path(work))
            verify_engine(source / "engine", manifest["engine"])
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
    try:
        if sys.version_info < (3, 11):
            raise ValueError("Install Python 3.11 or later to install Gemini VIII.")
        manifest = json.load(sys.stdin)
        if args.operation == "setup":
            setup(args.root.absolute(), manifest, args.package)
        else:
            install(args.root.resolve(strict=True), args.operation, manifest, args.package)
    except (OSError, ValueError, KeyError, tarfile.TarError) as exc:
        parser.exit(1, f"Gemini VIII: {exc}\n")


if __name__ == "__main__":
    main()
