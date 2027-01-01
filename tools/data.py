"""Synchronize games/*/data with a mounted share or a portable ZIP."""
import argparse
import contextlib
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import stat
import sys
import tempfile
import unicodedata
import zipfile

ROOT = Path(__file__).resolve().parents[1]
INDEX = "SHA256.json"
PENDING = ".pending.json"
CONFIG = ROOT / ".tools-data"
BLOCK = 1024 * 1024


def require(condition, message):
    if not condition:
        raise ValueError(message)


def digest(path):
    h = hashlib.sha256()
    with path.open("rb") as f:
        for block in iter(lambda: f.read(BLOCK), b""):
            h.update(block)
    return h.hexdigest()


def check_names(names):
    # Reject ambiguous paths before writing anything, even on a case-sensitive host.
    seen = {}
    files = set()
    for name in names:
        parts = name.split("/")
        require(len(parts) >= 4 and parts[0] == "games" and parts[2] == "data",
                f"Outside game data: {name!r}")
        for i, part in enumerate(parts):
            require(part and not part.endswith((".", " ")) and
                    not re.search(r'[<>:"\\|?*\x00-\x1f]', part) and
                    not re.match(r"(?i)^(con|prn|aux|nul|com[1-9]|lpt[1-9])(\.|$)", part),
                    f"Non-portable path: {name!r}")
            prefix = "/".join(parts[:i+1])
            key = unicodedata.normalize("NFC", prefix).casefold()
            require(seen.setdefault(key, prefix) == prefix and prefix not in files,
                    f"Duplicate or conflicting path: {prefix}")
        files.add(name)
    for name in files:
        require(not any(p.as_posix() in files for p in Path(name).parents),
                f"File used as directory: {name}")


def regular(path):
    # Avoid traversing symlinks, Windows junctions and other reparse points.
    try:
        info = path.lstat()
    except FileNotFoundError:
        return
    require((stat.S_ISDIR(info.st_mode) or stat.S_ISREG(info.st_mode)) and
            not getattr(info, "st_file_attributes", 0) & 0x400, f"Unsafe path: {path}")


def target(root, name):
    path = root
    for part in name.split("/"):
        path = path / part
        regular(path)
    return path


def scan(root, game=None):
    def walk(folder):
        for p in sorted(folder.iterdir()):
            regular(p)
            if p.name in (".DS_Store", "Thumbs.db", "desktop.ini") or p.name.startswith("._"):
                continue
            if p.name.startswith(".data-") and p.name.endswith(".tmp"):
                continue
            if p.is_dir():
                yield from walk(p)
            else:
                yield p.relative_to(root).as_posix()

    paths = []
    games = target(root, "games")
    if games.exists():
        for folder in sorted(games.iterdir()):
            if game and game != folder.name:
                continue
            regular(folder)
            if not folder.is_dir():
                continue
            data = folder / "data"
            regular(data)
            if data.is_dir():
                paths.extend(walk(data))
    check_names(paths)
    return {name: digest(root / name) for name in paths}


@contextlib.contextmanager
def temporary(path):
    path.parent.mkdir(parents=True, exist_ok=True)
    fd, filename = tempfile.mkstemp(dir=path.parent, prefix=".data-", suffix=".tmp")
    os.close(fd)
    tmp = Path(filename)
    try:
        yield tmp
    finally:
        tmp.unlink(missing_ok=True)


def save_index(store, hashes, name=INDEX):
    dest = target(store, name)
    content = (json.dumps(hashes, sort_keys=True, indent=2) + "\n").encode()
    with temporary(dest) as tmp:
        tmp.write_bytes(content)
        require(tmp.read_bytes() == content, "Index verification failed")
        os.replace(tmp, dest)


def read_index(content):
    result = json.loads(content)
    require(isinstance(result, dict) and all(isinstance(v, str) and
            re.fullmatch("[0-9a-f]{64}", v) for v in result.values()), "Invalid checksum index")
    check_names(result)
    return result


@contextlib.contextmanager
def writer(store):
    lock = store / ".data-lock"
    lock.mkdir()
    try:
        yield
    finally:
        lock.rmdir()


def install(source, dest, expected, old):
    with temporary(dest) as tmp:
        with tmp.open("wb") as out:
            shutil.copyfileobj(source, out, BLOCK)
            out.flush()
            os.fsync(out.fileno())
        require(digest(tmp) == expected, f"Checksum mismatch: {dest}")
        regular(dest)
        require((digest(dest) if dest.exists() else None) == old, f"Changed during copy: {dest}")
        os.replace(tmp, dest)


def transfer(hashes, current, dest, opener, dry=False, backup=None):
    check_names(sorted(set(hashes) | set(current)))
    changes = [n for n in hashes if hashes[n] != current.get(n)]
    for name in changes:
        path = target(dest, name)
        require(not path.is_dir(), f"Directory blocks file: {path}")
    for name in changes:
        if dry:
            print("Would copy", name)
            continue
        path = target(dest, name)
        old = current.get(name)
        if old and backup is not None:
            prev = target(backup, name)
            with path.open("rb") as src:
                install(src, prev, old, digest(prev) if prev.exists() else None)
        with opener(name) as src:
            install(src, path, hashes[name], old)
    print(f"{len(changes)} changed, {len(hashes)-len(changes)} identical")


def archive(store, hashes, output):
    require(hashes, "No data to archive")
    require(not output.exists() and not output.is_symlink(), f"Already exists: {output}")
    with temporary(output) as tmp:
        with zipfile.ZipFile(tmp, "w", zipfile.ZIP_DEFLATED, compresslevel=6) as z:
            z.writestr(INDEX, json.dumps(hashes, sort_keys=True))
            for name in hashes:
                z.write(store / name, name)
        with zipfile.ZipFile(tmp) as z:
            verify_zip(z)
        os.replace(tmp, output)
    print(f"Verified {len(hashes)} files in {output}")


