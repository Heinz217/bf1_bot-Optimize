#!/usr/bin/env python3
"""定位模组 corridor_gate 目标坐标的来源（只读内存扫描，不写进程）。

背景：凡尔登行动里进攻方 30 名 AI 挤在约 (-200,80,-224) 的碉堡区，
模组日志里的 corridor_gate target 固定在 (-204.76, 85.23, -233.99)，
比 AI 站位高约 3.3 米，够不到。本脚本用来判断这个坐标是：
  1) 存在 bf1bot.dll 的静态数据里（会给出 RVA，可做成运行期补丁）
  2) 只出现在进程私有内存/地图资源里（说明来自地图 EBX，需要换工具链改）

用法（游戏运行中，双击配套 bat 或直接跑）：
    python scan_corridor_gate.py              # 自动读最新 runtime 日志里的 gate 目标，扫描 bf1bot.dll
    python scan_corridor_gate.py --wait       # 先等 BF1OFFLINE.exe 启动，再扫描
    python scan_corridor_gate.py --deep       # 模组镜像没命中时，再扫私有内存（慢，可加 --budget）
    python scan_corridor_gate.py --target -204.76 85.23 -233.99
    python scan_corridor_gate.py --self-test  # 不连游戏，只验证匹配逻辑

只读：只用 PROCESS_VM_READ + PROCESS_QUERY_INFORMATION，绝不写进程中任何字节。
"""

import argparse
import ctypes
import ctypes.wintypes as wintypes
import re
import struct
import sys
import time
from collections import Counter
from pathlib import Path

PROCESS_QUERY_INFORMATION = 0x0400
PROCESS_VM_READ = 0x0010
TH32CS_SNAPPROCESS = 0x00000002
TH32CS_SNAPMODULE = 0x00000008
TH32CS_SNAPMODULE32 = 0x00000010
MAX_PATH = 260
MEM_COMMIT = 0x1000
PAGE_NOACCESS = 0x01
PAGE_GUARD = 0x100

kernel32 = ctypes.WinDLL("kernel32", use_last_error=True)


class PROCESSENTRY32(ctypes.Structure):
    _fields_ = [("dwSize", wintypes.DWORD), ("cntUsage", wintypes.DWORD),
                ("th32ProcessID", wintypes.DWORD), ("th32DefaultHeapID", ctypes.POINTER(ctypes.c_ulong)),
                ("th32ModuleID", wintypes.DWORD), ("cntThreads", wintypes.DWORD),
                ("th32ParentProcessID", wintypes.DWORD), ("pcPriClassBase", ctypes.c_long),
                ("dwFlags", wintypes.DWORD), ("szExeFile", ctypes.c_wchar * MAX_PATH)]


class MODULEENTRY32W(ctypes.Structure):
    _fields_ = [("dwSize", wintypes.DWORD), ("th32ModuleID", wintypes.DWORD),
                ("th32ProcessID", wintypes.DWORD), ("GlblcntUsage", wintypes.DWORD),
                ("ProccntUsage", wintypes.DWORD), ("modBaseAddr", ctypes.c_void_p),
                ("modBaseSize", wintypes.DWORD), ("hModule", wintypes.HMODULE),
                ("szModule", ctypes.c_wchar * 256), ("szExePath", ctypes.c_wchar * MAX_PATH)]


class MEMORY_BASIC_INFORMATION64(ctypes.Structure):
    _fields_ = [("BaseAddress", ctypes.c_ulonglong), ("AllocationBase", ctypes.c_ulonglong),
                ("AllocationProtect", wintypes.DWORD), ("__alignment1", wintypes.DWORD),
                ("RegionSize", ctypes.c_ulonglong), ("State", wintypes.DWORD),
                ("Protect", wintypes.DWORD), ("Type", wintypes.DWORD),
                ("__alignment2", wintypes.DWORD)]


def _setup():
    kernel32.CreateToolhelp32Snapshot.restype = wintypes.HANDLE
    kernel32.CreateToolhelp32Snapshot.argtypes = [wintypes.DWORD, wintypes.DWORD]
    kernel32.Process32FirstW.argtypes = [wintypes.HANDLE, ctypes.POINTER(PROCESSENTRY32)]
    kernel32.Process32NextW.argtypes = [wintypes.HANDLE, ctypes.POINTER(PROCESSENTRY32)]
    kernel32.Module32FirstW.argtypes = [wintypes.HANDLE, ctypes.POINTER(MODULEENTRY32W)]
    kernel32.Module32NextW.argtypes = [wintypes.HANDLE, ctypes.POINTER(MODULEENTRY32W)]
    kernel32.OpenProcess.restype = wintypes.HANDLE
    kernel32.OpenProcess.argtypes = [wintypes.DWORD, wintypes.BOOL, wintypes.DWORD]
    kernel32.ReadProcessMemory.restype = wintypes.BOOL
    kernel32.ReadProcessMemory.argtypes = [wintypes.HANDLE, ctypes.c_void_p, ctypes.c_void_p,
                                           ctypes.c_size_t, ctypes.POINTER(ctypes.c_size_t)]
    kernel32.CloseHandle.argtypes = [wintypes.HANDLE]
    kernel32.VirtualQueryEx.restype = ctypes.c_size_t
    kernel32.VirtualQueryEx.argtypes = [wintypes.HANDLE, ctypes.c_void_p,
                                        ctypes.POINTER(MEMORY_BASIC_INFORMATION64), ctypes.c_size_t]


