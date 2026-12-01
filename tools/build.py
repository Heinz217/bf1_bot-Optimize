"""Build BF1BOT v3.2 on exactly the v3.1 manifest."""
import json
import re
import struct
import subprocess
import tempfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
WORK = HERE.parent.parent
IMAGE = (WORK / "bin/dinput8_unpacked.bin").read_bytes()
BASE = 0xe0000
LIMIT = 0x228000
FREE = ((0x22725c, 0x227300), (0x2274b6, 0x2274c0), (0x22778e, 0x227800), (0x227be3, LIMIT))
STOCK = HERE.parent / "v3.1"
old = json.loads((STOCK / "all.json").read_text(encoding="utf8"))["patches"]
assert len(old) == 79
with tempfile.TemporaryDirectory(prefix="bf1-v32-") as tmp:
    obj, raw = (Path(tmp) / n for n in ("v32.o", "v32.raw"))
    subprocess.run(["as", "-o", obj, HERE / "v32.s"], check=True)
    assert "RELOCATION RECORDS" not in subprocess.check_output(["objdump", "-r", obj], text=True)
    subprocess.run(["objcopy", "-j", ".text", "-O", "binary", obj, raw], check=True)
    nm = subprocess.check_output(["nm", "-n", obj], text=True)
    code = raw.read_bytes()
sym = {name: int(value, 16) + BASE for value, name in re.findall(r"^([0-9a-f]+) t (\w+)$", nm, re.M)}

def change(a, new, why):
    before = IMAGE[a:a+len(new)]
    assert before != new and len(before) == len(new)
    return {"rva": f"0x{a:X}", "expect": before.hex(" ").upper(), "bytes": new.hex(" ").upper(), "why": why}

def segment(start, end, why):
    a, b = sym[start], sym[end]
    if a >= FREE[0][0]:
        assert any(x <= a < b <= y for x, y in FREE) and not any(IMAGE[a:b]), start
    return [change(i, code[i-BASE:min(i+88,b)-BASE], why) for i in range(a, b, 88)]

def exact(a, before, new, why):
    before, new = map(bytes.fromhex, (before, new))
    assert IMAGE[a:a+len(new)] == before, hex(a)
    return change(a, new, why)

def retarget(a, before, target, offset, why):
    before = bytes.fromhex(before)
    new = before[:offset] + struct.pack("<i", target-a-len(before))
    return exact(a, before.hex(), new.hex(), why)

front = [
    *segment("assignment_hook", "assignment_hook_end", "Reject stale attack squad assignment only while a valid new front exists"),
    *segment("index_hook", "index_hook_end", "Reset out-of-range cached goal before reading the active sector table"),
    *segment("objective_hook", "objective_hook_end", "Release completed attack route through native task reset"),
    *segment("front", "front_fmt", "Ops capture and active alternative; keep defenders, manual orders and empty transitions"),
    *segment("front_fmt", "front_fmt_end", "Native log of frontline task expiry"),
]
recovery = [
    *segment("sample_hook", "sample_hook_end", "Stall sample 1.00 to 0.65 seconds without changing speed"),
    *segment("progress_hook", "progress_hook_end", "Stall sample minimum approach 0.35 to 0.25 metres"),
    retarget(0xe8b48,"0f2f15b9051400",sym["total_seconds"],3,"Cumulative stall 3.0 to 1.8 seconds"),
    exact(0xe9492,"4883c00f","4883c008","Retry route 8 ticks after native obstruction"),
    exact(0xf51c2,"ba1e000000","ba0c000000","Failed native vault: repath in 12 ticks; keep vault throttle and landing blacklist"),
    retarget(0x13dd3c,"660f6f05bc5c1300",sym["angles"],4,"Prefer tested lateral +-90 then +-135 degrees on repeated stalls"),
    retarget(0x13dd47,"660f6f0d615b1300",sym["angles"]+16,4,"Keep native alternate angles and geometry validation"),
    *segment("sample", "recovery_end", "Isolated stall comparisons; no shared float or native vault changes"),
    *segment("angles", "recovery_data_end", "Aligned recovery angle table and isolated floats"),
]
rows = old + front + recovery
occupied = set()
for row in rows:
    a, n = int(row["rva"], 16), len(bytes.fromhex(row["bytes"]))
    span = set(range(a, a+n))
    assert n == len(bytes.fromhex(row["expect"])) <= 96 and not occupied & span, row["rva"]
    occupied.update(span)
(HERE / "all.json").write_text(json.dumps({"area":"all_v3_2","patches":rows},ensure_ascii=False,indent=2)+"\n",encoding="utf8")
stock_lines = (STOCK / "bf1bot_patches.txt").read_text(encoding="utf8").splitlines(keepends=True)
with (HERE / "bf1bot_patches.txt").open("w",encoding="utf8") as f:
    print(f"# BF1BOT v0.3 / v3.2 / {len(rows)} entries: RVA | EXPECT | BYTES | WHY",file=f)
    f.writelines(stock_lines[1:])
    for title, part in (("前线推进修复",front), ("卡死脱困/绕障",recovery)):
        print(f"\n# ---- {title} ({len(part)}) ----",file=f)
        for row in part:
            print(" | ".join(row.values()),file=f)
for start, end in (("front","front_fmt_end"),("sample","recovery_end"),("angles","recovery_data_end")):
    print(start, f"{sym[start]:X}–{sym[end]-1:X}", sym[end]-sym[start])
print(f"{len(rows)} entries / +{len(front)} frontline, +{len(recovery)} recovery")

