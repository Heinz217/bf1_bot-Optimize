"""Build clean BF1BOT-AI-Patch-v3.5-r2-test.zip release package without closed-source bf1bot.dll."""
import argparse
import hashlib
import re
import subprocess
import sys
from pathlib import Path
from zipfile import ZIP_DEFLATED, ZipFile

REPO = Path(__file__).resolve().parent.parent
DEFAULT_OUT = Path.home() / "Desktop" / "BF1BOT-AI-Patch-v3.5-r2-test.zip"
DEFAULT_OBJDUMP = Path(r"C:\msys64\ucrt64\bin\objdump.exe")
ROOT_FOLDER = "BF1BOT-AI-Patch-v3.5-r2-test"
GUI_FILES = (
    "gui/engine.py", "gui/server.py", "gui/logging_sys.py", "gui/frosty_layout.py", "gui/baseline_v35.json",
    "gui/launch_gui.bat", "gui/launch_gui.ps1", "gui/static/index.html", "gui/static/app.js",
    "gui/static/styles.css", "gui/presets/v34_default.json", "gui/presets/no_mortar_infantry.json",
    "gui/presets/vanilla_conservative.json", "gui/presets/intense_battlefield.json", "tools/verify_runtime_log.py",
)
CONQUEST_PLUGIN = "Frosty/Plugins/BF1ConquestScore.dll"
ELITE_PLUGIN = "Frosty/Plugins/BF1EliteDeploy.dll"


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
    ascii_bats = [release_dir / "一键安装.bat", release_dir / "一键卸载还原.bat"]
    utf8_bom_files = [
        release_dir / "scripts" / "install.ps1",
        release_dir / "scripts" / "uninstall.ps1",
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
              elite_plugin: Path | None = None, elite_mods: Path | None = None) -> None:
    patches_txt = REPO / "patches" / "bf1bot_patches.txt"
    spot_ini = REPO / "patches" / "bf1bot_spot.ini"
    release_dir = REPO / "release"

    verify_proxy_pe(proxy_dll, objdump_path)
    verify_patches(patches_txt, spot_ini)
    verify_release_text_files(release_dir)

    folder = out_path.stem if re.fullmatch(r"BF1BOT-AI-Patch-[0-9a-f]{7,40}", out_path.stem) else ROOT_FOLDER
    entries = {
        f"{folder}/一键安装.bat": release_dir / "一键安装.bat",
        f"{folder}/一键卸载还原.bat": release_dir / "一键卸载还原.bat",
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
    mod_entries = {f"{folder}/Frosty/Mods/{name}": name for name in
                   ("BF1-Bot-Elite-Deploy.fbmod", "BF1-Player-Elite-Menu.fbmod")}
    if elite_mods is not None:
        entries.update({entry: elite_mods / name for entry, name in mod_entries.items()})
    out_path.parent.mkdir(parents=True, exist_ok=True)
    with ZipFile(out_path, "w", compression=ZIP_DEFLATED, compresslevel=9) as zf:
        for arc_name, src in entries.items():
            zf.write(src, arc_name)

    with ZipFile(out_path, "r") as zf:
        bad_member = zf.testzip()
        if bad_member is not None:
            raise AssertionError(f"Corrupted zip entry: {bad_member}")
        infos = zf.infolist()
        if len(infos) != len(entries):
            raise AssertionError(f"Expected {len(entries)} entries, got {len(infos)}")
        for info in infos:
            low = info.filename.lower()
            if low.endswith(("bf1bot.dll", ".exe", ".log")) or (info.file_size > 500_000 and info.filename not in mod_entries):
                raise AssertionError(f"Forbidden or oversized archive entry: {info.filename} ({info.file_size} B)")
            if low.count("/") == 1 and low.endswith(".dll"):
                raise AssertionError(f"Proxy DLL must live under files/, not package root: {info.filename}")

    print(f"Created: {out_path} ({out_path.stat().st_size} bytes)")
    with ZipFile(out_path, "r") as zf:
        for info in zf.infolist():
            print(f"  {info.filename:48s} {info.file_size:7d} B  SHA256={sha256_bytes(zf.read(info.filename))}")


def main() -> int:
    parser = argparse.ArgumentParser(description="Build BF1BOT-AI-Patch-v3.5-r2-test.zip")
    parser.add_argument("--out", type=Path, default=DEFAULT_OUT, help="Output zip path")
    parser.add_argument("--objdump", type=Path, default=DEFAULT_OBJDUMP, help="Path to objdump.exe")
    parser.add_argument("--proxy", type=Path, default=REPO / "proxy" / "dinput8.dll", help="Compiled proxy DLL")
    parser.add_argument("--conquest-plugin", type=Path, help="Optional compiled Frosty Editor plugin")
    parser.add_argument("--elite-plugin", type=Path, help="Optional compiled Frosty elite deployment plugin")
    parser.add_argument("--elite-mods", type=Path, help="Directory containing both exported elite .fbmod files")
    args = parser.parse_args()
    build_zip(args.out, args.objdump, args.proxy, args.conquest_plugin, args.elite_plugin, args.elite_mods)
    return 0


if __name__ == "__main__":
    sys.exit(main())
