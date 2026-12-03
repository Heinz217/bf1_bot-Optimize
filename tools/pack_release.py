"""Build the BF1BOT public preview for Windows x64."""
import argparse
import hashlib
import io
import re
import subprocess
import sys
from pathlib import Path
from urllib.request import urlopen
from zipfile import ZIP_DEFLATED, ZipFile

if __package__:
    from .elite_deploy.verify_package import MOD_TITLES, verify_pair
else:
    from elite_deploy.verify_package import MOD_TITLES, verify_pair

REPO = Path(__file__).resolve().parent.parent
ROOT_FOLDER = "BF1BOT-AI-Patch-" + (REPO / "gui/VERSION").read_text("ascii").strip()
PREVIEW_NAME = re.compile(r"BF1BOT-AI-Patch-v[0-9]+\.[0-9]+-r[1-9][0-9]*-preview[1-9][0-9]*")
DEFAULT_OUT = Path.home() / "Desktop" / f"{ROOT_FOLDER}.zip"
DEFAULT_OBJDUMP = Path(r"C:\msys64\ucrt64\bin\objdump.exe")
GUI_FILES = (
    "gui/engine.py", "gui/server.py", "gui/logging_sys.py", "gui/frosty_layout.py", "gui/baseline_v35.json", "gui/VERSION",
    "gui/launch_gui.bat", "gui/launch_gui.ps1", "gui/static/index.html", "gui/static/app.js",
    "gui/static/styles.css", "gui/presets/v34_default.json", "gui/presets/no_mortar_infantry.json",
    "gui/presets/vanilla_conservative.json", "gui/presets/intense_battlefield.json", "tools/verify_runtime_log.py",
)
CONQUEST_PLUGIN = "Frosty/Plugins/BF1ConquestScore.dll"
ELITE_PLUGIN = "Frosty/Plugins/BF1EliteDeploy.dll"
ELITE_PREPARE = "Frosty/Tools/BF1ElitePrepare.exe"
ELITE_PREPARE_SCRIPTS = ("准备精英兵资源.bat", "scripts/prepare_elite.ps1")
GAME_LAUNCHER = "启动离线游戏.bat"
GUI_LAUNCHER = "参数控制台.bat"
GUI_RUNTIME_URL = "https://www.python.org/ftp/python/3.14.10/python-3.14.10-embed-amd64.zip"
GUI_RUNTIME_SHA256 = "90905e64a840557d8c1bc4f5b74db3d7ee85e3ffb217611cac1c7813acea4159"
# Digest of the sorted upstream filenames and their individual SHA-256 values.
GUI_RUNTIME_CONTENTS = "72fcc45fee2b74e63579171f9e2b2815c6e392773f6a275dedbeb0d94b295c10"


def gui_runtime_files(local_zip: Path | None) -> dict[str, bytes]:
    if local_zip is None:
        with urlopen(GUI_RUNTIME_URL, timeout=60) as response:
            data = response.read()
    else:
        data = local_zip.read_bytes()
    if hashlib.sha256(data).hexdigest() != GUI_RUNTIME_SHA256:
        raise ValueError(f"配置台运行时校验失败。请使用官方 Windows x64 嵌入包 {GUI_RUNTIME_URL}")
    with ZipFile(io.BytesIO(data)) as archive:
        return {name: archive.read(name) for name in archive.namelist()}


