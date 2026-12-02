import logging
from ctypes import c_float

from pydantic import BaseModel, ConfigDict, ValidationInfo, field_validator, model_validator


# CombatSettings / UICombatSettingsDF: persist game values, not localized labels or slider indices.
_THREAT_RATES = (0.01, 0.1, 0.2, 0.5, 1, 2, 5, 8, 10)
DARK_FOG_VALUES = {
    "aggressiveness": (-1, 0, 0.5, 1, 2, 3),
    "initial_level": tuple(range(11)),
    "initial_growth": (0, 0.25, 0.5, 0.75, 1, 1.5, 2),
    "initial_colonize": (0.01, 0.25, 0.5, 0.75, 1, 1.5, 2),
    "max_density": (1, 1.5, 2, 2.5, 3),
    "growth_speed_factor": (0.25, 0.5, 1, 2, 3),
    "power_threat_factor": _THREAT_RATES,
    "battle_threat_factor": _THREAT_RATES,
    "battle_exp_factor": _THREAT_RATES,
}


class DarkFogSettings(BaseModel):
    model_config = ConfigDict(frozen=True)

    # UIGalaxySelect opens the new-game screen in combat mode; Passive and Dummy are NOT peace mode.
    is_combat_mode: bool = True
    aggressiveness: float = 1
    initial_level: int = 0
    initial_growth: float = 1
    initial_colonize: float = 1
    max_density: float = 1
    growth_speed_factor: float = 1
    power_threat_factor: float = 1
    battle_threat_factor: float = 1
    battle_exp_factor: float = 1

    @model_validator(mode="before")
    @classmethod
    def _read_settings(cls, value):
        if isinstance(value, (dict, cls)):
            return value
        logging.getLogger(__name__).warning("Invalid Dark Fog settings; using game defaults")
        return {}

    @field_validator("*", mode="before")
    @classmethod
    def _read_step(cls, value, info: ValidationInfo):
        name = info.field_name
        if name == "is_combat_mode":
            if type(value) is bool:
                return value
        elif type(value) in (int, float) and value in DARK_FOG_VALUES[name]:
            return value
        # Keep other valid fields from the same config; never pass an invalid index to the native generator.
        logging.getLogger(__name__).warning("Invalid Dark Fog setting %s; using its game default", name)
        return cls.model_fields[name].default

    def native_args(self) -> tuple[bool, int, int, int, int]:
        """Only these four sliders affect the initial hives / bases. SeedStruct expects indices in this order."""
        # The game starts a peaceful seed with default combat parameters. Keep the user's sliders for re-enabling.
        settings = self if self.is_combat_mode else DarkFogSettings()
        return (self.is_combat_mode,
                DARK_FOG_VALUES["initial_colonize"].index(settings.initial_colonize),
                DARK_FOG_VALUES["max_density"].index(settings.max_density),
                DARK_FOG_VALUES["initial_growth"].index(settings.initial_growth),
                DARK_FOG_VALUES["growth_speed_factor"].index(settings.growth_speed_factor))

    @property
    def difficulty(self) -> float:
        """CombatSettings.difficulty, including the game's single-precision rounding before truncation."""
        if not self.is_combat_mode or self.aggressiveness == -1:
            return 0.0

        def weight(field, weights):
            return weights[DARK_FOG_VALUES[field].index(getattr(self, field))]

        def mul(a, b):
            return c_float(c_float(a).value * c_float(b).value).value

        def add(a, b):
            return c_float(c_float(a).value + c_float(b).value).value

        aggression = weight("aggressiveness", (-0.2, 0, 0.5, 0.75, 0.875, 1.125))
        threat = (0.125, 0.3, 0.6, 0.8, 1, 1.2, 1.5, 1.8, 2)
        attack = add(0.25, mul(aggression, add(mul(weight("power_threat_factor", threat), 0.5),
                                                mul(weight("battle_threat_factor", threat), 0.5))))
        exp = weight("battle_exp_factor", (0, 1, 3, 6, 10, 12, 14, 16, 18))
        level = add(0.375, mul(0.625, c_float(add(mul(self.initial_level, 0.8), exp) / 10).value))
        growth_steps = (0, 0.25, 0.5, 0.75, 1, 1.25, 1.5)
        growth = weight("initial_growth", growth_steps)
        occupy = weight("initial_colonize", growth_steps)
        speed = weight("growth_speed_factor", (0.3, 0.7, 1, 1.2, 1.5))
        start = mul(add(mul(occupy, 0.6), mul(mul(growth, 0.4), add(mul(occupy, 0.75), 0.25))), 0.6)
        speed = mul(mul(speed, 0.4), add(mul(occupy, 0.8), 0.2))
        density = mul(mul(self.max_density - 1, 0.29), add(mul(occupy, 0.5), 0.5))
        population = add(0.375, mul(0.625, add(add(start, speed), density)))
        return int(add(mul(mul(mul(attack, level), population), 10000), 0.5)) / 10000
