import random
from typing import Literal

from CApi import *

resource_rates = [0.1, 0.3, 0.5, 0.8, 1, 1.5, 2, 3, 5, 8, 100]

veins_point_limits = {
        "galaxy": {
            "铁": 40000,
            "铜": 40000,
            "硅": 20000,
            "钛": 35000,
            "石": 25000,
            "煤": 8000,
            "油": 500,
            "可燃冰": 8000,
            "金伯利": 5000,
            "分形硅": 1700,
            "有机晶体": 1500,
            "光栅石": 3500,
            "刺笋结晶": 2800,
            "单极磁石": 400
        },
        "star": {
            "铁": 800,
            "铜": 800,
            "硅": 400,
            "钛": 700,
            "石": 500,
            "煤": 160,
            "油": 10,
            "可燃冰": 160,
            "金伯利": 100,
            "分形硅": 34,
            "有机晶体": 30,
            "光栅石": 70,
            "刺笋结晶": 56,
            "单极磁石": 200
        },
        "planet": {
            "铁": 300,
            "铜": 300,
            "硅": 200,
            "钛": 200,
            "石": 150,
            "煤": 150,
            "油": 30,
            "可燃冰": 150,
            "金伯利": 150,
            "分形硅": 100,
            "有机晶体": 150,
            "光栅石": 200,
            "刺笋结晶": 200,
            "单极磁石": 200
        }
    }

veins_amount_limits = {
        "galaxy": {
            "铁": 10 * (10 ** 9),
            "铜": 12 * (10 ** 9),
            "硅": 6 * (10 ** 9),
            "钛": 10 * (10 ** 9),
            "石": 8 * (10 ** 9),
            "煤": 2 * (10 ** 9),
            "油": 150 * (10 ** 6),
            "可燃冰": 2.5 * (10 ** 9),
            "金伯利": 1.4 * (10 ** 9),
            "分形硅": 450 * (10 ** 6),
            "有机晶体": 400 * (10 ** 6),
            "光栅石": 1 * (10 ** 9),
            "刺笋结晶": 600 * (10 ** 6),
            "单极磁石": 80 * (10 ** 6)
        },
        "star": {
            "铁": 10 * (10 ** 7),
            "铜": 12 * (10 ** 7),
            "硅": 6 * (10 ** 7),
            "钛": 10 * (10 ** 7),
            "石": 8 * (10 ** 7),
            "煤": 2 * (10 ** 7),
            "油": 150 * (10 ** 4),
            "可燃冰": 2.5 * (10 ** 7),
            "金伯利": 1.4 * (10 ** 7),
            "分形硅": 450 * (10 ** 4),
            "有机晶体": 400 * (10 ** 4),
            "光栅石": 1 * (10 ** 7),
            "刺笋结晶": 600 * (10 ** 4),
            "单极磁石": 80 * (10 ** 4)
        },
        "planet": {
            "铁": 10 * (10 ** 6),
            "铜": 12 * (10 ** 6),
            "硅": 6 * (10 ** 6),
            "钛": 10 * (10 ** 6),
            "石": 8 * (10 ** 6),
            "煤": 2 * (10 ** 6),
            "油": 150 * (10 ** 3),
            "可燃冰": 2.5 * (10 ** 6),
            "金伯利": 1.4 * (10 ** 6),
            "分形硅": 450 * (10 ** 3),
            "有机晶体": 400 * (10 ** 3),
            "光栅石": 1 * (10 ** 6),
            "刺笋结晶": 600 * (10 ** 3),
            "单极磁石": 40 * (10 ** 6)
        }
    }

