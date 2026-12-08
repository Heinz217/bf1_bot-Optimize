"""Run the native fixtures with unpacked upstream code, never an installed game."""
from pathlib import Path
import subprocess
import sys
import tempfile

TESTS = Path(__file__).resolve().parent
ROOT = TESTS.parents[1]
FRAME = {"bot_names", "bot_respawn", "bot_weapon_preferences", "gameplay_frames", "operations_spawn",
         "respawn_observer", "vehicle_claims", "vehicle_side_routes"}
NO_INPUT = {"bot_country_names", "core_scheduling", "defender_relief_load", "player_priority", "repair_scenarios", "vehicle_routes"}


def main(image, offline_pe):
    tests = sorted(TESTS.glob("*.c"))
    with tempfile.TemporaryDirectory(prefix="bf1-native-") as directory:
        for src in tests:
            exe = Path(directory) / (src.stem + ".exe")
            asm = [] if src.stem == "respawn_engine" else ["proxy/repair.S"]
            if src.stem in FRAME:
                asm.append("proxy/tests/gameplay_frame.S")
            subprocess.run(["gcc", "-O2", "-Iproxy", src, *asm, "-o", exe], cwd=ROOT, check=True)
            args = [] if src.stem in NO_INPUT else [offline_pe if src.stem == "respawn_engine" else image]
            print(src.stem, flush=True)
            subprocess.run([exe, *args], cwd=ROOT, check=True)
    print(f"{len(tests)}/{len(tests)} native fixtures passed")


if __name__ == "__main__":
    if len(sys.argv) != 3:
        sys.exit("usage: py -3 proxy/tests/run_native.py STOCK_MOD_RVA_IMAGE OFFLINE_RUNTIME_PE")
    main(*(Path(arg).resolve(strict=True) for arg in sys.argv[1:]))
