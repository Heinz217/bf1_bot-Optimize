"""Exercise the actual release ZIP against isolated fake game directories on Windows."""
import argparse
import json
import os
import re
import shutil
import struct
import subprocess
import time
from pathlib import Path
from tempfile import TemporaryDirectory
from urllib.request import urlopen
from zipfile import ZipFile
from pack_release import (CONQUEST_PLUGIN, ELITE_PLUGIN, ELITE_PREPARE, EQUIPMENT_CATALOG, EXTENSION_FILES,
                          GAME_LAUNCHER, GUI_RUNTIME_VERSION, LOCAL_UPDATE, MAX_PAYLOAD_SIZE, MOD_TITLES, ONLINE_UPDATE, PROXY,
                          VERDUN_MOD, verify_archive, verify_binary_versions, verify_pair, verify_verdun)

INSTALL = "一键安装.bat"
UNINSTALL = "一键卸载还原.bat"
FILES = "dinput8.dll", "bf1bot_patches.txt", "bf1bot_spot.ini", "bf1bot_tweaks.ini"
ORIGINAL = bytearray(7_498_780)
struct.pack_into("<H", ORIGINAL, 0, 0x5A4D)
struct.pack_into("<I", ORIGINAL, 0x3C, 0x80)
struct.pack_into("<IH", ORIGINAL, 0x80, 0x4550, 0x8664)
struct.pack_into("<HH", ORIGINAL, 0x96, 0x2000, 0x20B)
struct.pack_into("<I", ORIGINAL, 0xD0, 0x7100000)
ORIGINAL = bytes(ORIGINAL)
PS = Path(os.environ["SystemRoot"]) / "System32/WindowsPowerShell/v1.0/powershell.exe"


def run(args, cwd, code, message, *, temp=None):
    env = os.environ | {"PATH": str(Path(os.environ["SystemRoot"]) / "System32")}
    if temp is not None:
        env.update(TEMP=str(temp), TMP=str(temp))
    p = subprocess.run(args, cwd=cwd, env=env, stdin=subprocess.DEVNULL,
                       stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                       timeout=90 if temp is not None else 35, text=True, encoding="utf-8", errors="replace")
    assert p.returncode == code and message in p.stdout, p.stdout


def bat(package, name, code, message, *args, temp=None):
    run([os.environ["COMSPEC"], "/d", "/c", name, "-NonInteractive", *args],
        package, code, message, temp=temp)


