import copy
from contextlib import closing
import http.client
import json
from pathlib import Path
import shutil
import struct
import tempfile
import threading
import unittest
from unittest.mock import patch

from gui import engine, server


def write_text(path, text):
    path.write_text(text, encoding="utf-8", newline="")


def rows_at(rows):
    return {int(row["rva"], 16): row for row in rows}


def fixture_logs(directory):
    reports = directory / "reports"
    reports.mkdir()
    log = reports / "runtime_42.log"
    write_text(log, """ms=1000 thread=1 setbot_command effective=72
ms=1000 thread=1 bots_spawn_requested result=0
ms=1200 thread=1 grenade_prepare
ms=1300 thread=1 support_begin kind=heal
ms=1400 thread=1 mortar_deploy_begin team_limit=1
ms=1500 thread=1 navigation_goal team=1 index=2 goal=7
ms=2000 thread=1 operations_retreat_phase_begin serial=5
ms=3000 thread=1 navigation_goal team=1 index=2 goal=8
ms=4500 thread=1 navigation_stuck index=2 goal=8 measured_seconds=1.8
ms=5000 thread=1 route_local_recovery_result moved=1
ms=6000 thread=1 operations_defender_spawn_choice objective=4 point=5 front_distance=32.5
ms=61000 thread=1 sparta_level_unload_cleanup
""")
    events = (
        (41, "=== dinput8 proxy attach (build 2 / v3.2) ==="),
        (41, "spot_stats total=99 infantry=99 vehicle=0 aa=0"),
        (42, "=== dinput8 proxy attach (build 3 / v3.3) ==="),
        (42, "patch summary: ok=97 fail=0 skipped=0"),
        (42, "spot_config inf=230 veh=650 aa=400 bot_cd=3500 target_cd=5500"),
        (42, "spot_hooks installed=3"),
        (42, "spot_engine ready native_active=0x153DC00"),
        (42, "spot_hooks watchdog intact=3 total=3"),
        (42, "watchdog end: applied=96 failed=1 total=97"),
        (42, "patch 0x227800: REVERTED detected; live code left untouched"),
        (42, "spot_stats total=5 infantry=3 vehicle=1 aa=1"),
        (41, "spot_stats total=99 infantry=99 vehicle=0 aa=0"),
        (42, "spot_stats total=7 infantry=4 vehicle=2 aa=1"),
    )
    write_text(directory / engine.LOG_FILE, "".join(f"[12:00:{i:02d}.000 pid={pid}] {body}\n"
                                                   for i, (pid, body) in enumerate(events)))
    return log