def sha256_bytes(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest().upper()


def verify_proxy_pe(dll_path: Path, objdump_path: Path) -> None:
    if not dll_path.is_file():
        raise FileNotFoundError(f"Missing compiled proxy DLL: {dll_path}")
    if not objdump_path.is_file():
        raise FileNotFoundError(f"Missing objdump tool: {objdump_path}")

    pe_out = subprocess.check_output([str(objdump_path), "-p", str(dll_path)], text=True, encoding="utf-8", errors="replace")
    deps = re.findall(r"DLL Name:\s*(\S+)", pe_out)
    if sorted(deps) != ["KERNEL32.dll", "ucrtbase.dll"]:
        raise AssertionError(f"Unexpected DLL imports in {dll_path}: {deps}")

    expected_exports = (
        "DirectInput8Create",
        "DllCanUnloadNow",
        "DllGetClassObject",
        "DllRegisterServer",
        "DllUnregisterServer",
        "GetdfDIJoystick",
    )
    for ordinal, name in enumerate(expected_exports, 1):
        if not re.search(rf"\+base\[\s*{ordinal}\]\s+\d+\s+{re.escape(name)}$", pe_out, re.M):
            raise AssertionError(f"Missing or mismatched export @{ordinal} {name}")


def verify_patches(patches_path: Path, spot_ini_path: Path) -> None:
    if not patches_path.is_file():
        raise FileNotFoundError(f"Missing patch table: {patches_path}")
    if not spot_ini_path.is_file():
        raise FileNotFoundError(f"Missing spot ini: {spot_ini_path}")

    text = patches_path.read_text("utf-8")
    if "humanize" in text.lower():
        raise AssertionError("Unexpected obsolete experiment keyword 'humanize' found in bf1bot_patches.txt")

    active_rows = [
        line.strip()
        for line in text.splitlines()
        if line.strip() and not line.strip().startswith("#") and not line.strip().startswith(";")
    ]
    if len(active_rows) != 113:
        raise AssertionError(f"Expected 113 active patches in {patches_path}, got {len(active_rows)}")

    spot_text = spot_ini_path.read_text("utf-8")
    if "enable_auto_spot=1" not in spot_text:
        raise AssertionError(f"Expected enable_auto_spot=1 in {spot_ini_path}")


def verify_release_text_files(release_dir: Path) -> None:
    ascii_bats = [release_dir / name for name in ("一键安装.bat", "一键卸载还原.bat", GAME_LAUNCHER, GUI_LAUNCHER, ELITE_PREPARE_SCRIPTS[0])]
    utf8_bom_files = [
        release_dir / "scripts" / "install.ps1",
        release_dir / "scripts" / "uninstall.ps1",
        release_dir / ELITE_PREPARE_SCRIPTS[1],
        release_dir / "安装与回退说明.txt",
    ]
    for p in ascii_bats:
        raw = p.read_bytes()
        if raw.startswith(b"\xef\xbb\xbf"):
            raise AssertionError(f"Batch file must not have UTF-8 BOM: {p}")
        raw.decode("ascii")
        if b"\r\n" not in raw:
            raise AssertionError(f"Batch file must use CRLF: {p}")

    for p in utf8_bom_files:
        raw = p.read_bytes()
        if not raw.startswith(b"\xef\xbb\xbf"):
            raise AssertionError(f"File must start with UTF-8 BOM for PowerShell/Notepad compatibility: {p}")
        raw[3:].decode("utf-8")
        if b"\r\n" not in raw:
            raise AssertionError(f"File must use CRLF: {p}")


def build_zip(out_path: Path, objdump_path: Path, proxy_dll: Path, conquest_plugin: Path | None = None,
              elite_plugin: Path | None = None, elite_mods: Path | None = None, gui_runtime: Path | None = None,
              elite_prepare: Path | None = None) -> None:
    patches_txt = REPO / "patches" / "bf1bot_patches.txt"
    spot_ini = REPO / "patches" / "bf1bot_spot.ini"
    release_dir = REPO / "release"

    verify_proxy_pe(proxy_dll, objdump_path)
    verify_patches(patches_txt, spot_ini)
    verify_release_text_files(release_dir)

    folder = ROOT_FOLDER
    if PREVIEW_NAME.fullmatch(out_path.stem) and out_path.stem != folder:
        raise ValueError(f"发布包文件名和配置台版本不一致，当前版本的文件名为 {folder}.zip")
    entries = {
        f"{folder}/一键安装.bat": release_dir / "一键安装.bat",
        f"{folder}/一键卸载还原.bat": release_dir / "一键卸载还原.bat",
        f"{folder}/{GAME_LAUNCHER}": release_dir / GAME_LAUNCHER,
        f"{folder}/{GUI_LAUNCHER}": release_dir / GUI_LAUNCHER,
        f"{folder}/安装与回退说明.txt": release_dir / "安装与回退说明.txt",
        f"{folder}/scripts/install.ps1": release_dir / "scripts" / "install.ps1",
        f"{folder}/scripts/uninstall.ps1": release_dir / "scripts" / "uninstall.ps1",
        f"{folder}/files/dinput8.dll": proxy_dll,
        f"{folder}/files/bf1bot_patches.txt": patches_txt,
        f"{folder}/files/bf1bot_spot.ini": spot_ini,
        f"{folder}/files/bf1bot_tweaks.ini": REPO / "patches" / "bf1bot_tweaks.ini",
    }

    entries.update({f"{folder}/{name}": REPO / name for name in GUI_FILES})
    entries[f"{folder}/files/all.json"] = REPO / "patches" / "all.json"
    for entry, plugin in ((CONQUEST_PLUGIN, conquest_plugin), (ELITE_PLUGIN, elite_plugin)):
        if plugin is not None:
            if plugin.name != Path(entry).name or not plugin.is_file():
                raise ValueError(f"Expected a compiled {Path(entry).name}")
            entries[f"{folder}/{entry}"] = plugin
    if elite_prepare is not None and elite_plugin is None:
        raise ValueError("BF1ElitePrepare.exe requires BF1EliteDeploy.dll")
    if elite_plugin is not None:
        helper_name = Path(ELITE_PREPARE).name
        helper = elite_prepare or elite_plugin.with_name(helper_name)
        if helper.name != helper_name or not helper.is_file():
            raise ValueError(f"Expected the compiled {helper_name} next to the elite plugin or via --elite-prepare")
        entries[f"{folder}/{ELITE_PREPARE}"] = helper
        entries.update({f"{folder}/{name}": release_dir / name for name in ELITE_PREPARE_SCRIPTS})
    mod_entries = {f"{folder}/Frosty/Mods/{name}": name for name in MOD_TITLES}
    if elite_mods is not None:
        verify_pair(elite_mods)
        entries.update({entry: elite_mods / name for entry, name in mod_entries.items()})
    runtime_entries = {f"{folder}/gui/runtime/{name}": data for name, data in gui_runtime_files(gui_runtime).items()}
    out_path.parent.mkdir(parents=True, exist_ok=True)
    with ZipFile(out_path, "w", compression=ZIP_DEFLATED, compresslevel=9) as zf:
        for arc_name, src in entries.items():
            zf.write(src, arc_name)
        for arc_name, data in runtime_entries.items():
            zf.writestr(arc_name, data)

    with ZipFile(out_path, "r") as zf:
        bad_member = zf.testzip()
        if bad_member is not None:
            raise AssertionError(f"Corrupted zip entry: {bad_member}")
        infos = zf.infolist()
        expected_names = entries.keys() | runtime_entries.keys()
        if len(infos) != len(expected_names) or set(zf.namelist()) != expected_names:
            raise AssertionError("Package contents do not match the selected release files")
        for info in infos:
            if info.filename in runtime_entries:
                continue
            low = info.filename.lower()
            forbidden = low.endswith(("bf1bot.dll", ".log")) or (low.endswith(".exe") and info.filename != f"{folder}/{ELITE_PREPARE}")
            if forbidden or (info.file_size > 500_000 and info.filename not in mod_entries):
                raise AssertionError(f"Forbidden or oversized archive entry: {info.filename} ({info.file_size} B)")
            if low.count("/") == 1 and low.endswith(".dll"):
                raise AssertionError(f"Proxy DLL must live under files/, not package root: {info.filename}")

    print(f"Created: {out_path} ({out_path.stat().st_size} bytes)")
    with ZipFile(out_path, "r") as zf:
        for info in zf.infolist():
            print(f"  {info.filename:48s} {info.file_size:7d} B  SHA256={sha256_bytes(zf.read(info.filename))}")


def main() -> int:
    parser = argparse.ArgumentParser(description=f"Build {ROOT_FOLDER}.zip")
    parser.add_argument("--out", type=Path, default=DEFAULT_OUT, help="Output zip path")
    parser.add_argument("--objdump", type=Path, default=DEFAULT_OBJDUMP, help="Path to objdump.exe")
    parser.add_argument("--proxy", type=Path, default=REPO / "proxy" / "dinput8.dll", help="Compiled proxy DLL")
    parser.add_argument("--conquest-plugin", type=Path, help="Optional compiled Frosty Editor plugin")
    parser.add_argument("--elite-plugin", type=Path, help="Optional compiled Frosty elite deployment plugin")
    parser.add_argument("--elite-prepare", type=Path, help="Compiled BF1ElitePrepare.exe (defaults to the plugin directory)")
    parser.add_argument("--elite-mods", type=Path, help="Directory containing both exported elite .fbmod files")
    parser.add_argument("--gui-runtime", type=Path, help="Local copy of the official Python x64 embeddable ZIP for offline packaging")
    args = parser.parse_args()
    build_zip(args.out, args.objdump, args.proxy, args.conquest_plugin, args.elite_plugin, args.elite_mods, args.gui_runtime,
              args.elite_prepare)
    return 0


if __name__ == "__main__":
    sys.exit(main())
