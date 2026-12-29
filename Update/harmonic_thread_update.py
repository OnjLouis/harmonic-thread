"""Check for signed Harmonic Thread releases and replace existing plug-in bundles."""

import argparse
import contextlib
import filecmp
import hashlib
import json
import os
from pathlib import Path
import platform
import re
import shutil
import stat
import subprocess
import sys
import tempfile
import urllib.request
from zipfile import BadZipFile, ZipFile, ZIP_DEFLATED


REPO = "OnjLouis/harmonic-thread"
FOLDER = Path(__file__).resolve().parent
MANIFEST = "harmonic-thread-update.json"
SIGNATURE = "harmonic-thread-update.sig"
MINIMUM = (0, 7, 2)
MAX_ARCHIVE = 128 * 1024 * 1024
PLUGIN = "Harmonic Thread"


def version(tag):
    match = re.fullmatch(r"v(0|[1-9][0-9]{0,5})\.(0|[1-9][0-9]{0,5})\.(0|[1-9][0-9]{0,5})", tag)
    if match:
        parts = tuple(map(int, match.groups()))
        if parts >= MINIMUM:
            return parts
    raise ValueError("The release tag is outside this updater's stable version range.")


class HttpsRedirect(urllib.request.HTTPRedirectHandler):
    def redirect_request(self, req, fp, code, msg, headers, newurl):
        if not newurl.startswith("https://"):
            raise ValueError("The update server offered a non-HTTPS redirect.")
        return super().redirect_request(req, fp, code, msg, headers, newurl)


def download(url, limit, dest=None):
    request = urllib.request.Request(url, headers={"User-Agent": "HarmonicThread-Updater/1"})
    with urllib.request.build_opener(HttpsRedirect()).open(request, timeout=30) as response:
        if dest is None:
            payload = response.read(limit + 1)
            if len(payload) > limit:
                raise ValueError("Release metadata exceeds its size limit.")
            return payload
        received = 0
        with dest.open("xb") as output:
            while True:
                block = response.read(256 * 1024)
                if not block:
                    break
                received += len(block)
                if received > limit:
                    raise ValueError("Download exceeds its signed size.")
                output.write(block)
        if received != limit:
            raise ValueError("Download differs from its signed size.")


def verify_signature(manifest, signature):
    if not signature.is_file() or signature.stat().st_size != 384:
        raise ValueError("The release signature is missing or malformed.")
    if os.name == "nt":
        # Use the Windows cryptography provider with the pinned RSA-3072 public key.
        command = (
            "$ErrorActionPreference='Stop';"
            "$p=[Security.Cryptography.CspParameters]::new(24);"
            "$rsa=[Security.Cryptography.RSACryptoServiceProvider]::new($p);"
            "$rsa.PersistKeyInCsp=$false;"
            "$rsa.FromXmlString([IO.File]::ReadAllText($env:THREADVERIFY_KEY));"
            "$valid=$rsa.VerifyData([IO.File]::ReadAllBytes($env:THREADVERIFY_MANIFEST),"
            "[Security.Cryptography.CryptoConfig]::MapNameToOID('SHA256'),"
            "[IO.File]::ReadAllBytes($env:THREADVERIFY_SIGNATURE));"
            "if(!$valid){exit 1}"
        )
        environment = dict(os.environ, THREADVERIFY_KEY=str(FOLDER / "ReleaseKey.xml"),
                           THREADVERIFY_MANIFEST=str(manifest), THREADVERIFY_SIGNATURE=str(signature))
        powershell = Path(os.environ["SystemRoot"]) / "System32/WindowsPowerShell/v1.0/powershell.exe"
        args = [str(powershell), "-NoLogo", "-NoProfile", "-NonInteractive", "-Command", command]
    else:
        environment = None
        args = ["openssl", "dgst", "-sha256", "-verify", str(FOLDER / "ReleaseKey.pem"),
                "-signature", str(signature), str(manifest)]
    result = subprocess.run(args, env=environment, capture_output=True, timeout=30, check=False)
    if result.returncode:
        raise ValueError("The release signature could not be verified.")