class CompilerTests(unittest.TestCase):
    def round_trip(self, config):
        result = engine.preview_config(config)
        self.assertTrue(result["valid"], result["errors"])
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            for name, text in result["files"].items():
                write_text(root / name, text)
            parsed = engine.parse_config_from_files(root / engine.PATCH_FILE, root / engine.SPOT_FILE, root / engine.MOD_FILE)
        self.assertEqual(parsed, engine.normalize_config(config))
        return result

    def test_canonical_default_both_formats(self):
        # Read the committed baseline representation separately from the compiler.
        spec = engine.read_json(engine.PATCHES / "all.json")
        text = (engine.PATCHES / engine.PATCH_FILE).read_text(encoding="utf-8")
        rows = engine.compile_patches(engine.default_config())
        self.assertEqual(len(rows), 97)
        self.assertEqual(spec["patches"], rows)
        self.assertEqual(engine.parse_patch_text(text), rows)
        preview = self.round_trip(engine.default_config())
        self.assertEqual(json.loads(preview["files"]["all.json"]), spec)
        self.assertEqual(engine.parse_patch_text(preview["files"][engine.PATCH_FILE]), rows)
        for name in (engine.PATCH_FILE, "all.json"):
            canonical = (engine.PATCHES / name).read_bytes().replace(b"\r\n", b"\n")
            compiled = preview["files"][name].encode("utf-8").replace(b"\r\n", b"\n")
            self.assertEqual(compiled, canonical)
        self.assertEqual(preview["diff"], {"added": [], "removed": [], "changed": [], "unchanged": 97, "no_ops": []})

    def test_all_module_toggles_and_cave_accounting(self):
        counts = dict(zip(engine.PARAMETERS, (8, 9, 15, 10, 10, 6, 10, 11, 9, 9)))
        for off, expected in [(set(), 97), ({*counts}, 0), *(({key}, 97 - count) for key, count in counts.items())]:
            with self.subTest(off=off):
                config = {"modules": {key: {"enabled": False} for key in off}}
                result = self.round_trip(config)
                self.assertEqual(result["row_count"], expected)
                cave = result["cave_map"]
                self.assertEqual(cave["size"], 0x227FFF - 0x22725C + 1)
                self.assertEqual(cave["size"], cave["used_bytes"] + cave["free_bytes"])
                self.assertTrue(off.isdisjoint(segment["module"] for segment in cave["allocations"]))
                positions = sorted((int(s["start_rva"], 16), int(s["end_rva"], 16))
                                   for s in cave["allocations"] + cave["free_gaps"])
                self.assertEqual(positions[0][0], 0x22725C)
                self.assertEqual(positions[-1][1], 0x227FFF)
                self.assertTrue(all(a[1] + 1 == b[0] for a, b in zip(positions, positions[1:])))

    def test_every_parameter_min_max_custom_and_invalid(self):
        for module, parameters in {**engine.PARAMETERS, "spot": engine.SPOT_PARAMETERS}.items():
            for key, spec in parameters.items():
                kind = spec["type"]
                if kind in {"int", "float"}:
                    low, high = spec["min"], spec["max"]
                    custom = (low + high) // 2 if kind == "int" else round(low + (high - low) * 0.37, 3)
                    valid, invalid = (low, high, custom), (low - 1, high + 1, True, "5", float("nan"))
                elif kind == "enum":
                    valid, invalid = spec["choices"], ("unknown", 0, True)
                else:
                    valid, invalid = (False, True), (0, 1, "true")
                for value in valid:
                    with self.subTest(module=module, parameter=key, value=value):
                        config = {"spot": {key: value}} if module == "spot" else {"modules": {module: {key: value}}}
                        self.round_trip(config)
                for value in invalid:
                    with self.subTest(module=module, parameter=key, invalid=value):
                        config = {"spot": {key: value}} if module == "spot" else {"modules": {module: {key: value}}}
                        self.assertFalse(engine.preview_config(config)["valid"])
                        with self.assertRaises(engine.ConfigError):
                            engine.compile_patches(config)

    def test_independent_machine_code_checks(self):
        expected = {36: 0x273570, 38: 0x273574, 40: 0x229158, 50: 0x273588}
        for distance, target in expected.items():
            result = self.round_trip({"modules": {"grenades": {"max_distance_m": distance}}})
            rows = rows_at(json.loads(result["files"]["all.json"])["patches"])
            for rva, length, opcode in [(0x11CF43, 7, "0F 2F 35"), (0x11D219, 9, "F3 44 0F 10 0D")]:
                raw = bytes.fromhex(rows[rva]["bytes"])
                self.assertEqual(raw[:-4], bytes.fromhex(opcode))
                self.assertEqual(rva + length + struct.unpack("<i", raw[-4:])[0], target)
            if distance in (36, 38):
                no_op = 0x11CF43 if distance == 38 else 0x11D219
                self.assertEqual(rows[no_op]["expect"], rows[no_op]["bytes"])
                self.assertEqual(result["diff"]["no_ops"], [f"0x{no_op:X}"])

        rows = rows_at(engine.compile_patches({"modules": {
            "autoboard": {"max_horizontal_m": 12.5, "max_altitude_m": 8, "team_vehicle_cap": 32},
            "fixed_weapons": {"no_target_approach_m": 25, "standby_hold_m": 30, "max_height_diff_m": 10, "allow_heavy_mg": False},
            "mortar_nerf": {"team_limit": 0},
            "stuck_recovery": {"prefer_lateral_detour": False},
        }}))
        for rva, offset, fmt, value in (
            (0x2274C0, 17, "<f", 156.25), (0x22778A, 0, "<f", 8.0), (0x227570, 4, "<b", 32),
            (0x227A80, 18, "<f", 625.0), (0x227AA8, 17, "<f", 900.0), (0x227ACF, 18, "<f", 10.0),
            (0x11DC02, 1, "<I", 0), (0x11E25A, 1, "<I", 0), (0x11E262, 2, "<b", 0),
        ):
            self.assertEqual(struct.unpack_from(fmt, bytes.fromhex(rows[rva]["bytes"]), offset)[0], value)
        self.assertTrue({0x6C9D4, 0x6CC15, 0xD23BE, 0x83DC0, 0x13DD3C, 0x13DD47}.isdisjoint(rows))
        self.assertEqual(rows[0x227DF0]["bytes"], rows_at(engine.baseline_rows())[0x227DF0]["bytes"])

    def test_bad_table_overlap_bytes_and_atomicity(self):
        baseline = engine.baseline_rows()
        overlap = baseline + [{"rva": "0x227803", "expect": "00", "bytes": "90"}]
        self.assertIn("overlapping", " ".join(engine.validate_patch_table(overlap)["errors"]))
        for rva in (0x227800, 0x227741, 0x6CBD9, 0x227DB5, 0x11D2D5):
            rows = [row for row in baseline if int(row["rva"], 16) != rva]
            self.assertFalse(engine.validate_patch_table(rows)["valid"])
        for expect, data in [("00", "123"), ("00", "90 90"), ("00 " * 97, "90 " * 97), ("?0", "00")]:
            with self.subTest(expect=expect, data=data):
                self.assertFalse(engine.validate_patch_table([dict(baseline[0], expect=expect, bytes=data)])["valid"])
        redirect = copy.deepcopy(baseline)
        row = rows_at(redirect)[0x11EFE0]
        row["bytes"] = "F3 0F 10 05 1C 88 10 00"
        self.assertFalse(engine.validate_patch_table(redirect)["valid"])
        inconsistent = copy.deepcopy(baseline)
        rows_at(inconsistent)[0x7D4E1]["bytes"] = "83 FE 04"
        self.assertFalse(engine.validate_patch_table(inconsistent)["valid"])

    def test_stock_optional_rows_and_dormant_parameter_round_trip(self):
        rows = engine.baseline_rows()
        for rva in (0x11D2CB, 0x11D2D5):
            row = rows_at(rows)[rva]
            row["bytes"] = row["expect"]
        self.assertTrue(engine.validate_patch_table(rows)["valid"])
        result = self.round_trip({"modules": {"autoboard": {"enabled": False, "max_horizontal_m": 6.375}}})
        self.assertIn("dormant parameters", result["files"][engine.PATCH_FILE])
        self.assertEqual(result["row_count"], 87)

    def test_save_and_reset_uses_immutable_snapshot(self):
        with tempfile.TemporaryDirectory() as temp, patch.object(engine, "PATCHES", Path(temp)):
            custom = {"modules": {"support": {"enabled": False}, "grenades": {"max_distance_m": 50}}}
            self.assertEqual(engine.save_repo(custom)["row_count"], 88)
            root = Path(temp)
            loaded = engine.parse_config_from_files(root / engine.PATCH_FILE, root / engine.SPOT_FILE)
            self.assertEqual(loaded, engine.normalize_config(custom))
            engine.save_repo({})
            self.assertEqual(engine.read_json(root / "all.json")["patches"], engine.baseline_rows())

    def test_all_builtin_presets_round_trip(self):
        presets = engine.list_presets()
        self.assertEqual(tuple(p["id"] for p in presets if p["builtin"]), engine.BUILTINS)
        for preset in presets:
            if preset["builtin"]:
                with self.subTest(preset=preset["id"]):
                    self.round_trip(preset["config"])

    def test_weapon_registry_discovery_round_trip_and_dependencies(self):
        with tempfile.TemporaryDirectory() as temp, patch.object(engine, "PATCHES", Path(temp)):
            root = Path(temp) / "extensions"
            root.mkdir()
            entry = {
                "id": "primary_weapon_rules", "title": "Synthetic extension", "requires_modules": ["support"],
                "requires_rows": ["0x227800"],
                "patches": [{"rva": "0x222222", "expect": "?? 90", "bytes": "90 ??"}],
            }
            write_text(root / "test.json", engine.json_text(entry))
            slots = {item["id"]: item for item in engine.get_schema()["weapon_extensions"]}
            self.assertEqual(slots["primary_weapon_rules"]["status"], "available")
            self.assertEqual(slots["secondary_weapon_rules"]["status"], "reserved")
            selected = {"weapon_extensions": {"primary_weapon_rules": True}}
            self.assertEqual(self.round_trip(selected)["row_count"], 98)
            selected["modules"] = {"support": {"enabled": False}}
            self.assertFalse(engine.preview_config(selected)["valid"])

    def test_spot_ini_backwards_compatibility_and_clamps(self):
        default = engine.default_config()["spot"]
        self.assertEqual(engine.parse_spot_ini("[bf1bot]\nenable_auto_spot=1\n"), default)
        self.assertEqual(engine.parse_spot_ini(""), default | {"enable_auto_spot": False})
        self.assertEqual(engine.parse_spot_ini("""
[BF1Bot]
enable_auto_spot = 1
spot_infantry_range_m = -5
spot_vehicle_range_m = 999 ; too high
spot_aa_range_m = garbage
spot_bot_cooldown_ms = 999
spot_target_cooldown_ms = 999999999999999999
"""), default | {"spot_infantry_range_m": 30, "spot_vehicle_range_m": 800,
                 "spot_bot_cooldown_ms": 1000, "spot_target_cooldown_ms": 30000})
        custom = default | {"enable_auto_spot": False, "spot_infantry_range_m": 342,
                            "spot_vehicle_range_m": 798, "spot_aa_range_m": 123,
                            "spot_bot_cooldown_ms": 30000, "spot_target_cooldown_ms": 1000}
        self.assertEqual(engine.parse_spot_ini(engine.format_spot_ini(custom)), custom)

    def test_mod_config_preserves_comments_encoding_and_unrecognized_sections(self):
        old = "\ufeff; intro\r\n BoTs = 90  # count\r\nmode = 'Conquest0' ; mode\r\nopaque?\r\n[Bots]\r\nSupport=off\r\nCustom=1\r\n[Other]\r\nbots=17"
        value = engine.parse_mod_config(old)
        self.assertEqual(value["bots"], 90)
        self.assertIs(value["bots_switches"]["Support"], False)
        value.update(bots=255, mode="Frontlines0")
        value["bots_switches"].update(Support=True, Aircraft=False)
        expected = old.replace("90", "255").replace("'Conquest0'", "'Frontlines0'").replace(
            "Support=off", "Support=1").replace("[Other]", "Aircraft=0\r\n[Other]")
        actual = engine.update_mod_config(old, value)
        self.assertEqual(actual, expected)
        self.assertEqual(engine.parse_mod_config(actual), value)
        self.assertEqual(engine.update_mod_config(old, {}), old)
        raw = b"\xff\xfe" + old[1:].encode("utf-16-le")
        self.assertEqual(engine._mod_update_bytes(raw, value), b"\xff\xfe" + expected[1:].encode("utf-16-le"))
        bad = {"mod_config": {"bots": 256}}
        self.assertFalse(engine.preview_config(bad)["valid"])


