"""启动选项（凡尔登末区出生点修正）测试。"""
import json
import shutil
import sys
import unittest
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT))

from gui import engine  # noqa: E402


def write_profile(game, name, mods, *, layout=True):
    patch = game / "ModData" / name / "Patch"
    patch.mkdir(parents=True, exist_ok=True)
    (patch.parent / "Data").mkdir(exist_ok=True)
    if layout:
        (patch / "layout.toc").write_bytes(b"layout")
    else:
        (patch / "layout.toc").unlink(missing_ok=True)
    (patch / "mods.json").write_text(json.dumps([{"name": m} for m in mods]), encoding="utf-8")


def main():
    root = Path(tempfile.mkdtemp(prefix="bf1bot-launch-"))
    try:
        game = root / "game"
        game.mkdir()
        # 关闭时恒为空参数
        assert engine.launch_args(game, frontline=False) == ""
        # 开启但方案缺失：给出可操作的报错
        status = engine.frontline_profile(game)
        assert not status["ready"] and "BF1Bot-Frontline" in status["reason"], status
        try:
            engine.launch_args(game, frontline=True)
        except engine.ConfigError as exc:
            assert "BF1-Verdun-Frontline.fbmod" in str(exc), str(exc)
            print("missing scheme rejected with guidance")
        else:
            raise AssertionError("missing scheme must raise")
        # 方案里有但不含出生点修正
        write_profile(game, "BF1Bot-Frontline", ["BF1 Bot Elite Deployment"])
        assert not engine.frontline_profile(game)["ready"]
        print("scheme without the spawn fix is not selected")
        # 正常方案
        write_profile(game, "BF1Bot-Frontline", [engine.FRONTLINE_MOD])
        status = engine.frontline_profile(game)
        assert status["ready"], status
        args = engine.launch_args(game, frontline=True)
        assert args == '-dataPath "ModData/BF1Bot-Frontline"', args
        print("ready scheme -> " + args)
        # 缺 layout.toc 不算就绪
        write_profile(game, "BF1Bot-Frontline", [engine.FRONTLINE_MOD], layout=False)
        assert not engine.frontline_profile(game)["ready"]
        print("missing layout.toc is not ready")
        # 已部署的精英开关关闭时，自动启动不选择资源。
        assert engine.elite_launch_args(game) == ""
        print("PASS launch options")
    finally:
        shutil.rmtree(root, ignore_errors=True)


class LaunchOptionsTests(unittest.TestCase):
    def test_frontline_and_original_resources(self):
        main()


if __name__ == "__main__":
    unittest.main()
