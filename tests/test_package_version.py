"""Exercise release gates and integrity using disposable checkouts and offline fixtures."""
from contextlib import redirect_stdout
import hashlib
import io
import json
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest
from unittest.mock import patch
from zipfile import ZipFile

from tools import pack_release as pack


def sha256(data):
    return hashlib.sha256(data).hexdigest()


class PackageVersionTests(unittest.TestCase):
    def setUp(self):
        self.work = Path(self.enter_temp())
        self.repo = self.work / "source"
        self.repo.mkdir()
        files = ["VERSION", ".gitignore", ".gitattributes", *pack.GUI_FILES,
                 *("patches/" + name for name in pack.PATCH_FILES),
                 *("release/" + name for name in (*pack.RELEASE_FILES, *pack.ELITE_PREPARE_SCRIPTS))]
        for name in files:
            dest = self.repo / name
            dest.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(pack.REPO / name, dest)
        self.git("init", "--quiet")
        self.git("add", ".")
        self.git("commit", "--quiet", "-m", "fixture")
        self.info = pack.build_info(self.repo)
        self.tag = self.info["tag"]
        self.folder = pack.archive_folder(self.info)
        self.out = self.work / "publication" / (self.folder + ".zip")

        self.inputs = self.work / "external build inputs"
        self.inputs.mkdir()
        self.binaries = [self.inputs / Path(p).name for p in
                         (pack.PROXY, pack.CONQUEST_PLUGIN, pack.ELITE_PLUGIN, pack.ELITE_PREPARE)]
        for path in self.binaries:
            path.write_bytes(f"fixture {path.name}".encode("ascii"))
        self.runtime = self.inputs / "embedded.zip"
        with ZipFile(self.runtime, "w") as archive:
            archive.writestr("runtime.dat", b"fixture runtime")
        upstream = b"runtime.dat\0" + hashlib.sha256(b"fixture runtime").digest()
        self.replace("REPO", self.repo)
        self.replace("GUI_RUNTIME_SHA256", sha256(self.runtime.read_bytes()))
        self.replace("GUI_RUNTIME_CONTENTS", sha256(upstream))
        self.replace("verify_proxy_pe")
        self.inspect_versions = self.replace("verify_binary_versions")

    def enter_temp(self):
        directory = tempfile.TemporaryDirectory(prefix="bf1-version-")
        self.addCleanup(directory.cleanup)
        return directory.name

    def replace(self, name, *value):
        swap = patch.object(pack, name, *value)
        self.addCleanup(swap.stop)
        return swap.start()

    def git(self, *args):
        result = subprocess.run(["git", "-c", "user.name=Package Fixture", "-c", "user.email=qa@example.invalid",
                                 "-c", "commit.gpgSign=false", "-c", "tag.gpgSign=false", *args], cwd=self.repo,
                                text=True, capture_output=True, check=True)
        return result.stdout.strip()

    def build(self, out=None, *, development=False, mods=None):
        out = out or self.out
        proxy, conquest, elite, helper = self.binaries
        with redirect_stdout(io.StringIO()):
            pack.build_zip(out, self.inputs / "objdump", proxy, conquest, elite, elite_mods=mods,
                           gui_runtime=self.runtime, elite_prepare=helper,
                           tag=None if development else self.tag, development=development)
        return out

    def test_requires_exact_tag_at_clean_head_and_real_checkout(self):
        with self.assertRaisesRegex(ValueError, "--tag"):
            pack.source_info(self.repo, None, require_tag=True)
        with self.assertRaisesRegex(ValueError, "exactly"):
            pack.source_info(self.repo, self.tag + "0", require_tag=True)
        with self.assertRaisesRegex(ValueError, "point at HEAD"):
            pack.source_info(self.repo, self.tag, require_tag=True)
        self.git("tag", "-a", self.tag, "-m", "annotated test tag")
        self.assertEqual(pack.source_info(self.repo, self.tag, require_tag=True), self.info)
        (self.repo / "another file").touch()
        with self.assertRaisesRegex(ValueError, "clean"):
            pack.source_info(self.repo, self.tag, require_tag=True)
        self.git("add", "another file")
        self.git("commit", "-qm", "new HEAD")
        with self.assertRaisesRegex(ValueError, "point at HEAD"):
            pack.source_info(self.repo, self.tag, require_tag=True)

        extracted = self.work / "extracted"
        extracted.mkdir()
        shutil.copyfile(self.repo / "VERSION", extracted / "VERSION")
        (extracted / "manifest.json").write_text(json.dumps(self.info), encoding="utf-8")
        with self.assertRaisesRegex(ValueError, "Git checkout"):
            pack.source_info(extracted, self.tag, require_tag=True)

    def test_release_checks_all_components_and_publishes_both_digests(self):
        self.git("tag", self.tag)
        # An ignored in-checkout destination may be used without dirtying the build.
        with patch.object(pack, "publish_file", side_effect=AssertionError("Expected a single directory rename")):
            out = self.build(self.repo / "out" / self.folder / self.out.name)
        self.assertFalse(self.git("status", "--porcelain"))
        self.inspect_versions.assert_called_once()
        paths, info = self.inspect_versions.call_args.args
        self.assertEqual({path.name for path in paths}, {path.name for path in self.binaries})
        self.assertEqual(info, self.info)
        self.assertEqual(out.with_name("SHA256SUMS.txt").read_bytes(),
                         (sha256(out.read_bytes()) + "  " + out.name + "\n").encode("ascii"))
        with ZipFile(out) as archive:
            manifest = json.loads(archive.read(self.folder + "/manifest.json"))
            self.assertEqual(manifest["git_commit"], self.git("rev-parse", "HEAD"))
            self.assertFalse(manifest["development"])
            self.assertEqual(manifest["config_schema"], pack.CONFIG_SCHEMA_VERSION)
            self.assertEqual(manifest["upstream_compatibility"], pack.UPSTREAM_COMPATIBILITY)
            self.assertEqual(manifest["patch_baseline"], "v3.5")
            self.assertEqual(manifest["patch_count"], 113)
            expected = {p.removeprefix(self.folder + "/"): sha256(archive.read(p)) for p in archive.namelist()
                        if p != self.folder + "/manifest.json"}
            self.assertEqual(manifest["files"], expected)
        self.assertEqual(pack.verify_archive(out), manifest)

    def test_names_worktree_output_and_existing_files_are_protected(self):
        self.git("tag", self.tag)
        with self.assertRaisesRegex(ValueError, "filename"):
            self.build(self.work / "latest.zip")
        with self.assertRaisesRegex(ValueError, "Git-ignored"):
            self.build(self.repo / self.folder / self.out.name)
        self.assertFalse((self.repo / self.folder).exists())
        self.out.parent.mkdir()
        for target in (self.out, self.out.with_name("SHA256SUMS.txt")):
            with self.subTest(target=target.name):
                target.write_bytes(b"keep my release")
                with self.assertRaises(FileExistsError):
                    self.build()
                self.assertEqual(list(self.out.parent.iterdir()), [target])
                self.assertEqual(target.read_bytes(), b"keep my release")
                target.unlink()
        self.assertFalse(self.git("status", "--porcelain"))

    def test_development_artifact_cannot_use_public_name_and_records_dirty_revision(self):
        (self.repo / "local-change").touch()
        with self.assertRaisesRegex(ValueError, "filename"):
            self.build(development=True)
        dev = self.work / "dev" / (self.folder + "-development.zip")
        self.build(dev, development=True)
        manifest = pack.verify_archive(dev)
        self.assertTrue(manifest["development"])
        self.assertTrue(manifest["dirty"])
        self.assertEqual(manifest["revision"], self.info["git_commit"][:12] + "-dirty")
        self.assertEqual(sorted(p.name for p in dev.parent.iterdir()), sorted([dev.name, "SHA256SUMS.txt"]))

    def test_build_failure_and_concurrent_publication_leave_no_partial_pair(self):
        self.git("tag", self.tag)
        self.inspect_versions.side_effect = ValueError("stale binary")
        with self.assertRaisesRegex(ValueError, "stale"):
            self.build()
        self.assertFalse(self.out.parent.exists())
        self.inspect_versions.side_effect = lambda paths, info: (self.repo / "concurrent change").touch()
        with self.assertRaisesRegex(ValueError, "clean"):
            self.build()
        self.assertFalse(self.out.parent.exists())

        # Another process wins the ZIP name after validation and before the second exclusive rename.
        self.out.parent.mkdir()
        self.out.write_bytes(b"winning artifact")
        ready = self.work / "ready"
        ready.mkdir()
        (ready / self.out.name).write_bytes(b"losing artifact")
        (ready / "SHA256SUMS.txt").write_bytes(b"losing checksum")
        with self.assertRaises(FileExistsError):
            pack.publish_pair(ready, self.out)
        self.assertEqual(self.out.read_bytes(), b"winning artifact")
        self.assertFalse(self.out.with_name("SHA256SUMS.txt").exists())

    def test_formal_package_checks_selected_mods_against_release(self):
        self.git("tag", self.tag)
        with self.assertRaisesRegex(ValueError, "both --conquest-plugin and --elite-plugin"):
            pack.build_zip(self.out, self.inputs / "objdump", self.binaries[0], tag=self.tag)
        for name in pack.MOD_TITLES:
            (self.inputs / name).write_bytes(b"fixture")
        with patch.object(pack, "verify_pair", side_effect=ValueError("old resource")) as verify:
            with self.assertRaisesRegex(ValueError, "old resource"):
                self.build(mods=self.inputs)
        self.assertEqual(verify.call_args.kwargs, {"expected_release": self.info["version"]})
        self.assertFalse(self.out.parent.exists())

    def test_verifier_detects_outer_tampering_and_inner_manifest_mismatches(self):
        self.git("tag", self.tag)
        self.build()
        sums = self.out.with_name("SHA256SUMS.txt")
        sums.write_text("0" * 64 + "  " + self.out.name + "\n", encoding="ascii")
        with self.assertRaisesRegex(ValueError, "complete ZIP"):
            pack.verify_archive(self.out)

        with ZipFile(self.out) as archive:
            original = {p: archive.read(p) for p in archive.namelist()}
        manifest_name = self.folder + "/manifest.json"
        runtime_path = "gui/runtime/runtime.dat"
        for defect, error in (("payload", "Payload SHA-256"), ("self hash", "exactly every"),
                              ("wrong revision", "revision"), ("changed runtime", "pinned Windows")):
            with self.subTest(defect=defect):
                entries = dict(original)
                manifest = json.loads(entries[manifest_name])
                if defect == "payload":
                    entries[self.folder + "/files/bf1bot_tweaks.ini"] += b"# changed"
                elif defect == "self hash":
                    manifest["files"]["manifest.json"] = "0" * 64
                elif defect == "wrong revision":
                    manifest["revision"] = "0" * 12
                else:
                    entries[self.folder + "/" + runtime_path] = b"different runtime"
                    manifest["files"][runtime_path] = sha256(b"different runtime")
                entries[manifest_name] = json.dumps(manifest).encode("utf-8")
                with ZipFile(self.out, "w") as archive:
                    for name, data in entries.items():
                        archive.writestr(name, data)
                sums.write_text(sha256(self.out.read_bytes()) + "  " + self.out.name + "\n", encoding="ascii")
                with self.assertRaisesRegex(ValueError, error):
                    pack.verify_archive(self.out)


