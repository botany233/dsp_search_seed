import os
import sys
import json
import random
sys.path.append(os.path.dirname(os.path.dirname(__file__)))
from copy import deepcopy
from time import perf_counter, sleep

from CApi import *
from debug_random_condition import get_random_debug_condition

cur_dir = os.path.dirname(__file__)
DARK_FOG_SETTINGS = (True, 4, 0, 4, 2)  # 与 benchmark_condition.py 的黑雾设置一致

def prepare_random_search(cpu_thread: int):
    # 每轮先选模式，防止预筛把标准矿物条件全部挤掉。
    need_veins, quick, dark_fog = random.choices([
        (False, True, False), (True, True, False), (True, False, False), (False, True, True),
    ], weights=[15, 30, 30, 25], k=1)[0]
    combat_settings = DARK_FOG_SETTINGS if dark_fog else ()
    for attempt in range(1, 101):
        raw, seeds, star_nums, resource_index, quick = get_random_debug_condition(need_veins, quick, dark_fog)
        seed = SeedStruct(seeds[0], star_nums[0], resource_index, *combat_settings)
        condition = change_condition_legal(deepcopy(raw))
        flag = perf_counter()
        results = check_seeds_py(seed, seeds, star_nums, condition, quick, cpu_thread)
        elapsed = perf_counter() - flag
        # 仅用Python参考实现预筛，不依赖待校验的C++搜索结果。
        sample_num = (seeds[1] - seeds[0] + 1) * (star_nums[1] - star_nums[0] + 1)
        misses = sample_num - len(results)
        if 0.01 <= misses / sample_num <= 0.2:
            # 命中率过高时复用未命中的样本，并覆盖 NOT 条件。
            raw = {"type": "逻辑", "value": {"satisfy_num": 0, "children": [raw]}}
            condition = change_condition_legal(deepcopy(raw))
            hits = set(results)
            results = [(seed_id, star_num)
                       for seed_id in range(seeds[0], seeds[1] + 1)
                       for star_num in range(star_nums[0], star_nums[1] + 1)
                       if (seed_id, star_num) not in hits]
        if 0.01 <= len(results) / sample_num <= 0.2:
            print(f"预筛第{attempt}次选中条件，样本命中{len(results)}/{sample_num}")
            break
    else:
        raise RuntimeError("连续100个条件未获得1%~20%的样本命中率，请检查条件生成范围")

    # 预筛结果计入本轮搜索。每批目标5秒，逐批根据实测速度调整。
    py_time = elapsed
    end_seed = seeds[1]
    batch_size = seeds[1] - seeds[0] + 1
    while py_time < 30 and end_seed < 99999999 and end_seed - seeds[0] < 100000:
        batch_seconds = min(5, 35 - py_time)
        batch_size = max(1, min(int(batch_size * batch_seconds / max(elapsed, 0.001)), batch_size * 4, 100000, 99999999 - end_seed))
        batch_seeds = (end_seed + 1, end_seed + batch_size)
        flag = perf_counter()
        results.extend(check_seeds_py(seed, batch_seeds, star_nums, condition, quick, cpu_thread))
        elapsed = perf_counter() - flag
        py_time += elapsed
        end_seed = batch_seeds[1]
    return raw, (seeds[0], end_seed), star_nums, seed, combat_settings, quick, results, py_time


def main(test_num: int, test_second: int, load_condition: bool = False):
    cpu_thread = 20
    set_device_id_c(-1) #现在搜索已经不需要gpu了，直接禁用

    global_tag = perf_counter()
    for test_index in range(test_num):
        if load_condition:
            with open(os.path.join(cur_dir, f"debug_random_condition.json"), "r", encoding="utf-8") as f:
                condition_data = json.load(f)
                galaxy_condition_raw = condition_data["condition"]
                seeds = condition_data["seeds"]
                star_nums = condition_data["star_nums"]
                resource_index = condition_data["resource_index"]
                combat_settings = condition_data.get("combat_settings", ())
                quick = condition_data["quick"]
            seed = SeedStruct(seeds[0], star_nums[0], resource_index, *combat_settings)
            galaxy_condition = change_condition_legal(deepcopy(galaxy_condition_raw))
            flag = perf_counter()
            py_results = check_seeds_py(seed, seeds, star_nums, galaxy_condition, quick, cpu_thread)
            py_time = perf_counter() - flag
        else:
            galaxy_condition_raw, seeds, star_nums, seed, combat_settings, quick, py_results, py_time = prepare_random_search(cpu_thread)
            galaxy_condition = change_condition_legal(deepcopy(galaxy_condition_raw))
        resource_index = seed.resource_index
        total = seeds[1] - seeds[0] + 1
        print(f"搜索范围: {seeds}，64星，{resource_rate_c[resource_index]}，{'快速' if quick else '标准'}，Python命中率{len(py_results) / total:.2%}")

        for i in range(3):
            flag = perf_counter()
            check_batch_manager = CheckBatchManager(seeds[0], seeds[1]+1, star_nums[0], star_nums[1]+1, seed, galaxy_condition, quick, cpu_thread)
            check_batch_manager.run()
            while check_batch_manager.is_running():
                sleep(0.1)
            c_results = [(i.seed_id, i.star_num) for i in check_batch_manager.get_results()]
            c_results = sorted(c_results, key=lambda x: x[0] * 33 + x[1])
            c_time = perf_counter() - flag
            if py_results != c_results or c_time < py_time * 2:
                break
            print(f"c搜索超时，开始第{i}次重试！py用时{py_time:.2f}s, c用时{c_time:.2f}s")

        if py_results == c_results and c_time < py_time * 2:
            print(f"测试{test_index+1}通过！py用时{py_time:.2f}s, c用时{c_time:.2f}s, 找到{len(py_results)}个种子")
            # print(galaxy_condition_raw)
        else:
            print(f"测试{test_index+1}失败！py用时{py_time:.2f}s, c用时{c_time:.2f}s")
            print(f"py找到{len(py_results)}个种子, c找到{len(c_results)}个种子")
            print(f"搜索范围: {seeds}-{star_nums}-{resource_rate_c[resource_index]}-{"快速" if quick else "标准"}")
            with open(os.path.join(cur_dir, f"debug_random_condition.json"), "w", encoding="utf-8") as f:
                json.dump({
                    "condition": galaxy_condition_raw,
                    "seeds": seeds,
                    "star_nums": star_nums,
                    "resource_index": resource_index,
                    "combat_settings": combat_settings,
                    "quick": quick
                }, f, ensure_ascii=False, indent=4)
            break

        if load_condition:
            break
        if perf_counter() - global_tag > test_second:
            print(f"测试时间超过{test_second}秒，提前结束")
            break

if __name__ == "__main__":
    # 小规模测试10次就行，大规模一般1000
    main(1000, 3600*6, os.path.exists(os.path.join(cur_dir, "debug_random_condition.json")))
