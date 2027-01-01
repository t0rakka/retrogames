"""Integration checks with disposable client and share directories."""
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import unittest
import zipfile


class StorageTests(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        base = Path(temp.name)
        self.client = base / "working tree"
        self.store = base / "mounted share"
        self.store.mkdir()
        self.archive = base / "delivery.zip"
        self.tool = self.client / "tools/data.py"
        self.tool.parent.mkdir(parents=True)
        shutil.copyfile(Path(__file__).with_name("data.py"), self.tool)
        self.name = "games/sample/data/room A/sprite.dat"
        self.file = self.client / self.name
        self.file.parent.mkdir(parents=True)
        self.file.write_bytes(b"first")
        self.remote = self.store / self.name
        self.cli("config", self.store)
        self.cli("init")
        self.cli("push")

    def cli(self, *args, fail=False):
        env = os.environ.copy()
        env.pop("RETROGAMES_DATA", None)
        result = subprocess.run([sys.executable, self.tool, *args], env=env,
                                capture_output=True, text=True)
        self.assertEqual(result.returncode == 0, not fail, result.stdout + result.stderr)

    def test_round_trip(self):
        self.file.write_bytes(b"second")
        self.cli("verify", fail=True)
        self.cli("push", "--dry-run")
        self.assertEqual(self.remote.read_bytes(), b"first")
        self.cli("push", "--game", "sample")
        self.cli("push")
        self.cli("pull", "--previous")
        self.assertEqual(self.file.read_bytes(), b"first")
        self.cli("pull")
        self.assertEqual(self.file.read_bytes(), b"second")
        self.file.unlink()
        self.cli("pull")
        self.cli("verify")
        extra = self.file.with_name("local")
        extra.write_bytes(b"keep")
        self.cli("pull")
        self.assertEqual(extra.read_bytes(), b"keep")

    def test_archive_without_share(self):
        self.cli("archive", self.archive)
        self.cli("archive", self.archive, fail=True)
        self.store.rename(self.store.with_name("offline"))
        self.file.unlink()
        self.cli("restore", self.archive)
        self.assertEqual(self.file.read_bytes(), b"first")

    def test_corruption(self):
        self.remote.write_bytes(b"damaged")
        self.cli("pull", fail=True)
        self.cli("archive", self.archive, fail=True)
        self.assertEqual(self.file.read_bytes(), b"first")

    def test_zip_preflight(self):
        for name in ("games/sample/data/../../README.md", "games/sample/data/C:bad",
                     "games/sample/data/other", "games/sample/data/CON"):
            with zipfile.ZipFile(self.archive, "w") as z:
                hashes = {self.name: hashlib.sha256(b"replacement").hexdigest(),
                          name: hashlib.sha256(b"changed" if name.endswith("other") else b"bad").hexdigest()}
                z.writestr("SHA256.json", json.dumps(hashes))
                z.writestr(self.name, b"replacement")
                z.writestr(name, b"bad")
            self.cli("restore", self.archive, fail=True)
            self.assertEqual(self.file.read_bytes(), b"first")

    def test_interrupted_push(self):
        pending = self.store / ".pending.json"
        pending.write_text(json.dumps({self.name: hashlib.sha256(b"second").hexdigest()}))
        self.remote.write_bytes(b"unexpected")
        self.cli("recover", fail=True)
        self.remote.write_bytes(b"second")
        self.cli("pull", fail=True)
        self.cli("recover")
        self.cli("pull")
        self.assertEqual(self.file.read_bytes(), b"second")

    def test_busy_and_aliases(self):
        lock = self.store / ".data-lock"
        lock.mkdir()
        self.cli("push", fail=True)
        self.cli("pull", fail=True)
        lock.rmdir()
        self.cli("--store", self.client, "push", fail=True)
        self.cli("--store", self.client / "missing", "push", fail=True)
        self.assertFalse((self.client / "missing").exists())


if __name__ == "__main__":
    unittest.main()
