import importlib.util
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch
from zipfile import ZipFile


path = Path(__file__).resolve().parents[1] / "Update" / "harmonic_thread_update.py"
spec = importlib.util.spec_from_file_location("harmonic_thread_update", path)
updater = importlib.util.module_from_spec(spec)
spec.loader.exec_module(updater)


class UpdateTests(unittest.TestCase):
    def setUp(self):
        temporary = tempfile.TemporaryDirectory()
        self.addCleanup(temporary.cleanup)
        self.root = Path(temporary.name).resolve()

    def test_extracts_only_the_selected_plugin(self):
        with ZipFile(self.root / "download.zip", "w") as archive:
            archive.writestr("Plug-ins/Harmonic Thread.vst3/Contents/engine", b"new")
            archive.writestr("Plug-ins/Harmonic Thread.clap", b"other")
            archive.writestr("NKS/User preset", b"unmanaged")
        stage = self.root / "stage"
        stage.mkdir()
        updater.unpack(self.root / "download.zip", stage, {"Harmonic Thread.vst3"})
        self.assertEqual((stage / "Harmonic Thread.vst3/Contents/engine").read_bytes(), b"new")
        self.assertEqual([item.name for item in stage.iterdir()], ["Harmonic Thread.vst3"])

    def test_rejects_traversal_and_case_alias(self):
        for entries in [
            ("Contents/../../outside",),
            ("Contents/A", "Contents/a"),
            ("Contents/f:stream",),
        ]:
            with self.subTest(entries=entries):
                with ZipFile(self.root / "download.zip", "w") as archive:
                    for entry in entries:
                        archive.writestr("Plug-ins/Harmonic Thread.vst3/" + entry, b"file")
                with self.assertRaises(ValueError):
                    updater.unpack(self.root / "download.zip", self.root, {"Harmonic Thread.vst3"})

    def test_failed_second_replacement_restores_both_formats(self):
        targets = []
        stage = self.root / "stage"
        stage.mkdir()
        for name in ("Harmonic Thread.dll", "Harmonic Thread.clap"):
            target = self.root / name
            target.write_bytes(b"old")
            (stage / name).write_bytes(b"new")
            targets.append(target)
        rename = Path.rename

        def fail_second_new(source, destination):
            if source.name == "incoming" and destination == targets[1]:
                raise PermissionError("fixture lock")
            return rename(source, destination)

        with patch.object(Path, "rename", fail_second_new):
            with self.assertRaises(PermissionError):
                updater.replace_plugins(stage, targets)
        self.assertEqual([path.read_bytes() for path in targets], [b"old", b"old"])
        self.assertEqual(sorted(self.root.iterdir()), sorted([stage, *targets]))

    def test_success_retains_original_and_leaves_other_files_alone(self):
        stage = self.root / "stage"
        stage.mkdir()
        target = self.root / "Harmonic Thread.dll"
        target.write_bytes(b"old")
        (stage / target.name).write_bytes(b"new")
        other = self.root / "Other.dll"
        other.write_bytes(b"other")
        with patch("builtins.print"):
            updater.replace_plugins(stage, [target])
        self.assertEqual(target.read_bytes(), b"new")
        self.assertEqual(other.read_bytes(), b"other")
        backup = next(self.root.glob(".harmonic-thread-*/previous.zip"))
        with ZipFile(backup) as archive:
            self.assertEqual(archive.read(target.name), b"old")
        self.assertEqual(list(self.root.glob(".harmonic-thread-*/previous")), [])

    def test_desktop_release(self):
        release = {"tag_name": "v0.7.2", "assets": [{"name": updater.MANIFEST}]}
        self.assertEqual(updater.desktop_release([{"tag_name": "schwung-v3.0.0"}, release,
            dict(release, tag_name="v2.0.0", prerelease=True), dict(release, tag_name="v4.0.0", draft=True)]), "v0.7.2")

    def test_wrong_destination_and_unexpected_files(self):
        other = self.root / "Other.dll"
        other.write_bytes(b"old")
        with self.assertRaises(ValueError):
            updater.replace_plugins(self.root, [other])
        new = self.root / "new"
        new.mkdir()
        pending = self.root / "pending"
        pending.mkdir()
        (pending / "unknown").write_text("keep")
        with self.assertRaises(ValueError):
            updater.clear_copy(pending, new)
        self.assertEqual((pending / "unknown").read_text(), "keep")

    def test_link_is_refused(self):
        link = self.root / "link"
        try:
            link.symlink_to(self.root, target_is_directory=True)
        except OSError:
            self.skipTest("Link creation unavailable")
        with self.assertRaises(ValueError):
            updater.plain_path(link / "Harmonic Thread.dll")

    def test_rejects_missing_signature_and_stale_release(self):
        with self.assertRaises(ValueError):
            updater.verify_signature(self.root / "manifest", self.root / "signature")
        for tag in ["v0.2.1", "v1.0.0-beta", "v1.0.0/../../"]:
            with self.subTest(tag=tag), self.assertRaises(ValueError):
                updater.version(tag)


if __name__ == "__main__":
    unittest.main()
