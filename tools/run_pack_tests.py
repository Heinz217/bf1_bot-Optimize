"""Exercise the actual release ZIP against isolated fake game directories on Windows."""
import argparse
import hashlib
import json
import os
import re
import struct
import subprocess
import time
from pathlib import Path
from tempfile import TemporaryDirectory
from urllib.request import urlopen
from zipfile import ZipFile
from pack_release import (CONQUEST_PLUGIN, ELITE_PLUGIN, ELITE_PREPARE, ELITE_PREPARE_SCRIPTS,
                          GAME_LAUNCHER, GUI_LAUNCHER, GUI_FILES, GUI_RUNTIME_CONTENTS, PREVIEW_NAME, verify_pair)

INSTALL = "一键安装.bat"
UNINSTALL = "一键卸载还原.bat"
ELITE_MODS = ("Frosty/Mods/BF1-Bot-Elite-Deploy.fbmod", "Frosty/Mods/BF1-Player-Elite-Menu.fbmod")
FILES = "dinput8.dll", "bf1bot_patches.txt", "bf1bot_spot.ini", "bf1bot_tweaks.ini"
ORIGINAL = bytearray(7_498_780)
struct.pack_into("<H", ORIGINAL, 0, 0x5A4D)
struct.pack_into("<I", ORIGINAL, 0x3C, 0x80)
struct.pack_into("<IH", ORIGINAL, 0x80, 0x4550, 0x8664)
struct.pack_into("<HH", ORIGINAL, 0x96, 0x2000, 0x20B)
struct.pack_into("<I", ORIGINAL, 0xD0, 0x7100000)
ORIGINAL = bytes(ORIGINAL)
PS = Path(os.environ["SystemRoot"]) / "System32/WindowsPowerShell/v1.0/powershell.exe"


def run(args, cwd, code, message):
    env = os.environ.copy()
    env["PATH"] = str(Path(os.environ["SystemRoot"]) / "System32")
    env["PSModulePath"] = str(PS.parent / "Modules")
    p = subprocess.run(args, cwd=cwd, env=env, stdin=subprocess.DEVNULL,
                       stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                       timeout=35, text=True, encoding="utf-8", errors="replace")
    assert p.returncode == code and message in p.stdout, p.stdout


def bat(package, name, code, message, in_game=False):
    game_arg = " -GameDir .." if in_game else ""
    run([os.environ["COMSPEC"], "/d", "/c", f"{name} -NonInteractive{game_arg}"],
        package, code, message)