def find_process(name):
    snapshot = kernel32.CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0)
    if snapshot == wintypes.HANDLE(-1).value:
        raise OSError("CreateToolhelp32Snapshot failed")
    try:
        entry = PROCESSENTRY32()
        entry.dwSize = ctypes.sizeof(entry)
        if not kernel32.Process32FirstW(snapshot, ctypes.byref(entry)):
            return None
        while True:
            if entry.szExeFile.lower() == name.lower():
                return entry.th32ProcessID
            if not kernel32.Process32NextW(snapshot, ctypes.byref(entry)):
                return None
    finally:
        kernel32.CloseHandle(snapshot)


def list_modules(pid):
    snapshot = kernel32.CreateToolhelp32Snapshot(TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32, pid)
    if snapshot == wintypes.HANDLE(-1).value:
        raise OSError("CreateToolhelp32Snapshot(SNAPMODULE) failed")
    out = []
    try:
        entry = MODULEENTRY32W()
        entry.dwSize = ctypes.sizeof(entry)
        if not kernel32.Module32FirstW(snapshot, ctypes.byref(entry)):
            return out
        while True:
            out.append((entry.szModule, int(entry.modBaseAddr or 0), int(entry.modBaseSize),
                        entry.szExePath))
            if not kernel32.Module32NextW(snapshot, ctypes.byref(entry)):
                break
    finally:
        kernel32.CloseHandle(snapshot)
    return out


def open_for_read(pid):
    handle = kernel32.OpenProcess(PROCESS_QUERY_INFORMATION | PROCESS_VM_READ, False, pid)
    if not handle:
        raise OSError("OpenProcess failed (%d)" % ctypes.get_last_error())
    return handle


def read_mem(handle, address, size):
    buffer = ctypes.create_string_buffer(size)
    read = ctypes.c_size_t(0)
    if not kernel32.ReadProcessMemory(handle, ctypes.c_void_p(address), buffer, size,
                                      ctypes.byref(read)):
        return None
    return buffer.raw[:read.value]


def find_triples(buffer, base, target, tolerance=0.03):
    """返回 [(地址, 前后浮点上下文)]，按 4 字节对齐（float32）。"""
    count = len(buffer) // 4
    if count < 3:
        return []
    values = struct.unpack("<%df" % count, buffer[:count * 4])
    tx, ty, tz = target
    hits = []
    for i in range(count - 2):
        if (abs(values[i] - tx) < tolerance and abs(values[i + 1] - ty) < tolerance
                and abs(values[i + 2] - tz) < tolerance):
            hits.append((base + i * 4, values[max(0, i - 3):i + 6]))
    return hits


def parse_gate_targets(log_path, limit=8):
    pattern = re.compile(r"corridor_gate .*target=([-\d.]+),([-\d.]+),([-\d.]+)")
    counter = Counter()
    with open(log_path, "rb") as handle:
        for line in handle:
            match = pattern.search(line.decode("utf-8", "replace"))
            if match:
                counter[(float(match.group(1)), float(match.group(2)), float(match.group(3)))] += 1
    return [item for item, _ in counter.most_common(limit)]


def newest_runtime_log():
    root = Path("F:/SteamLibrary/steamapps/common/Battlefield 1/reports")
    if not root.is_dir():
        root = Path.cwd() / "reports"
    logs = sorted(root.glob("runtime_*.log"), key=lambda p: p.stat().st_mtime)
    return logs[-1] if logs else None


def scan_module(handle, name, base, size, targets, tolerance):
    data = read_mem(handle, base, size)
    if data is None:
        print("    [跳过] %s 读取失败（权限或保护）" % name)
        return []
    total = []
    for target in targets:
        hits = find_triples(data, base, target, tolerance)
        if hits:
            print("    命中 %-22s 于 %s  %d 处" % (
                "(%g, %g, %g)" % target, name, len(hits)))
            for address, context in hits[:6]:
                print("       RVA=0x%08X  上下文=%s" % (address - base,
                      ", ".join("%.2f" % v for v in context)))
        total.extend((name, target, hit[0]) for hit in hits)
    return total


