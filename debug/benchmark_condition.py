from CApi import SeedStruct

default_seed_sample = SeedStruct(0, 0, 0, True, 4, 0, 4, 2)

def benchmark_condition_level_1():
    star_1 = {"type": "恒星", "value": {"type": ["B型蓝巨星", "O型蓝巨星"], "satisfy_num": 3}}
    star_2 = {"type": "恒星", "value": {"type": ["O型蓝巨星"], "satisfy_num": 2}}
    star_3 = {"type": "恒星", "value": {"max_nest_num": 0, "satisfy_num": 20}}
    star_4 = {"type": "恒星", "value": {"max_nest_num": 1, "satisfy_num": 40}}
    condition = {"type": "逻辑", "value": {"children": [star_1, star_2, star_3, star_4], "satisfy_num": 3}}
    return default_seed_sample, condition, (0, 49999999), (64, 64), True


def benchmark_condition_level_2():
    planet_1 = {"type": "星球", "value": {"type": "水世界", "max_base_num": 5, "satisfy_num": 5}}
    planet_2 = {"type": "星球", "value": {
        "type": ["高产气巨", "气态巨星"], "satisfy_num": 2, "singularity": "多卫星",
        "moons": [{"satisfy_num": 3}],
    }}
    star = {"type": "恒星", "value": {"type": ["B型蓝巨星", "O型蓝巨星"], "satisfy_num": 3}}
    condition = {"type": "逻辑", "value": {"children": [planet_1, planet_2, star], "satisfy_num": 2}}
    return default_seed_sample, condition, (0, 4999999), (64, 64), True


def benchmark_condition_level_3_quick():
    condition = {"type": "矿物", "value": {"veins_point": {"单极磁石": 250, "油": 250}}}
    return default_seed_sample, condition, (0, 2999999), (64, 64), True


def benchmark_condition_level_3_standard():
    condition = {"type": "矿物", "value": {"veins_point": {"单极磁石": 250, "油": 250}}}
    return default_seed_sample, condition, (0, 1999999), (64, 64), False


def benchmark_condition_level_4():
    condition = {"type": "矿物", "value": {"veins_point": {"铁": 30000, "铜": 30000}}}
    return default_seed_sample, condition, (0, 9999), (64, 64), False


def benchmark_condition_better_birthstar():
    moon_1 = {"type": "地中海"}
    moon_2 = {"type": "贫瘠荒漠", "veins_point": {"刺笋结晶": 1, "可燃冰": 1}}
    planet = {"type": ["气态巨星", "高产气巨", "冰巨星"], "moons": [moon_1, moon_2]}
    condition = {"type": "恒星", "value": {"planets": [planet], "distance": 0}}
    return default_seed_sample, condition, (0, 11999999), (64, 64), False


def benchmark_condition_easy():
    star = {"type": "恒星", "value": {
        "planets": [
            {"singularity": "潮汐锁定永昼永夜", "start_index": 0, "end_index": 1},
            {"type": ["高产气巨", "气态巨星"]}, {"liquid": "水"}, {"liquid": "硫酸"},
            {"dsp_level": "全接收", "start_index": 1, "end_index": 2},
        ],
        "veins_point": {"油": 1, "可燃冰": 1, "金伯利": 1, "分形硅": 1, "有机晶体": 1, "光栅石": 1, "刺笋结晶": 1},
        "type": "O型恒星", "max_nest_num": 1, "distance": 8,
    }}
    mineral = {"type": "矿物", "value": {"veins_point": {"单极磁石": 100, "刺笋结晶": 400}}}
    condition = {"type": "逻辑", "value": {"children": [mineral, star], "satisfy_num": 2}}
    return default_seed_sample, condition, (0, 5999999), (64, 64), False


def benchmark_condition_better_develop():
    star = {"type": "恒星", "value": {
        "planets": [{"type": ["高产气巨", "气态巨星"]}, {"dsp_level": "全接收"}, {"liquid": "硫酸"}, {"liquid": "水"}],
        "veins_point": {"油": 1, "可燃冰": 1, "金伯利": 1, "分形硅": 1, "有机晶体": 1, "光栅石": 1, "刺笋结晶": 1},
        "type": "O型恒星", "max_nest_num": 0
    }}
    planet = {"type": "星球", "value": {"veins_point": {"单极磁石": 1}}}
    bond = {"type": "绑定", "value": {"con1": star, "con2": planet, "satisfy_num": 1, "distance": 12}}
    mineral = {"type": "矿物", "value": {"veins_point": {"单极磁石": 100}}}
    condition = {"type": "逻辑", "value": {"children": [bond, mineral], "satisfy_num": 2}}
    return default_seed_sample, condition, (0, 4999999), (64, 64), False


benchmark_condition_functions = [
    benchmark_condition_level_1, benchmark_condition_level_2,
    benchmark_condition_level_3_quick, benchmark_condition_level_3_standard,
    benchmark_condition_level_4, benchmark_condition_better_birthstar,
    benchmark_condition_easy, benchmark_condition_better_develop
]