class BinaryVersionTests(unittest.TestCase):
    @unittest.skipUnless(os.name == "nt", "Win32 version resources")
    def test_real_pe_requires_exact_prerelease_full_commit_and_numeric_version(self):
        csc = Path(os.environ["SystemRoot"]) / "Microsoft.NET/Framework64/v4.0.30319/csc.exe"
        if not csc.is_file():
            self.skipTest("The .NET Framework compiler is unavailable")
        commit = "abcdef012345" + "a" * 28
        revision = commit[:12]
        info = dict(version="1.2.3-beta.1", windows_version="1.2.3.0", git_commit=commit, revision=revision)
        with tempfile.TemporaryDirectory(prefix="pe version fixture ") as temp:
            fixture = Path(temp)
            dll = fixture / "example.dll"
            source = fixture / "example.cs"
            source.write_text(
                'using System.Reflection;\n[assembly: AssemblyFileVersion("1.2.3.0")]\n'
                '[assembly: AssemblyInformationalVersion("1.2.3-beta.1")]\n'
                f'[assembly: AssemblyDescription("git={commit} revision={revision}")]\nclass Fixture {{}}\n',
                encoding="ascii")
            subprocess.run([str(csc), "/nologo", "/target:library", "/platform:x64", "/out:" + str(dll),
                            str(source)], cwd=temp, check=True, capture_output=True)
            pack.verify_binary_versions([dll], info)
            for field, invalid, error in (("version", "1.2.3-beta.2", "ProductVersion"),
                                          ("git_commit", revision + "b" * 28, "Comments"),
                                          ("revision", revision + "-dirty", "Comments"),
                                          ("windows_version", "1.2.4.0", "FileVersion")):
                with self.subTest(field=field), self.assertRaisesRegex(ValueError, error):
                    pack.verify_binary_versions([dll], dict(info, **{field: invalid}))


if __name__ == "__main__":
    unittest.main()