def asset_for(tag, family, work):
    base = f"https://github.com/{REPO}/releases/download/{tag}"
    manifest = work / MANIFEST
    signature = work / SIGNATURE
    manifest.write_bytes(download(f"{base}/{MANIFEST}", 32 * 1024))
    signature.write_bytes(download(f"{base}/{SIGNATURE}", 384))
    verify_signature(manifest, signature)
    data = json.loads(manifest.read_bytes())
    if not isinstance(data, dict) or data.get("product") != "harmonic-thread" or data.get("tag") != tag:
        raise ValueError("The signed manifest identifies another product or version.")
    assets = data.get("assets")
    asset = assets.get(family) if isinstance(assets, dict) else None
    if not isinstance(asset, dict):
        raise ValueError(f"The signed release does not contain a {family} package.")
    filename = f"Harmonic-Thread-{tag[1:]}-{family}.zip"
    digest, length = asset.get("sha256"), asset.get("bytes")
    if (asset.get("name") != filename or not isinstance(digest, str)
            or not re.fullmatch(r"[0-9a-f]{64}", digest)
            or type(length) is not int or not 0 < length <= MAX_ARCHIVE):
        raise ValueError("The signed package description is invalid.")
    return f"{base}/{filename}", digest, length


def file_digest(path):
    with path.open("rb") as handle:
        digest = hashlib.sha256()
        for block in iter(lambda: handle.read(256 * 1024), b""):
            digest.update(block)
    return digest.hexdigest()


def family_and_locations():
    cpu = platform.machine().lower()
    suffixes = {ext: PLUGIN + "." + ext for ext in ("vst3", "clap", "component", "dll")}
    home = Path.home()
    if sys.platform == "win32" and cpu in ("amd64", "x86_64"):
        common = Path(os.environ["CommonProgramW6432"] if "CommonProgramW6432" in os.environ
                      else os.environ["CommonProgramFiles"])
        programs = Path(os.environ.get("ProgramW6432", os.environ["ProgramFiles"]))
        return "windows-x64", {
            suffixes["vst3"]: [common / "VST3"],
            suffixes["clap"]: [common / "CLAP"],
            suffixes["dll"]: [FOLDER.parent, programs / "VstPlugins", programs / "Steinberg/VstPlugins"],
        }
    if sys.platform == "darwin" and cpu == "arm64":
        roots = [Path("/Library/Audio/Plug-Ins"), home / "Library/Audio/Plug-Ins"]
        return "macos-arm64", {suffixes[ext]: [root / folder for root in roots]
                               for ext, folder in [("component", "Components"),
                                                   ("vst3", "VST3"), ("clap", "CLAP")]}
    raise ValueError("This operating system or processor architecture has no update package.")


def plain_path(path):
    for entry in reversed((path, *path.parents)):
        try:
            status = entry.lstat()
        except FileNotFoundError:
            continue
        if stat.S_ISLNK(status.st_mode) or getattr(status, "st_file_attributes", 0) & 0x400:
            raise ValueError(f"A plug-in path references a link or reparse point: {entry}")


def installed_plugins(locations, explicit):
    found = []
    for name, defaults in locations.items():
        paths = [Path(os.path.abspath(folder)) / name for folder in (explicit or defaults)]
        copies = list(dict.fromkeys(item for item in paths if os.path.lexists(item)))
        if len(copies) > 1:
            raise ValueError(f"Multiple copies of {name} were found. Select one folder with --directory.")
        for path in copies:
            plain_path(path)
            if not path.is_file() and not path.is_dir():
                raise ValueError(f"The plug-in path is neither a file nor a bundle: {path}")
            found.append(path)
    return found