class GameDirectoryTests(unittest.TestCase):
    def test_deploy_inspect_rollback_and_do_not_modify_protected_files(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            protected = {name: f"protected {name}".encode() for name in
                         ("BF1OFFLINE.exe", "bf1bot.dll", "2042LSX.dll", "navigation.bf1pack")}
            prior = {engine.PATCH_FILE: b"previous patches\r\n", engine.SPOT_FILE: b"[BF1Bot]\r\n",
                     engine.MOD_FILE: b"\xef\xbb\xbf; original\r\nbots=33\r\nuntouched=\xfe\r\n",
                     engine.PROXY_FILE: b"previous proxy"}
            for name, data in (prior | protected).items():
                (root / name).write_bytes(data)
            proxy = root / "build"
            proxy.mkdir()
            (proxy / engine.PROXY_FILE).write_bytes(b"new proxy")
            fixture_logs(root)
            config = {"mod_config": {"bots": 99, "mode": "Rush0"}}
            with patch.object(engine, "PROXY", proxy):
                result = engine.deploy_to_game_dir(config, root, {"copy_proxy_dll": True, "write_mod_config": True})
            self.assertEqual(set(result["written"]), set(prior))
            self.assertEqual((root / engine.PROXY_FILE).read_bytes(), b"new proxy")
            updated = (root / engine.MOD_FILE).read_bytes()
            self.assertIn(b"bots=99\r\n", updated)
            self.assertIn(b"untouched=\xfe\r\n", updated)
            state = engine.inspect_game_dir(root)
            self.assertEqual(state["patch_log"]["watchdog"]["applied"], 96)
            self.assertEqual(state["runtime_logs"][0]["pid"], 42)
            self.assertEqual(state["backups"], engine.list_backups(root))
            backup = root / engine.BACKUP_ROOT / result["backup_id"]
            for name, data in prior.items():
                self.assertEqual((backup / name).read_bytes(), data)
            engine.rollback_backup(root, result["backup_id"])
            for name, data in (prior | protected).items():
                self.assertEqual((root / name).read_bytes(), data)

    def test_deploy_absent_files_invalid_config_and_partial_failure(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            with self.assertRaises(engine.ConfigError):
                engine.deploy_to_game_dir({"modules": {"grenades": {"min_targets": 5}}}, root)
            self.assertEqual(list(root.iterdir()), [])
            result = engine.deploy_to_game_dir({}, root)
            self.assertFalse((root / engine.MOD_FILE).exists())
            with self.assertRaises(engine.ConfigError):
                engine.rollback_backup(root, "../etc")
            engine.rollback_backup(root, result["backup_id"])
            self.assertFalse((root / engine.PATCH_FILE).exists())
            self.assertFalse((root / engine.SPOT_FILE).exists())
            original_write = engine._atomic_write

            def fail_once(path, data):
                if path == root / engine.SPOT_FILE:
                    raise PermissionError("test write failure")
                original_write(path, data)

            prior = b"previous patch file"
            (root / engine.PATCH_FILE).write_bytes(prior)
            with patch.object(engine, "_atomic_write", side_effect=fail_once):
                with self.assertRaisesRegex(engine.ConfigError, "backup available"):
                    engine.deploy_to_game_dir({}, root, {"write_mod_config": True})
            self.assertEqual((root / engine.PATCH_FILE).read_bytes(), prior)
            self.assertFalse((root / engine.MOD_FILE).exists())
            self.assertEqual(len(engine.list_backups(root)), 2)

    def test_deploy_explicit_creation_and_rollback(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            result = engine.deploy_to_game_dir({"mod_config": {"bots": 16}}, root, {"write_mod_config": True})
            self.assertEqual((root / engine.MOD_FILE).read_bytes(), b"bots=16\n")
            rolled = engine.rollback_backup(root, result["backup_id"])
            self.assertEqual(set(rolled["removed"]), {engine.PATCH_FILE, engine.SPOT_FILE, engine.MOD_FILE})
            self.assertFalse((root / engine.MOD_FILE).exists())

    def test_partial_patch_log_without_attach(self):
        with tempfile.TemporaryDirectory() as temp:
            path = Path(temp) / engine.LOG_FILE
            write_text(path, "[12:00:00.000 pid=43] spot_stats total=1 infantry=0 vehicle=0 aa=1\n")
            latest = engine.read_patch_log(path)
            self.assertEqual(latest["pid"], 43)
            self.assertIsNone(latest["version"])
            self.assertEqual(latest["spot_stats"]["aa"], 1)

    def test_runtime_dashboard_and_pid_association(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            path = fixture_logs(root)
            result = engine.analyze_runtime_log(root)
            self.assertEqual(result, engine.analyze_runtime_log(path))
            self.assertEqual(result["pid"], 42)
            self.assertEqual(result["patch_log"]["version"], "v3.3")
            self.assertEqual(result["patch_log"]["patch_summary"], {"ok": 97, "fail": 0, "skipped": 0})
            self.assertEqual(result["patch_log"]["spot_hooks"]["watchdog"], {"intact": 3, "total": 3})
            self.assertTrue(result["patch_log"]["spot_engine"].startswith("ready"))
            self.assertEqual(len(result["patch_log"]["reverted"]), 1)
            self.assertEqual(result["spot_stats"], {"total": 7, "infantry": 4, "vehicle": 2, "aa": 1})
            self.assertEqual(len(result["patch_log"]["spot_stats_samples"]), 2)
            self.assertEqual(result["spot_config"], {"inf": 230, "veh": 650, "aa": 400, "bot_cd": 3500, "target_cd": 5500})
            metrics = result["metrics"]
            self.assertEqual(metrics["active_minutes"], 1.0)
            self.assertEqual(metrics["effective_bots"], [72])
            self.assertEqual(metrics["events"]["heal"], {"count": 1, "per_minute": 1.0})
            self.assertEqual(metrics["telemetry"]["mortar_limit_1"], 1)
            self.assertEqual(metrics["movement"]["phases"][0]["changed_goals"], 1)
            self.assertEqual(metrics["deployment"]["front_distance_m"]["median"], 32.5)
            self.assertIn(path.name, result["report"])


class HTTPTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        root = Path(self.temp.name)
        self.game_dir = root / "game"
        self.game_dir.mkdir()
        self.static = root / "static"
        self.static.mkdir()
        self.state_path = root / ".gui_state.json"
        write_text(self.static / "index.html", "Smoke test fixture")
        write_text(root / "private.txt", "outside static root")
        presets = root / "presets"
        shutil.copytree(engine.PRESETS, presets, ignore=shutil.ignore_patterns("user"))
        self.addCleanup(patch.stopall)
        patch.object(engine, "PRESETS", presets).start()
        self.httpd = server.create_server(0, static_root=self.static, state_path=self.state_path)
        self.addCleanup(self.httpd.server_close)
        self.thread = threading.Thread(target=self.httpd.serve_forever, kwargs={"poll_interval": 0.01}, daemon=True)
        self.thread.start()
        self.addCleanup(self.stop_server)

    def stop_server(self):
        self.httpd.shutdown()
        self.thread.join(timeout=5)

    def request(self, method, path, body=None, *, headers=None, status=200):
        hdr = {} if headers is None else headers.copy()
        raw = None
        if body is not None:
            raw = json.dumps(body).encode("utf-8")
            hdr.setdefault("Content-Type", "application/json")
        with closing(http.client.HTTPConnection(*self.httpd.server_address, timeout=10)) as connection:
            connection.request(method, path, body=raw, headers=hdr)
            response = connection.getresponse()
            content = response.read()
            self.assertEqual(response.status, status, content)
            return json.loads(content) if response.getheader("Content-Type").startswith("application/json") else content

    def test_live_routes_mutations_and_path_traversal(self):
        self.assertEqual(self.httpd.server_address[0], "127.0.0.1")
        self.assertEqual(self.request("GET", "/"), b"Smoke test fixture")
        schema = self.request("GET", "/api/schema")
        self.assertEqual(schema["baseline_rows"], 97)
        self.assertEqual(schema["default_config"], engine.default_config())
        self.assertIsNone(self.request("GET", "/api/state")["game_dir"])
        self.assertEqual(len(self.request("GET", "/api/presets")["presets"]), 4)
        item = self.request("POST", "/api/presets", {"name": "测试", "description": "Custom", "config": {}}, status=201)
        self.assertFalse(item["builtin"])
        self.assertEqual(len(self.request("GET", "/api/presets")["presets"]), 5)
        self.request("DELETE", f"/api/presets/{item['id']}")
        self.request("DELETE", "/api/presets/v33_default", status=400)
        preview = self.request("POST", "/api/preview", {"config": {}})
        self.assertEqual(preview["row_count"], 97)
        invalid = self.request("POST", "/api/preview", {"config": {"spot": {"spot_aa_range_m": 0}}})
        self.assertFalse(invalid["valid"])
        game = {"game_dir": str(self.game_dir)}
        info = self.request("POST", "/api/game-dir/inspect", game)
        self.assertFalse(info["files"][engine.PATCH_FILE]["exists"])
        self.assertEqual(self.request("GET", "/api/state")["game_dir"], str(self.game_dir))
        self.assertEqual(engine.read_json(self.state_path), game)
        deploy = self.request("POST", "/api/game-dir/deploy", game | {"config": {}})
        self.assertEqual(deploy["row_count"], 97)
        self.assertEqual(self.request("POST", "/api/game-dir/load", game)["config"], engine.default_config())
        fixture_logs(self.game_dir)
        self.assertEqual(self.request("POST", "/api/logs/verify", game)["spot_stats"]["total"], 7)
        self.assertIn("gcc_available", self.request("POST", "/api/proxy/status"))
        self.request("POST", "/api/game-dir/rollback", game | {"backup_id": deploy["backup_id"]})
        self.assertFalse((self.game_dir / engine.PATCH_FILE).exists())
        for path in ("/../private.txt", "/%2e%2e/private.txt", "/%2e%2e%5cprivate.txt", "//private.txt", "/C%3A/private.txt"):
            with self.subTest(path=path):
                self.request("GET", path, status=403)
        self.request("GET", "/api/schema", headers={"Host": "rebind.invalid"}, status=403)
        self.request("POST", "/api/preview", {"config": {}}, headers={"Origin": "http://outside.invalid"}, status=403)

    def test_busy_port_falls_back_and_saved_state_reloads(self):
        self.request("POST", "/api/game-dir/inspect", {"game_dir": str(self.game_dir)})
        with server.create_server(self.httpd.server_address[1], state_path=self.state_path) as second:
            self.assertNotEqual(second.server_address[1], self.httpd.server_address[1])
            self.assertEqual(second.game_dir, str(self.game_dir))
        with server.create_server(0, state_path=self.state_path, game_dir=self.static) as overridden:
            self.assertEqual(overridden.game_dir, str(self.static))
            self.assertEqual(engine.read_json(self.state_path), {"game_dir": str(self.static)})


if __name__ == "__main__":
    unittest.main()