def get_dark_fog_condition():
    # 前几个非出生星系的黑雾数量通常较少，按单个星系取样，避免在 64 星中几乎总能找到匹配。
    star_index = random.randint(1, 3)
    value = {"start_index": star_index, "end_index": star_index + 1}
    target = random.choice(["star_base", "star_nest", "planet_base"])
    if target == "planet_base":
        planet_index = random.randint(0, 1)
        limits = {"start_index": planet_index, "end_index": planet_index + 1}
        value["planets"] = [limits]
    else:
        limits = value

    count = "nest_num" if target == "star_nest" else "base_num"
    upper = 1 if count == "nest_num" else random.randint(2, 5)
    minimum, maximum = random.choice([(0, 0), (1, 255), (1, upper)])
    limits[f"min_{count}"] = minimum
    limits[f"max_{count}"] = maximum
    return {"type": "恒星", "value": value}


def get_planet_condition(resource_index: int, need_veins: bool, quick: bool):
    planet_condition = {}
    planet_condition["satisfy_num"] = random.randint(1, 3)
    if not need_veins:
        if random.random() < 0.1 and planet_condition["satisfy_num"] <= 2:
            planet_condition["dsp_level"] = dsp_level_c[0]
        elif random.random() < 0.1 and planet_condition["satisfy_num"] <= 1:
            planet_condition["dsp_level"] = dsp_level_c[1]
        if random.random() < 0.8:
            planet_condition["type"] = random.sample(planet_types_c, k=random.randint(8, 12))
        if random.random() < 0.2:
            planet_condition["liquid"] = random.choice(liquid_types_c)
            if planet_condition["liquid"] == "硫酸" and "type" in planet_condition:
                planet_condition["type"].append("火山灰")
        if random.random() < 0.1:
            planet_condition["singularity"] = random.sample(singularity_c, k=random.randint(1, 2))
    if random.random() < 0.1:
        planet_condition["moons"] = [get_planet_condition(resource_index, need_veins, quick) for _ in range(random.randint(1, 2))]
    if need_veins and "moons" not in planet_condition:
        veins_point_condition, veins_amount_condition = get_veins_condition("planet", resource_index, quick)
        planet_condition["veins_point"] = veins_point_condition
        if resource_rate_c[resource_index] != "无限" and random.random() < 0.5:
            planet_condition["veins_amount"] = veins_amount_condition
    return planet_condition

def get_star_condition(resource_index: int, need_veins: bool, quick: bool):
    star_condition = {}
    star_condition["satisfy_num"] = random.randint(1, 3)
    if not need_veins:
        if random.random() < 0.8:
            star_condition["type"] = random.sample(star_types_c, k=random.randint(6, 8))
        if random.random() < 0.3:
            star_condition["distance"] = random.uniform(0, 100)
        if random.random() < 0.3:
            star_condition["dyson_lumino"] = random.uniform(0, 2.4)
        if random.random() < 0.5 or len(star_condition) == 1:
            star_condition["planets"] = [get_planet_condition(resource_index, need_veins, quick) for _ in range(random.randint(1, 2))]
    if need_veins:
        veins_point_condition, veins_amount_condition = get_veins_condition("star", resource_index, quick)
        star_condition["veins_point"] = veins_point_condition
        if resource_rate_c[resource_index] != "无限" and random.random() < 0.5:
            star_condition["veins_amount"] = veins_amount_condition
    return star_condition

def get_bond_condition(resource_index: int, need_veins: bool, quick: bool):
    bond_condition = {}
    bond_condition["satisfy_num"] = random.randint(1, 10)
    bond_condition["distance"] = random.uniform(0, 100)
    for key in ("con1", "con2"):
        if random.random() < 0.5:
            bond_condition[key] = {"type": "星球", "value": get_planet_condition(resource_index, need_veins, quick)}
        else:
            bond_condition[key] = {"type": "恒星", "value": get_star_condition(resource_index, need_veins, quick)}
    return bond_condition


def get_leaf_condition(resource_index: int, need_veins: bool, quick: bool):
    condition_type = random.choice(["矿物", "恒星", "星球", "绑定"] if need_veins else ["恒星", "星球", "绑定"])
    if condition_type == "矿物":
        points, amounts = get_veins_condition("galaxy", resource_index, quick)
        value = {"veins_point": points}
        if resource_rate_c[resource_index] != "无限" and random.random() < 0.5:
            value["veins_amount"] = amounts
    else:
        factory = {"恒星": get_star_condition, "星球": get_planet_condition, "绑定": get_bond_condition}[condition_type]
        value = factory(resource_index, need_veins, quick)
    return {"type": condition_type, "value": value}


