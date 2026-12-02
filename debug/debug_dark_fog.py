"""黑雾筛选离线回归：从仓库根目录运行 python debug/debug_dark_fog.py。"""
import sys
import unittest
from pathlib import Path
from time import monotonic, sleep

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from CApi import (
    CheckBatchManager, CheckPreciseManager, ConditionManager, SeedManager, SeedStructSimple,
    check_seed_c, change_condition_legal,
)


def star(settings=(True, 4, 0, 4, 2), **value):
    return change_condition_legal({"type": "恒星", "value": value, "dark_fog": settings})


def results(manager):
    manager.run()
    try:
        deadline = monotonic() + 60
        while manager.is_running():
            if monotonic() >= deadline:
                raise TimeoutError("搜索任务未能结束")
            sleep(0.01)
        return sorted((row.seed_id, row.star_num) for row in manager.get_results())
    finally:
        manager.shutdown()


class DarkFogSearchTest(unittest.TestCase):
    def matches(self, condition, seed=42, quick=True):
        return check_seed_c(SeedStructSimple(seed, 32, 4), ConditionManager(condition), quick)

    def test_count_conditions_match_the_same_body(self):
        for quick in (True, False):
            def matches(**planet):
                return self.matches(star(distance=0, hives=(1, 1), planets=[planet]), quick=quick)

            self.assertTrue(matches(type=["干旱荒漠"], bases=(2, 2)))
            self.assertTrue(matches(type=["干旱荒漠"], bases=(2, -1)))
            self.assertFalse(matches(type=["干旱荒漠"], bases=(-1, 1)))
            self.assertFalse(matches(type=["地中海"], bases=(2, 2)))
            self.assertTrue(matches(type=["气态巨星", "高产气巨", "冰巨星"], bases=(0, 0),
                                    moons=[{"type": ["地中海"], "bases": (1, 1)}]))

    def test_game_settings_change_counts(self):
        self.assertTrue(self.matches(star(settings=(False, 4, 0, 4, 2), distance=0,
                                          hives=(0, 0), planets=[{"type": ["地中海"], "bases": (0, 0)}])))
        self.assertTrue(self.matches(star(settings=(True, 6, 4, 0, 0), hives=(1, -1),
                                          planets=[{"bases": (0, 0)}])))
        # 40 号种子最高占领/密度、25% 生长速度下，黑洞尝试 36 个落点，实际生成 35 座基地。
        for count, expected in [(35, True), (36, False)]:
            condition = star(settings=(True, 6, 4, 6, 0), type=["黑洞"], hives=(6, 6),
                             planets=[{"bases": (count, count)}])
            self.assertEqual(self.matches(condition, seed=40), expected)

    def test_range_and_imported_search(self):
        cond = star(distance=0, hives=(1, 1), planets=[{"type": ["熔岩"], "bases": (2, 2)}])
        expected = [(41, 32), (46, 32)]
        self.assertEqual(results(CheckBatchManager(40, 48, 32, 33, 4, cond, True, 2)), expected)
        imported = SeedManager()
        for seed in range(40, 48):
            imported.add_seed(seed, 32)
        self.assertEqual(results(CheckPreciseManager(imported, 4, cond, False, 2)), expected)

    def test_old_index_keys_no_longer_filter(self):
        # 旧增强版的两个字段不再限制结果，也不会覆盖仍有效的数量条件。
        condition = star(distance=0, star_number=33, hives=(1, 1),
                         planets=[{"planet_number": 6, "type": ["干旱荒漠"], "bases": (2, 2)}])
        self.assertTrue(self.matches(condition))
        condition["value"]["planets"][0]["bases"] = (0, 0)
        self.assertFalse(self.matches(condition))


if __name__ == "__main__":
    unittest.main(verbosity=2)
