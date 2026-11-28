from csv import writer
from decimal import Decimal
from io import StringIO

from config.cfg_dict_tying import GalaxyExportCondition, StarExportCondition, PlanetExportCondition, CSVExportCondition
from CApi import GalaxyData, gas_veins_c, vein_names_c, dsp_level_c, liquid_types_c, resource_rate_c, planet_types_c
from language import tr, tr_domain
from config import cfg as global_cfg

def _csv_label(key: str) -> str:
    return tr(f"viewer.export.csv.{key}")


def _axis_labels(key: str) -> list[str]:
    return [_csv_label(key).format(axis=axis) for axis in "xyz"]


def _tr_values(domain: str, values: list[str]) -> list[str]:
    return [tr_domain(domain, value) for value in values]


def _tr_traits(values: list[str]) -> str:
    return "|".join(tr_domain("singularity", value) for value in values)

def _csv_text(rows) -> str:
    buffer = StringIO(newline="")
    writer(buffer).writerows(rows)
    return buffer.getvalue()

def _percentage(value: float) -> str:
    return f"{Decimal(str(value)).scaleb(2):f}%"

def _vein_labels(kind: str, distinguish: bool) -> list[str]:
    names = _tr_values("veins", vein_names_c)
    if distinguish:
        return [_csv_label(kind).format(name=name) for name in names]
    return names

def get_mask(mask_pras: list) -> list[bool]:
    mask = []
    for i in mask_pras:
        if isinstance(i, bool):
            mask.append(i)
        elif isinstance(i, (tuple, list)):
            mask.extend(i[0] for _ in range(i[1]))
        else:
            raise Exception()
    return mask

def get_planet_text(galaxy: GalaxyData, cfg: PlanetExportCondition) -> str:
    mask = get_mask([
        True, (cfg.index, 2),
        cfg.star_name, cfg.star_type, cfg.star_lumino, cfg.star_distance, (cfg.star_location, 3),
        cfg.planet_type, cfg.singularity, cfg.dsp_level, (cfg.dsp_degree, 2),
        cfg.liquid, cfg.wind_usage, cfg.light_usage, (cfg.gas_veins, len(gas_veins_c)),
        (cfg.veins_point, len(vein_names_c)), (cfg.veins_amount, len(vein_names_c)),
        (cfg.names, 2), (cfg.orbit, 2),
        cfg.land_percent, cfg.moon_count, cfg.dark_fog,
    ])
    distinguish_veins = cfg.veins_point and cfg.veins_amount
    chinese_names = global_cfg.config.name_language == "中文"

    dsp_name = [""] + _tr_values("dsp_levels", dsp_level_c)
    liquid_name = [""] + _tr_values("liquids", liquid_types_c)

    full_data = [[
        _csv_label("name"),
        _csv_label("star_index"),
        _csv_label("planet_index"),
        _csv_label("star_name"),
        _csv_label("star_type"),
        _csv_label("star_lumino"),
        _csv_label("star_distance"),
        *_axis_labels("star_coord"),
        _csv_label("type"),
        _csv_label("traits"),
        _csv_label("dsp_level"),
        _csv_label("dsp_degree_raw"),
        _csv_label("dsp_degree_enhance"),
        _csv_label("liquid"),
        _csv_label("wind_usage"),
        _csv_label("light_usage"),
        *_tr_values("gas_veins", gas_veins_c),
        *_vein_labels("vein_count", distinguish_veins),
        *_vein_labels("vein_amount", distinguish_veins),
        _csv_label("name_zhcn"),
        _csv_label("name_enus"),
        _csv_label("orbital_radius"),
        _csv_label("obliquity"),
        _csv_label("land_percent"),
        _csv_label("moon_count"),
        _csv_label("base_count"),
    ]]
    for star in galaxy.stars:
        for planet in star.planets:
            planet_data = [
                planet.name_zhcn if chinese_names else planet.name_enus,
                planet.star_index,
                planet.planet_index,
                star.name_zhcn if chinese_names else star.name_enus,
                tr_domain("star_types", star.type),
                f"{star.dyson_lumino:.3f}",
                f"{star.distance:.4f}",
                *(f"{value:.5f}" for value in star.pos_m),
                tr_domain("planet_types", planet.type),
                _tr_traits(planet.singularity_str),
                dsp_name[planet.dsp_level],
                f">{planet.raw_dsp_degree:.2f}°",
                f">{planet.enhance_dsp_degree:.2f}°",
                liquid_name[planet.liquid] if planet.liquid < len(liquid_name) else planet.liquid,
                f"{planet.wind:.0%}",
                f"{planet.lumino:.0%}",
                *(f"{value:.6f}" for value in planet.gas_veins),
                *planet.veins_point,
                *planet.veins_amount,
                planet.name_zhcn,
                planet.name_enus,
                f"{planet.radius:.5f}",
                planet.obliquity,
                "" if planet.is_gas else _percentage(planet.land_percent),
                len(planet.moons) if cfg.moon_count else 0,
                planet.base_num,
            ]
            full_data.append(planet_data)

    return _csv_text([value for value, selected in zip(row, mask, strict=True) if selected] for row in full_data)