def verify_zip(z):
    hashes = read_index(z.read(INDEX))
    require(hashes and sorted(z.namelist()) == sorted([INDEX, *hashes]), "Unexpected ZIP contents")
    for name, expected in hashes.items():
        h = hashlib.sha256()
        with z.open(name) as src:
            for chunk in iter(lambda: src.read(BLOCK), b""):
                h.update(chunk)
        require(h.hexdigest() == expected, f"Bad ZIP checksum: {name}")
    return hashes


def subset(hashes, game):
    if not game:
        return hashes
    return {n: h for n, h in hashes.items() if n.split("/")[1] == game}


def compare(expected, actual):
    for name in sorted(set(expected) | set(actual)):
        if expected.get(name) != actual.get(name):
            kind = "local only" if name not in expected else "missing" if name not in actual else "different"
            print(kind, name)
    require(expected == actual, "Data differs")
    print(f"Verified {len(expected)} files")


def recover(store):
    # A crash can leave a mixture of committed and uncommitted file replacements.
    # Only approve checksums that were present before or planned for this push.
    with writer(store):
        pending = target(store, PENDING)
        before = read_index(target(store, INDEX).read_bytes())
        planned = read_index(pending.read_bytes())
        actual = scan(store)
        for name in set(before) | set(actual):
            require(actual.get(name) in (before.get(name), planned.get(name)) and
                    (name not in before or name in actual), f"Unexpected change: {name}")
        save_index(store, actual)
        pending.unlink()
        print(f"Recovered {len(actual)} files. Re-run push to finish remaining changes.")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--store", type=Path, help="Override RETROGAMES_DATA")
    commands = parser.add_subparsers(dest="action", required=True)
    commands.add_parser("config", help="Remember a store for this checkout").add_argument("path", type=Path)
    commands.add_parser("recover", help="Reconcile a push interrupted between file replacements")
    for action in ("init", "pull", "push", "verify", "archive", "restore"):
        p = commands.add_parser(action)
        if action in ("archive", "restore"):
            p.add_argument("zip", type=Path)
        if action != "init":
            p.add_argument("--game", choices=sorted(d.name for d in (ROOT / "games").iterdir() if d.is_dir()))
        if action in ("pull", "push", "restore"):
            p.add_argument("--dry-run", action="store_true")
        if action == "pull":
            p.add_argument("--previous", action="store_true", help="Last replaced NAS files only")
    args = parser.parse_args()
    action = args.action
    if action == "restore":
        with zipfile.ZipFile(args.zip) as z:
            hashes = subset(verify_zip(z), args.game)
            require(hashes, "No matching game data")
            transfer(hashes, scan(ROOT, args.game), ROOT, z.open, args.dry_run)
        return
    location = args.store or os.getenv("RETROGAMES_DATA")
    if action == "config":
        location = args.path
    elif not location and CONFIG.is_file():
        location = CONFIG.read_text(encoding="utf-8").strip()
    require(location, "Set RETROGAMES_DATA to the mounted data directory or pass --store PATH")
    store = Path(location).expanduser().resolve(strict=True)
    require(store.is_dir() and ROOT != store and ROOT not in store.parents and store not in ROOT.parents,
            "The store must be a separate directory outside the checkout")
    if action == "config":
        with temporary(CONFIG) as temp:
            temp.write_text(str(store) + "\n", encoding="utf-8")
            os.replace(temp, CONFIG)
        print(f"Saved {store} for this checkout")
        return
    if action == "recover":
        recover(store)
        return
    index = target(store, INDEX)
    pending = target(store, PENDING)
    require(not pending.exists(), "Push incomplete. Check for an active writer before running recover.")
    if action == "init":
        with writer(store):
            require(not index.exists(), "Store already initialized")
            hashes = scan(store)
            save_index(store, hashes)
            print(f"Indexed {len(hashes)} files in {store}")
        return
    require(index.is_file(), f"Missing {index}. Check the mount or initialize a new store.")
    write = action == "push" and not args.dry_run
    with writer(store) if write else contextlib.nullcontext():
        if not write:
            require(not (store / ".data-lock").exists(), "Store busy")
        require(not pending.exists(), "Push incomplete. Run recover.")
        catalog = read_index(index.read_bytes())
        remote = subset(catalog, args.game)
        actual = scan(store, args.game)
        if actual != remote:
            print("Store checksum index differs from files on disk", file=sys.stderr)
            compare(remote, actual)
        if action == "archive":
            output = args.zip.resolve()
            require(store not in output.parents and (ROOT / "games") not in output.parents,
                    "Write archives outside the data trees")
            archive(store, remote, args.zip)
            return
        local = scan(ROOT, args.game)
        if action == "verify":
            compare(remote, local)
        elif action == "push":
            require(local, "No local data to push")
            previous = target(store, ".previous")
            changes = {n: h for n, h in local.items() if h != remote.get(n)}
            if write and changes:
                save_index(store, changes, PENDING)
            transfer(local, remote, store, lambda n: (ROOT/n).open("rb"), args.dry_run, previous)
            if write and changes:
                catalog.update(changes)
                save_index(store, catalog)
                pending.unlink()
        else:
            if args.previous:
                store = target(store, ".previous")
                remote = scan(store, args.game)
            require(remote, "No matching files to pull")
            transfer(remote, local, ROOT, lambda n: (store/n).open("rb"), args.dry_run)


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError, KeyError, zipfile.BadZipFile) as exc:
        sys.exit(f"data: {exc}")