def get_galaxy_condition(resource_index: int, need_veins: bool, quick: bool, depth: int = 0):
    # 根节点必为逻辑节点；最多三层逻辑，限制矿物生成和绑定匹配的测试规模。
    if depth == 0 and random.random() < 0.8:
        # 多数原始叶子在 64 星下几乎恒真。与附近稀有恒星条件组合，
        # 增加命中率落入预筛 1%~20% 区间的机会；保留 20% 的任意根逻辑。
        star_types, min_distance, max_distance = random.choice([
            (["O型恒星"], 7, 11),
            (["B型蓝巨星", "O型蓝巨星"], 7, 11),
            (["白矮星"], 7, 11),
            (["中子星"], 10, 15),
            (["黑洞"], 10, 15),
        ])
        nearby_star = {"type": "恒星", "value": {
            "type": star_types, "distance": random.uniform(min_distance, max_distance),
        }}
        children = [nearby_star, get_galaxy_condition(resource_index, need_veins, quick, depth + 1)]
        random.shuffle(children)
        return {"type": "逻辑", "value": {"satisfy_num": 2, "children": children}}
    # 空逻辑仍可用作子条件，单独作为根时会命中全部样本。
    operation = random.choices(["all", "any", "at_least", "not", "empty"], weights=[3, 3, 2, 2, 0.5 if depth else 0], k=1)[0]
    child_num = 0 if operation == "empty" else 1 if operation == "not" else random.randint(2, 3)
    if operation == "at_least":
        child_num = 3  # 至少满足两项，区别于 AND 和 OR。
    children = []
    for _ in range(child_num):
        if depth < 2 and random.random() < 0.35:
            child = get_galaxy_condition(resource_index, need_veins, quick, depth + 1)
        else:
            child = get_leaf_condition(resource_index, need_veins, quick)
        children.append(child)
    satisfy_num = {"all": child_num, "any": 1, "at_least": 2, "not": 0, "empty": 0}[operation]
    return {"type": "逻辑", "value": {"satisfy_num": satisfy_num, "children": children}}


def get_veins_condition(satro_type: Literal["galaxy", "star", "planet"], resource_index: int, quick: bool):
    point_rate = random.uniform(0.1, 0.7 if quick else 0.6)
    amount_rate = random.uniform(0.1, 0.7 if quick else 0.5)
    resource_rate = resource_rates[resource_index]
    vein_names = random.sample(vein_names_c, k=random.randint(1, 2))

    veins_point_limit = veins_point_limits[satro_type]
    veins_point_limit = {key: veins_point_limit[key] for key in vein_names}
    veins_point_condition = {vein: int(limit*point_rate) for vein, limit in veins_point_limit.items()}

    veins_amount_limit = veins_amount_limits[satro_type]
    veins_amount_limit = {key: veins_amount_limit[key] for key in vein_names}
    veins_amount_condition = {vein: int(limit*amount_rate*resource_rate) for vein, limit in veins_amount_limit.items()}
    return veins_point_condition, veins_amount_condition

def get_random_debug_condition(need_veins: bool | None = None, quick: bool | None = None, dark_fog: bool = False):
    if need_veins is None:
        need_veins = random.random() < 0.3
    if quick is None:
        quick = random.choice([True, False]) if need_veins else True
    resource_index = random.randint(0, len(resource_rate_c)-1)
    # 两端均包含；正式搜索按实测耗时扩展，预留连续种子空间。
    start_seed = random.randint(0, 99999999 - 1999999)
    seeds = (start_seed, start_seed + 99)
    galaxy_condition = get_dark_fog_condition() if dark_fog else get_galaxy_condition(resource_index, need_veins, quick)
    return galaxy_condition, seeds, (64, 64), resource_index, quick

__all__ = ["get_random_debug_condition"]