def get_star_text(galaxy: GalaxyData, cfg: StarExportCondition) -> str:
    mask = get_mask([
        True, cfg.index, cfg.type, cfg.distance, (cfg.location, 3), (cfg.liquid, len(liquid_types_c) + 1),
        cfg.ds_lumino, cfg.ds_radius, (cfg.gas_veins, len(gas_veins_c)),
        (cfg.veins_point, len(vein_names_c)), (cfg.veins_amount, len(vein_names_c)),
        (cfg.names, 2), cfg.planet_count, (cfg.dark_fog, 2),
    ])
    distinguish_veins = cfg.veins_point and cfg.veins_amount
    full_data = [[
        _csv_label("name"),
        _csv_label("star_index"),
        _csv_label("type"),
        _csv_label("distance"),
        *_axis_labels("coord"),
        _csv_label("no_liquid"),
        *_tr_values("liquids", liquid_types_c),
        _csv_label("lumino"),
        _csv_label("dyson_radius"),
        *_tr_values("gas_veins", gas_veins_c),
        *_vein_labels("vein_count", distinguish_veins),
        *_vein_labels("vein_amount", distinguish_veins),
        _csv_label("name_zhcn"),
        _csv_label("name_enus"),
        _csv_label("planet_count"),
        _csv_label("nest_count"),
        _csv_label("base_count"),
    ]]
    for star in galaxy.stars:
        star_data = [
            star.name_zhcn if global_cfg.config.name_language == "中文" else star.name_enus,
            star.star_index,
            tr_domain("star_types", star.type),
            f"{star.distance:.4f}",
            *(f"{value:.5f}" for value in star.pos_m),
            *star.liquid,
            f"{star.dyson_lumino:.3f}",
            star.dyson_radius,
            *(f"{value:.6f}" for value in star.gas_veins),
            *star.veins_point,
            *star.veins_amount,
            star.name_zhcn,
            star.name_enus,
            len(star.planets) if cfg.planet_count else 0,
            star.nest_num,
            star.base_num,
        ]
        full_data.append(star_data)

    return _csv_text([value for value, selected in zip(row, mask, strict=True) if selected] for row in full_data)

def get_galaxy_text(galaxy: GalaxyData, cfg: GalaxyExportCondition) -> str:
    data = [
        [
            (_csv_label("seed_id"), galaxy.seed_id),
            (_csv_label("star_count"), galaxy.star_num),
            (_csv_label("resource_rate"), tr_domain("resource_rates", resource_rate_c[galaxy.resource_index])),
        ],
    ]
    stars = galaxy.stars
    if cfg.planet_count:
        data[0].append((_csv_label("planet_count"), sum(len(star.planets) for star in stars)))
    if cfg.dark_fog:
        data[0].extend([
            (_csv_label("nest_count"), galaxy.nest_num),
            (_csv_label("base_count"), galaxy.base_num),
        ])

    if cfg.star_types:
        star_type_nums = {}
        for star in stars:
            star_type_nums[star.type] = 1 + star_type_nums.get(star.type, 0)
        data.append([(tr_domain("star_types", key), value) for key, value in star_type_nums.items()])

    if cfg.planet_types:
        planet_type_nums = {key: 0 for key in planet_types_c}
        for star in stars:
            for planet in star.planets:
                planet_type_nums[planet.type] = 1 + planet_type_nums.get(planet.type, 0)
        data.append([(tr_domain("planet_types", key), value) for key, value in planet_type_nums.items()])

    if cfg.liquid or cfg.gas_veins:
        group = []
        if cfg.liquid:
            group.extend(zip([_csv_label("no_liquid"), *_tr_values("liquids", liquid_types_c)], galaxy.liquid))
        if cfg.gas_veins:
            group.extend(zip(_tr_values("gas_veins", gas_veins_c), (f"{value:.6f}" for value in galaxy.gas_veins)))
        data.append(group)
    
    distinguish_veins = cfg.veins_point and cfg.veins_amount
    if cfg.veins_point:
        data.append(list(zip(_vein_labels("vein_count", distinguish_veins), galaxy.veins_point)))
    if cfg.veins_amount:
        data.append(list(zip(_vein_labels("vein_amount", distinguish_veins), galaxy.veins_amount)))

    return _csv_text(row for piece in data if piece for row in zip(*piece))

def get_seed_text(galaxy: GalaxyData, cfg: CSVExportCondition) -> str:
    texts = []
    if cfg.galaxy.enable:
        texts.append(get_galaxy_text(galaxy, cfg.galaxy))
    if cfg.star.enable:
        texts.append(get_star_text(galaxy, cfg.star))
    if cfg.planet.enable:
        texts.append(get_planet_text(galaxy, cfg.planet))
    return "\r\n".join(texts)

def save_seed_info(save_path: str, galaxy: GalaxyData, cfg: CSVExportCondition) -> None:
    save_text = get_seed_text(galaxy, cfg)
    with open(save_path, "w", encoding="utf-8-sig", newline="") as f:
        f.write(save_text)