def scan_private(handle, targets, tolerance, budget):
    address = 0x10000
    deadline = time.time() + budget
    found = []
    info = MEMORY_BASIC_INFORMATION64()
    while address < 0x7FFFFFFFFFFF and time.time() < deadline:
        if kernel32.VirtualQueryEx(handle, ctypes.c_void_p(address), ctypes.byref(info),
                                   ctypes.sizeof(info)) == 0:
            break
        size = int(info.RegionSize)
        if (info.State == MEM_COMMIT and not (info.Protect & (PAGE_NOACCESS | PAGE_GUARD))
                and size <= 256 * 1024 * 1024 and info.Type == 0x20000):
            data = read_mem(handle, address, size)
            if data:
                for target in targets:
                    hits = find_triples(data, address, target, tolerance)
                    if hits:
                        found.append((address, size, target, hits[0][0]))
                        print("    私有内存命中 (%g,%g,%g) 于 0x%X" % (target + (address,)))
        address = int(info.BaseAddress) + size
    return found


def self_test():
    import array
    target = (-204.76, 85.23, -233.99)
    values = array.array("f", [0.0, 0.0, -204.75999, 85.230004, -233.99001, 1.0, 2.0])
    buffer = values.tobytes()
    hits = find_triples(buffer, 0x10000000, target, 0.03)
    assert len(hits) == 1, hits
    print("  self-test: 命中地址 RVA=0x%X 上下文=%s" % (
        hits[0][0] - 0x10000000, ["%.3f" % v for v in hits[0][1]]))
    misses = find_triples(bytearray(64), 0x20000000, target, 0.03)
    assert not misses
    print("  self-test: PASS（匹配逻辑与容差正常）")


def main(argv=None):
    _setup()
    parser = argparse.ArgumentParser(description="只读扫描进程，定位 corridor_gate 坐标来源")
    parser.add_argument("--process", default="BF1OFFLINE.exe")
    parser.add_argument("--module", default="bf1bot.dll")
    parser.add_argument("--target", nargs=3, type=float, action="append",
                        help="坐标 x y z，可重复")
    parser.add_argument("--log", help="从该 runtime 日志里提取全部 corridor_gate 目标")
    parser.add_argument("--tolerance", type=float, default=0.03)
    parser.add_argument("--deep", action="store_true", help="模组镜像未命中时扫描私有内存")
    parser.add_argument("--budget", type=float, default=120.0, help="--deep 的时间预算（秒）")
    parser.add_argument("--wait", action="store_true", help="等待游戏启动后再扫描")
    parser.add_argument("--wait-seconds", type=float, default=1800.0)
    parser.add_argument("--self-test", action="store_true")
    args = parser.parse_args(argv)

    if args.self_test:
        self_test()
        return 0

    targets = [tuple(t) for t in (args.target or [])]
    if not targets and args.log:
        targets = [(x, y, z) for x, y, z in parse_gate_targets(args.log)]
        print("从 %s 提取 gate 目标 %d 个" % (args.log, len(targets)))
    if not targets:
        log = newest_runtime_log()
        if log:
            targets = [(x, y, z) for x, y, z in parse_gate_targets(log)]
            print("自动使用最新日志 %s，提取 gate 目标 %d 个" % (log.name, len(targets)))
    if not targets:
        targets = [(-204.76, 85.23, -233.99)]
        print("没有日志可用，使用已知目标 (-204.76, 85.23, -233.99)")

    pid = find_process(args.process)
    waited = 0.0
    while pid is None and args.wait and waited < args.wait_seconds:
        time.sleep(2.0)
        waited += 2.0
        pid = find_process(args.process)
        if int(waited) % 30 == 0:
            print("  等待 %s 启动… 已等 %.0f 秒" % (args.process, waited))
    if pid is None:
        print("未找到进程 %s。请先进图，或用 --wait 让它等。" % args.process)
        return 2

    print("已找到 %s (PID %d)" % (args.process, pid))
    handle = open_for_read(pid)
    try:
        modules = list_modules(pid)
        print("模块总数 %d，其中关注的模块：" % len(modules))
        interesting = [m for m in modules
                       if m[0].lower() in (args.module.lower(), "2042lsx.dll",
                                           args.process.lower())]
        for name, base, size, path in interesting:
            print("  %-22s base=0x%X size=0x%X" % (name, base, size))
        print()
        print("=== 在模块镜像里搜索 gate 坐标 ===")
        hits = []
        for name, base, size, _ in interesting:
            hits.extend(scan_module(handle, name, base, size, targets, args.tolerance))
        if not hits:
            print("  未命中：坐标不在这些模块的静态数据里。")
            if args.deep:
                print("\n=== 扫描私有内存（预算 %.0f 秒）===" % args.budget)
                scan_private(handle, targets, args.tolerance, args.budget)
            else:
                print("  结论：更可能来自地图 EBX/运行期数据；可加 --deep 进一步确认。")
        else:
            print("\n  结论：坐标在模块镜像内，可用上面的 RVA 做成运行期补丁。")
        return 0 if hits else 1
    finally:
        kernel32.CloseHandle(handle)


if __name__ == "__main__":
    sys.exit(main())