def unpack(archive, stage, names):
    with ZipFile(archive) as zipped:
        entries = []
        exact_paths = set()
        prefixes = {}
        length = 0
        for info in zipped.infolist():
            parts = info.orig_filename.removesuffix("/").split("/")
            if len(parts) < 2 or parts[0] != "Plug-ins" or parts[1] not in names:
                continue
            parts = parts[1:]
            for depth, part in enumerate(parts, 1):
                if (not re.fullmatch(r"[A-Za-z0-9_. +()-]+", part) or part in (".", "..")
                        or part.endswith((".", " "))
                        or re.fullmatch(r"(?i:con|prn|aux|nul|com[1-9]|lpt[1-9])", part.split(".")[0])):
                    raise ValueError("The update archive contains an unsafe plug-in path.")
                whole = "/".join(parts[:depth])
                if prefixes.setdefault(whole.casefold(), whole) != whole:
                    raise ValueError("The update archive contains ambiguous plug-in paths.")
            mode = info.external_attr >> 16
            if (stat.S_IFMT(mode) not in (0, stat.S_IFDIR if info.is_dir() else stat.S_IFREG)
                    or whole in exact_paths or info.flag_bits & 1):
                raise ValueError("The update archive contains duplicate or unsupported entries.")
            exact_paths.add(whole)
            length += info.file_size
            if length > MAX_ARCHIVE or len(entries) >= 512:
                raise ValueError("Update files exceed the extraction limit.")
            entries.append((info, stage.joinpath(*parts), mode))
        for info, output, mode in entries:
            if info.is_dir():
                output.mkdir(parents=True, exist_ok=True)
            else:
                output.parent.mkdir(parents=True, exist_ok=True)
                with zipped.open(info) as source, output.open("xb") as target:
                    shutil.copyfileobj(source, target)
                if mode & 0o111:
                    output.chmod(0o755)
        for name in names:
            entry = stage / name
            if not entry.exists() or (entry.is_dir() and not any(path.is_file() for path in entry.rglob("*"))):
                raise ValueError(f"The update archive has no payload for {name}.")


def files_match(current, incoming):
    if current.is_file() and incoming.is_file():
        return filecmp.cmp(current, incoming, shallow=False)
    if not current.is_dir() or not incoming.is_dir():
        return False
    before = {path.relative_to(current) for path in current.rglob("*")}
    after = {path.relative_to(incoming) for path in incoming.rglob("*")}
    if before != after:
        return False
    for name in before:
        left, right = current / name, incoming / name
        plain_path(left)
        if left.is_dir() != right.is_dir() or (left.is_file() and not filecmp.cmp(left, right, shallow=False)):
            return False
    return True


def archive_previous(target, archive):
    with ZipFile(archive, "x", compression=ZIP_DEFLATED) as backup:
        items = [target, *target.rglob("*")] if target.is_dir() else [target]
        for item in items:
            plain_path(item)
            if not item.is_file() and not item.is_dir():
                raise ValueError(f"Cannot back up this special file: {item}")
            backup.write(item, arcname=item.relative_to(target.parent).as_posix())
    with ZipFile(archive) as backup:
        if backup.testzip() is not None:
            raise ValueError("The rollback archive did not pass its integrity check.")


def clear_copy(path, reference):
    # A third party may have added files while the update was running.
    plain_path(path)
    if not files_match(path, reference):
        raise ValueError(f"Leaving changed files at {path}")
    if path.is_file():
        path.unlink()
        return
    for item in sorted(reference.rglob("*"), key=lambda p: len(p.parts), reverse=True):
        copy = path / item.relative_to(reference)
        plain_path(copy)
        if item.is_dir():
            copy.rmdir()
        else:
            copy.unlink()
    path.rmdir()