def check_portable_gui(package):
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
                        assert schema["baseline_rows"] == 113 and schema["release"] == package.name.removeprefix("BF1BOT-AI-Patch-")
                    with urlopen(url + "api/app-logs?event=server_start", timeout=5) as response:
                        events = json.load(response)["events"]
                    assert any(row.get("python_version") == "3.14.10" for row in events), events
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
    names = {INSTALL, UNINSTALL, GAME_LAUNCHER, GUI_LAUNCHER, "安装与回退说明.txt", "scripts/install.ps1",
             "scripts/uninstall.ps1", "files/all.json", *GUI_FILES, *("files/" + x for x in FILES)}

    with ZipFile(args.zip_path) as z, TemporaryDirectory(prefix="bf1bot-pack-") as workspace:
        root = Path(workspace)
        package = z.namelist()[0].split("/")[0]
        archive_entries = set(z.namelist())
        runtime_prefix = f"{package}/gui/runtime/"
        runtime_entries = sorted(name for name in archive_entries if name.startswith(runtime_prefix))
        contents = hashlib.sha256()
        for name in runtime_entries:
            leaf = name.removeprefix(runtime_prefix)
            contents.update(leaf.encode("ascii") + b"\0" + hashlib.sha256(z.read(name)).digest())
            names.add(f"gui/runtime/{leaf}")
        assert contents.hexdigest() == GUI_RUNTIME_CONTENTS, "Embedded runtime differs from the official Windows x64 distribution"
        for plugin in (CONQUEST_PLUGIN, ELITE_PLUGIN):
            if f"{package}/{plugin}" in archive_entries:
                names.add(plugin)
        if ELITE_PLUGIN in names:
            names.update((ELITE_PREPARE, *ELITE_PREPARE_SCRIPTS))
        elite_mod_entries = {f"{package}/{mod}" for mod in ELITE_MODS}
        if elite_mod_entries <= archive_entries:
            names.update(ELITE_MODS)
        assert PREVIEW_NAME.fullmatch(package), package
        if PREVIEW_NAME.fullmatch(args.zip_path.stem):
            assert package == args.zip_path.stem, (package, args.zip_path.stem)
        assert sorted(z.namelist()) == sorted(f"{package}/{n}" for n in names)
        assert z.testzip() is None
        for member in z.infolist():
            if member.filename in runtime_entries:
                continue
            data = z.read(member)
            is_elite_mod = member.filename in elite_mod_entries
            if not is_elite_mod:
                assert member.file_size < 500_000, member.filename
            if member.filename == f"{package}/gui/engine.py":
                # These are standard toolchain discovery paths shipped in the configurator.
                data = re.sub(rb"C:\\msys64\\(?:ucrt64|mingw64|clang64)\\bin", b"<compiler>", data)
            leak_pattern = (
                r"(?i)[a-z]:[\\/](?:users|documents and settings|steamlibrary|msys64)[\\/]"
                if is_elite_mod else
                r"(?i)([a-z]:[\\/](?:users|documents and settings|steamlibrary|msys64)[\\/]|[\w.+-]+@[\w-]+(?:\.[\w-]+)+)"
            )
            for encoding in ("utf-8", "utf-16-le", "utf-16-be"):
                text = data.decode(encoding, errors="ignore")
                assert not re.search(leak_pattern, text), member.filename
        z.extractall(root)
        unpacked = root / package
        if ELITE_PREPARE in names:
            run([str(unpacked / ELITE_PREPARE), "--help"], unpacked, 0, "--output")
        if elite_mod_entries <= archive_entries:
            verify_pair(unpacked / "Frosty/Mods")
        check_portable_gui(unpacked)
        print("PASS 无系统 Python 的双击启动入口与配置台首页接口")
        src = {name: (unpacked / "files" / name).read_bytes() for name in FILES}
        assert sum(line.startswith(b"0x") for line in src["bf1bot_patches.txt"].splitlines()) == 113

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
            for name, data in (src | (overrides or {})).items():
                assert (path / name).read_bytes() == data, name

        def check_upgrade(path):
            (path / "bf1bot.dll").write_bytes(ORIGINAL)
            old = {"dinput8.dll": b"previous proxy", "bf1bot_patches.txt": b"previous patch table",
                   "bf1bot_spot.ini": b"[bf1bot]\r\nenable_auto_spot=0\r\n",
                   "bf1bot_tweaks.ini": b"[vehicles]\r\nenable_passenger_approach=0\r\n"}
            for name, data in old.items():
                (path / name).write_bytes(data)
            install(path)
            check_installed(path, {name: old[name] for name in FILES if name.endswith(".ini")})
            backup, = path.glob("bf1bot_patch_backup_*")
            assert {f.name: f.read_bytes() for f in backup.iterdir()} == old

        fresh = game("clean")
        (fresh / "dinput8.dll").write_bytes(ORIGINAL)
        install(fresh)
        check_installed(fresh)
        state = json.loads((unpacked / "gui/.gui_state.json").read_text("utf-8-sig"))
        assert Path(state["game_dir"]) == fresh and state["config_source"] == "game"
        (fresh / "bf1bot_tweaks.ini").write_text("[elite_kits]\nplayer_enabled=1\n", encoding="utf-8")
        run([os.environ["COMSPEC"], "/d", "/c", GAME_LAUNCHER], unpacked, 1, "BF1Bot-Elite-Player")
        (fresh / "bf1bot_tweaks.ini").write_bytes(src["bf1bot_tweaks.ini"])
        print("PASS 1/8 首次全新安装")

        check_upgrade(game("upgrade"))
        print("PASS 2/8 升级备份并保留两份 INI")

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
        bat(fresh / package, UNINSTALL, 0, "还原成功", in_game=True)
        assert (fresh / "dinput8.dll").read_bytes() == ORIGINAL
        assert not any((fresh / n).exists() for n in ("bf1bot.dll", *FILES[1:], "bf1bot_patch.log"))
        print("PASS 5/8 一键卸载还原")

        special = game("战地 中文 (空格)")
        (special / "dinput8.dll").write_bytes(ORIGINAL)
        z.extractall(special)
        bat(special / package, INSTALL, 0, "安装成功", in_game=True)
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
        print(f"ZIP 已核对 {len(names)} 个发布文件。")


if __name__ == "__main__":
    main()
