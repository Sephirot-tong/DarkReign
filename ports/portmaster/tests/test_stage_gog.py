from hashlib import sha256
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

from ports.portmaster import stage_gog


class StageGogTest(unittest.TestCase):
    def setUp(self):
        artifacts = Path(__file__).resolve().parents[3] / "artifacts" / "portmaster"
        artifacts.mkdir(parents=True, exist_ok=True)
        root = Path(self.enterContext(tempfile.TemporaryDirectory(dir=artifacts)))
        self.source = root / "install"
        self.target = root / "private" / "gamedata"
        self.source.mkdir()
        data = b"fixture only, not a real PE"
        self.put("DKREIGN.EXE", data)
        self.put("tactics.cfg", b"profile")
        self.put("Dark/PACKMAN.CFG", b"original")
        for n in range(2, 12):
            self.put(f"Music/Track{n:02}.ogg", b"fixture")
        self.put("unrelated.exe", b"not allowed")
        self.enterContext(patch.object(stage_gog, "GOG_HASH", sha256(data).hexdigest()))
        self.enterContext(patch.object(stage_gog, "REQUIRED",
                                       (*stage_gog.ROOT_FILES, "dark/packman.cfg")))

    def put(self, name, data):
        path = self.source / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(data)

    def test_stages_allowlist_with_canonical_launcher_names(self):
        self.assertEqual(stage_gog.stage(self.source, self.target), 13)
        self.assertEqual({p.name for p in self.target.iterdir()}, {"dark", "music", "dkreign.exe", "TACTICS.CFG"})
        self.assertTrue((self.source / "unrelated.exe").exists())

    def test_2015_text_table_and_upgrade_from_launcher_only_stage(self):
        self.put("Dark/local/MlstrnEx/main/MlstrnEx.cfg", b"base label only")
        self.put("Dark/local/MlstrnEx.bak", b"both labels")
        self.put("Dark/local/other.bak", b"unrelated")
        with patch.object(stage_gog, "REQUIRED", (*stage_gog.REQUIRED, stage_gog.EXPANSION_TEXT)):
            stage_gog.stage(self.source, self.target)
            table = self.target / "dark/local/MlstrnEx.cfg"
            self.assertEqual(table.read_bytes(), b"both labels")
            self.assertFalse(list(self.target.rglob("*.bak")))
            table.unlink()
            stage_gog.stage(self.source, self.target)
            self.assertEqual(table.read_bytes(), b"both labels")

    def test_prefers_installed_expansion_table(self):
        self.put("Dark/local/MlstrnEx/main/MlstrnEx.cfg", b"launcher")
        self.put("Dark/local/MlstrnEx.bak", b"backup")
        self.put("Dark/local/MlstrnEx.cfg", b"installed")
        stage_gog.stage(self.source, self.target)
        self.assertEqual((self.target / "dark/local/MlstrnEx.cfg").read_bytes(), b"installed")

    def test_rejects_linked_launcher_backup(self):
        self.put("Dark/local/MlstrnEx/main/MlstrnEx.cfg", b"launcher")
        (self.source / "Dark/local/MlstrnEx.bak").symlink_to(self.source / "unrelated.exe")
        with self.assertRaisesRegex(RuntimeError, "Linked Future of War asset refused"):
            stage_gog.stage(self.source, self.target)
        self.assertFalse(self.target.exists())

    def test_accepts_extended_soundtrack_without_track_11(self):
        (self.source / "Music/Track11.ogg").unlink()
        for n in range(12, 21):
            self.put(f"Music/Track{n:02}.ogg", b"fixture")
        self.assertEqual(stage_gog.stage(self.source, self.target), 21)

    def test_rejects_partial_extended_soundtrack(self):
        self.put("Music/Track12.ogg", b"fixture")
        with self.assertRaisesRegex(RuntimeError, "track13.ogg"):
            stage_gog.stage(self.source, self.target)

    def test_rejects_missing_or_empty_track_in_2015_layout(self):
        self.put("Music/Track07.ogg", b"")
        with self.assertRaisesRegex(RuntimeError, "track07.ogg"):
            stage_gog.stage(self.source, self.target)
        (self.source / "Music/Track07.ogg").unlink()
        with self.assertRaisesRegex(RuntimeError, "track07.ogg"):
            stage_gog.stage(self.source, self.target)

    def test_restages_legacy_output_without_copying_legacy_files(self):
        stage_gog.stage(self.source, self.target)
        for name in ("LAYOUT.CFG", "default.ldl", "language.ldl", "string.ldl", "string_e.ldl"):
            self.put(name, b"legacy")
            (self.target / name).write_bytes(b"legacy")
        self.assertEqual(stage_gog.stage(self.source, self.target), 13)
        self.assertEqual({p.name for p in self.target.iterdir()}, {"dark", "music", "dkreign.exe", "TACTICS.CFG"})

    def test_rejects_bad_pe_without_replacing_stage(self):
        stage_gog.stage(self.source, self.target)
        original = (self.target / "dkreign.exe").read_bytes()
        self.put("DKREIGN.EXE", b"wrong version")
        with self.assertRaisesRegex(RuntimeError, "Unsupported dkreign.exe"):
            stage_gog.stage(self.source, self.target)
        self.assertEqual((self.target / "dkreign.exe").read_bytes(), original)

    def test_accepts_signed_installer_hotfix_payload(self):
        data = b"hotfix fixture"
        self.put("DKREIGN.EXE", data)
        with patch.object(stage_gog, "GOG_HOTFIX_HASH", sha256(data).hexdigest()):
            self.assertEqual(stage_gog.stage(self.source, self.target), 13)
        self.assertEqual((self.target / "dkreign.exe").read_bytes(), data)

    def test_packed_executable_overrides_unpacked_private_stage(self):
        packed = self.source.parent / "packed.exe"
        packed.write_bytes((self.source / "DKREIGN.EXE").read_bytes())
        self.put("DKREIGN.EXE", b"unpacked")
        self.assertEqual(stage_gog.stage(self.source, self.target, packed_exe=packed), 13)
        self.assertEqual((self.target / "dkreign.exe").read_bytes(), packed.read_bytes())
        self.assertEqual((self.source / "DKREIGN.EXE").read_bytes(), b"unpacked")

    def test_rejects_nested_destination(self):
        with self.assertRaisesRegex(RuntimeError, "separate trees"):
            stage_gog.stage(self.source, self.source / "private")

    def test_copy_failure_preserves_existing_stage(self):
        stage_gog.stage(self.source, self.target)
        self.put("Dark/PACKMAN.CFG", b"updated")
        with patch.object(stage_gog.shutil, "copyfile", side_effect=OSError("test failure")):
            with self.assertRaisesRegex(OSError, "test failure"):
                stage_gog.stage(self.source, self.target)
        self.assertEqual((self.target / "dark" / "PACKMAN.CFG").read_bytes(), b"original")