def check_portable_gui(package, manifest, game_dir, extensions):
    system32 = Path(os.environ["SystemRoot"]) / "System32"
    env = os.environ | {"PATH": str(system32), "BF1BOT_LOG_DIR": str(package.parent / "gui-logs")}
    log = package.parent / "gui-start.txt"
    with log.open("wb") as output, subprocess.Popen(
        [os.environ["COMSPEC"], "/d", "/c", "launch_gui.bat --port 0 --no-browser"],
        cwd=package / "gui", env=env, stdin=subprocess.DEVNULL, stdout=output, stderr=subprocess.STDOUT,
    ) as proc:
        try:
            timeout = time.monotonic() + 25
            while time.monotonic() < timeout:
                recorded = log.read_bytes()
                ready = re.search(rb"http://127\.0\.0\.1:[0-9]+/", recorded)
                if ready:
                    url = ready.group().decode("ascii")
                    with urlopen(url + "api/schema", timeout=5) as response:
                        schema = json.load(response)
                        assert schema["baseline_rows"] == manifest["patch_count"]
                        assert schema["default_patch_count"] == manifest["default_patch_count"]
                        assert schema["release"] == manifest["tag"]
                        for key in ("config_schema", "patch_baseline", "upstream_compatibility"):
                            assert schema[key] == manifest[key], key
                        for key in ("version", "channel", "git_commit", "revision", "dirty", "windows_version"):
                            assert schema["build"][key] == manifest[key], key
                        available = {entry["id"]: entry["patch_count"] for entry in schema["weapon_extensions"]
                                     if entry["status"] == "available"}
                        assert available == {ext["id"]: len(ext["patches"]) for ext in extensions}, available
                    with urlopen(url + "api/equipment", timeout=5) as response:
                        catalog = json.load(response)
                        assert catalog == json.loads((package / EQUIPMENT_CATALOG).read_bytes())
                        assert set(catalog["classes"]) == {"assault", "medic", "support", "scout"}
                    with urlopen(url + "api/state", timeout=5) as response:
                        state = json.load(response)
                        assert state["config_dir"] == "files" and state["config_source"] == "game", state
                        assert Path(state["game_dir"]) == game_dir and state["load_error"] is None, state
                        selected = {key for key, value in state["config"]["weapon_extensions"].items() if value}
                        assert selected == {ext["id"] for ext in extensions if ext["default"]}, selected
                    with urlopen(url + "api/app-logs?event=server_start", timeout=5) as response:
                        events = json.load(response)["events"]
                    assert any(row.get("python_version") == GUI_RUNTIME_VERSION for row in events), events
                    return
                if proc.poll() is not None:
                    break
                time.sleep(0.1)
            raise AssertionError(log.read_text("utf-8", errors="replace"))
        finally:
            if proc.poll() is None:
                subprocess.run([str(system32 / "taskkill.exe"), "/PID", str(proc.pid), "/T", "/F"],
                               stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, check=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("zip_path", type=Path)
    args = parser.parse_args()
    zip_path = args.zip_path.resolve()
    manifest = verify_archive(zip_path)
    names = set(manifest["files"]) | {"manifest.json"}
    package = zip_path.stem
    with ZipFile(zip_path) as z, TemporaryDirectory(prefix="bf1bot-pack-") as workspace:
        root = Path(workspace)
        archive_entries = set(z.namelist())
        runtime_entries = {name for name in archive_entries if name.startswith(f"{package}/gui/runtime/")}
        elite_mod_entries = {f"{package}/Frosty/Mods/{name}" for name in MOD_TITLES}
        mod_entries = elite_mod_entries | {f"{package}/{VERDUN_MOD}"}
        for member in z.infolist():
            if member.filename in runtime_entries:
                continue
            data = z.read(member)
            is_mod = member.filename in mod_entries
            if not is_mod:
                assert member.file_size <= MAX_PAYLOAD_SIZE, member.filename
            if member.filename == f"{package}/gui/engine.py":
                # These are standard toolchain discovery paths shipped in the configurator.
                data = re.sub(rb"C:\\msys64\\(?:ucrt64|mingw64|clang64)\\bin", b"<compiler>", data)
            leak_pattern = (
                r"(?i)[a-z]:[\\/](?:users|documents and settings|steamlibrary|msys64)[\\/]"
                if is_mod else
                r"(?i)([a-z]:[\\/](?:users|documents and settings|steamlibrary|msys64)[\\/]|[\w.+-]+@[\w-]+(?:\.[\w-]+)+)"
            )
            for encoding in ("utf-8", "utf-16-le", "utf-16-be"):
                text = data.decode(encoding, errors="ignore")
                assert not re.search(leak_pattern, text), member.filename
        z.extractall(root)
        unpacked = root / package
        binaries = [unpacked / name for name in (PROXY, CONQUEST_PLUGIN, ELITE_PLUGIN, ELITE_PREPARE) if name in names]
        verify_binary_versions(binaries, manifest)
        if ELITE_PREPARE in names:
            run([str(unpacked / ELITE_PREPARE), "--help"], unpacked, 0, "--output")
        if elite_mod_entries <= archive_entries:
            expected = None if manifest["development"] else manifest["version"]
            verify_pair(unpacked / "Frosty/Mods", expected_release=expected)
        if VERDUN_MOD in names:
            verify_verdun(unpacked / VERDUN_MOD)
        assert not (unpacked / "gui/.gui_state.json").exists()
        src = {name: (unpacked / "files" / name).read_bytes() for name in FILES}
        extensions = [json.loads((unpacked / "files" / name).read_bytes()) for name in EXTENSION_FILES]

        def patch_rows(data):
            return [tuple(field.strip().upper() for field in line.split(b"|", 3)[:3])
                    for line in data.splitlines() if line.lstrip().lower().startswith(b"0x")]

        baseline = patch_rows(src["bf1bot_patches.txt"])
        defaults = baseline + [tuple(p[key].encode("ascii").upper() for key in ("rva", "expect", "bytes"))
                               for ext in extensions if ext["default"] for p in ext["patches"]]
        assert len(baseline) == manifest["patch_count"] and len(defaults) == manifest["default_patch_count"]

        def game(name):
            path = root / name
            path.mkdir()
            (path / "BF1OFFLINE.exe").touch()
            return path

        def install(path, code=0, message="安装成功"):
            run([str(PS), "-NoProfile", "-ExecutionPolicy", "Bypass", "-File",
                 str(unpacked / "scripts/install.ps1"), "-NonInteractive", "-GameDir", str(path)],
                unpacked, code, message)

        def check_installed(path, overrides=None):
            assert (path / "bf1bot.dll").read_bytes() == ORIGINAL
            expected = src | (overrides or {})
            actual_patches = (path / "bf1bot_patches.txt").read_bytes()
            if not overrides or "bf1bot_patches.txt" not in overrides:
                assert actual_patches.startswith(expected.pop("bf1bot_patches.txt"))
                assert patch_rows(actual_patches) == defaults
            for name, data in expected.items():
                assert (path / name).read_bytes() == data, name
            marker = dict(line.split("=", 1) for line in (path / "bf1bot_patch_version.txt").read_text("utf-8-sig").splitlines())
            assert marker["version_scheme"] == "semver" and marker["version"] == manifest["version"], marker
            assert int(marker["patches"]) == len(patch_rows(actual_patches)), marker

        def check_upgrade(path):
            (path / "bf1bot.dll").write_bytes(ORIGINAL)
            old = {"dinput8.dll": b"previous proxy", "bf1bot_patches.txt": src["bf1bot_patches.txt"] + b"\n# custom selection\n",
                   "bf1bot_spot.ini": b"[bf1bot]\r\nenable_auto_spot=0\r\n",
                   "bf1bot_tweaks.ini": b"[vehicles]\r\nenable_passenger_approach=0\r\n"}
            for name, data in old.items():
                (path / name).write_bytes(data)
            install(path)
            check_installed(path, {name: old[name] for name in FILES if name != "dinput8.dll"})
            backup, = path.glob("bf1bot_patch_backup_*")
            assert {f.name: f.read_bytes() for f in backup.iterdir()} == old

        fresh = game("clean")
        (fresh / "dinput8.dll").write_bytes(ORIGINAL)
        install(fresh)
        check_installed(fresh)
        state = json.loads((unpacked / "gui/.gui_state.json").read_text("utf-8-sig"))
        assert Path(state["game_dir"]) == fresh and state["config_source"] == "game"
        check_portable_gui(unpacked, manifest, fresh, extensions)
        print("PASS 随包运行时读取游戏配置、装备目录及已安装的扩展规则")
        (fresh / "bf1bot_tweaks.ini").write_text("[elite_kits]\nplayer_enabled=1\n", encoding="utf-8")
        run([os.environ["COMSPEC"], "/d", "/c", GAME_LAUNCHER], unpacked, 1, "BF1Bot-Elite-Player")
        (fresh / "bf1bot_tweaks.ini").write_bytes(src["bf1bot_tweaks.ini"])
        print("PASS 1/8 首次全新安装")

        check_upgrade(game("upgrade"))
        print("PASS 2/8 升级备份并保留自定义补丁表与两份 INI")

        wrong = game("proxy-in-bf1bot")
        (wrong / "bf1bot.dll").write_bytes(src["dinput8.dll"])
        (wrong / "dinput8.dll").write_bytes(ORIGINAL)
        install(wrong, message="自修复")
        check_installed(wrong)
        backup, = wrong.glob("bf1bot_patch_backup_*")
        assert (backup / "bf1bot.dll.invalid_replaced").read_bytes() == src["dinput8.dll"]
        print("PASS 3/8 套娃错放自修复")

        missing = game("missing-original")
        (missing / "dinput8.dll").write_bytes(src["dinput8.dll"])
        install(missing, 1, "未在目录中检测到原版")
        assert {f.name for f in missing.iterdir()} == {"BF1OFFLINE.exe", "dinput8.dll"}
        assert (missing / "dinput8.dll").read_bytes() == src["dinput8.dll"]
        print("PASS 4/8 缺少原版安全拦截")

        z.extractall(fresh)
        (fresh / "bf1bot_patch.log").touch()
        bat(fresh / package, UNINSTALL, 0, "还原成功", "-GameDir", "..")
        assert (fresh / "dinput8.dll").read_bytes() == ORIGINAL
        assert not any((fresh / n).exists() for n in ("bf1bot.dll", *FILES[1:], "bf1bot_patch.log", "bf1bot_patch_version.txt"))
        print("PASS 5/8 一键卸载还原")

        special = game("战地 中文 (空格)")
        (special / "dinput8.dll").write_bytes(ORIGINAL)
        z.extractall(special)
        bat(special / package, INSTALL, 0, "安装成功", "-GameDir", "..")
        check_installed(special)
        print("PASS 6/8 BAT 路径含中文、空格、括号")

        preview = root / "preview"
        preview.mkdir()
        for name in (INSTALL, UNINSTALL):
            (preview / name).write_bytes(z.read(f"{package}/{name}"))
            bat(preview, name, 1, "解压到文件夹")
        print("PASS 7/8 BAT 未解压拦截")

        check_upgrade(game("[测试]"))
        print("PASS 8/8 方括号路径备份安装")

        scratch = root / "updater temp"
        scratch.mkdir()
        bat(unpacked, ONLINE_UPDATE, 1, "-ForceMirror", "-CheckOnly", "-ForceMirror", "-NoMirror", temp=scratch)
        local_args = ("-ZipPath", str(zip_path), "-GameDir", str(special))
        if manifest["development"]:
            bat(unpacked, LOCAL_UPDATE, 1, "官方发行附件", *local_args, "-DryRun", temp=scratch)
        else:
            bat(unpacked, LOCAL_UPDATE, 1, "未高于当前版本", *local_args, "-DryRun", temp=scratch)
            # Run the real updater as an older client against the unmodified candidate and checksum.
            previous = "0.0.0-alpha.1"
            if manifest["version"].split("+", 1)[0] != previous:
                previous_package = root / "previous client"
                for name in (LOCAL_UPDATE, "scripts/update_local.ps1", "scripts/update_release.py", "gui/release_version.py"):
                    target = previous_package / name
                    target.parent.mkdir(parents=True, exist_ok=True)
                    shutil.copyfile(unpacked / name, target)
                shutil.copytree(unpacked / "gui/runtime", previous_package / "gui/runtime")
                (previous_package / "VERSION").write_text(previous + "\n", encoding="ascii")
                updated = game("本地更新 (旧版)")
                (updated / "dinput8.dll").write_bytes(ORIGINAL)
                marker = updated / "bf1bot_patch_version.txt"
                legacy_marker = b"version=3.6.14\npatches=113\n"
                marker.write_bytes(legacy_marker)
                local_args = ("-ZipPath", str(zip_path), "-GameDir", str(updated))
                bat(previous_package, LOCAL_UPDATE, 0, manifest["tag"], *local_args, "-DryRun", temp=scratch)
                assert marker.read_bytes() == legacy_marker and (updated / "dinput8.dll").read_bytes() == ORIGINAL
                assert not (updated / "bf1bot.dll").exists()
                bat(previous_package, LOCAL_UPDATE, 0, "安装成功", *local_args, temp=scratch)
                check_installed(updated)
                staged, = [path for path in previous_package.parent.iterdir()
                           if path.is_dir() and path.name.startswith(package + "-")]
                state_file = staged / "gui/.gui_state.json"
                state = json.loads(state_file.read_bytes().decode("utf-8-sig"))
                assert Path(state["game_dir"]) == updated and state["config_source"] == "game", state
                assert not any(scratch.rglob("gui/.gui_state.json")), "新包不应再解压到临时目录"
        print("PASS 双击更新入口、版本选择与隔离的本地包校验")
        print(f"ZIP 已核对 {len(names)} 个发布文件。")


if __name__ == "__main__":
    main()