def replace_plugins(stage, targets):
    transactions = []
    for target in targets:
        plain_path(target)
        if not target.is_absolute() or target.name not in {PLUGIN + ext for ext in (".dll", ".vst3", ".clap", ".component")}:
            raise ValueError("Unexpected plug-in destination")
        plain_path(stage / target.name)
    with contextlib.ExitStack() as locks:
        for parent in sorted({target.parent for target in targets}):
            lock = parent / ".harmonic-thread-update.lock"
            try:
                lock.mkdir()
            except FileExistsError as error:
                raise ValueError(f"An Harmonic Thread update is already active, or needs recovery: {lock}") from error
            locks.callback(lock.rmdir)
        try:
            for target in targets:
                plain_path(target)
                incoming = stage / target.name
                if target.is_dir() != incoming.is_dir() or not target.exists():
                    raise ValueError(f"The installed format differs from the signed package: {target}")
                if files_match(target, incoming):
                    print(f"Already current: {target}")
                    continue
                transaction = Path(tempfile.mkdtemp(prefix=".harmonic-thread-", dir=target.parent))
                transactions.append((target, transaction))
                archive_previous(target, transaction / "previous.zip")
                if incoming.is_dir():
                    shutil.copytree(incoming, transaction / "incoming")
                else:
                    shutil.copy2(incoming, transaction / "incoming")
            for target, transaction in transactions:
                target.rename(transaction / "previous")
                (transaction / "incoming").rename(target)
        except BaseException:
            for target, transaction in reversed(transactions):
                previous = transaction / "previous"
                pending = transaction / "incoming"
                try:
                    if previous.exists():
                        if target.exists():
                            if pending.exists():
                                raise ValueError(f"An unexpected file appeared at {target}")
                            target.rename(pending)
                        previous.rename(target)
                    if pending.exists():
                        clear_copy(pending, stage / target.name)
                    (transaction / "previous.zip").unlink(missing_ok=True)
                    transaction.rmdir()
                except (OSError, ValueError) as error:
                    print(f"Automatic recovery needs attention: {error}. Original: {previous}", file=sys.stderr)
            raise
        for target, transaction in transactions:
            previous = transaction / "previous"
            try:
                plain_path(previous)
                with ZipFile(transaction / "previous.zip") as baseline:
                    for entry in sorted(baseline.infolist(), key=lambda e: len(Path(e.filename).parts), reverse=True):
                        item = previous.joinpath(*Path(entry.filename).parts[1:])
                        plain_path(item)
                        if entry.is_dir():
                            item.rmdir()
                        elif item.is_file() and item.read_bytes() == baseline.read(entry):
                            item.unlink()
                        else:
                            raise ValueError("The original changed during installation")
            except (OSError, ValueError, BadZipFile) as error:
                print(f"Updated, but the original could not be cleared from {previous}: {error}",
                      file=sys.stderr)
            print(f"Updated: {target}")
            print(f"Rollback archive: {transaction / 'previous.zip'}")


def desktop_release(releases):
    candidates = []
    for release in releases:
        tag = release.get("tag_name", "")
        if release.get("draft") or release.get("prerelease") or not re.fullmatch(r"v[0-9]+[.][0-9]+[.][0-9]+", tag):
            continue
        try:
            number = version(tag)
        except ValueError:
            continue
        names = {item.get("name") for item in release.get("assets", [])}
        if MANIFEST in names or any(str(name).startswith("Harmonic-Thread-") and str(name).endswith(".zip") for name in names):
            candidates.append((number, tag))
    if not candidates:
        raise ValueError("No compatible stable desktop release was found.")
    return max(candidates)[1]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--check", action="store_true", help="verify the latest release without downloading the plug-ins")
    mode.add_argument("--apply", action="store_true", help="update existing copies after you have closed every host")
    parser.add_argument("--directory", action="append", type=Path,
                        help="search this exact plug-in folder instead of standard folders; may be repeated")
    args = parser.parse_args()
    try:
        family, locations = family_and_locations()
        releases = json.loads(download(f"https://api.github.com/repos/{REPO}/releases?per_page=30", 4 * 1024 * 1024))
        tag = desktop_release(releases)
        with tempfile.TemporaryDirectory(prefix="harmonic-thread-update-") as scratch:
            work = Path(scratch)
            url, digest, length = asset_for(tag, family, work)
            print(f"Latest signed Harmonic Thread release for {family}: {tag[1:]}")
            if args.check:
                return 0
            targets = installed_plugins(locations, args.directory)
            if not targets:
                print("Install a plug-in from the platform download first, or pass its folder with --directory.")
                return 1
            for path in targets:
                print(f"Found: {path}")
            if not args.apply:
                if not sys.stdin.isatty() or input("Quit all audio hosts, then type yes to update: ").strip().lower() != "yes":
                    return 0
            package = work / "package.zip"
            download(url, length, package)
            if file_digest(package) != digest:
                raise ValueError("The downloaded archive failed its signed SHA-256 check.")
            stage = work / "payload"
            stage.mkdir()
            unpack(package, stage, {target.name for target in targets})
            replace_plugins(stage, targets)
    except (OSError, KeyError, TypeError, ValueError, AttributeError, BadZipFile, subprocess.SubprocessError) as error:
        print(f"Harmonic Thread update stopped: {error}", file=sys.stderr)
        return 1
    except (EOFError, KeyboardInterrupt):
        print("Harmonic Thread update cancelled.", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
