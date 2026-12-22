import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import climate
from esphome.const import CONF_ID, CONF_UNIT_OF_MEASUREMENT, UNIT_CELSIUS

try:
    from esphome.const import UNIT_FAHRENHEIT
except ImportError:
    UNIT_FAHRENHEIT = "°F"

from .. import (
    CONF_SPA_ID,
    BalboaSpa,
    balboa_spa_ns,
)

CONF_PRESETS = "presets"

# Preset names matching these (case-insensitive) use the built-in climate preset.
STANDARD_PRESETS = {
    name: climate.ClimatePreset.enum(f"CLIMATE_PRESET_{name.upper()}")
    for name in ("home", "away", "boost", "comfort", "eco", "sleep", "activity")
}

DEPENDENCIES = ["balboa_spa", "climate"]
AUTO_LOAD = ["climate"]

BalboaSpaThermostat = balboa_spa_ns.class_(
    "BalboaSpaThermostat", cg.Component, climate.Climate
)


def validate_presets(config):
    if config.get(CONF_UNIT_OF_MEASUREMENT) == UNIT_FAHRENHEIT:
        low, high, unit = 60, 104, UNIT_FAHRENHEIT
    else:
        low, high, unit = 10, 40, UNIT_CELSIUS

    seen = set()
    for name, temp in config.get(CONF_PRESETS, {}).items():
        path = [CONF_PRESETS, name]
        if name.lower() == "none":
            raise cv.Invalid("'none' is reserved", path=path)
        if name.lower() in seen:
            raise cv.Invalid("Duplicate preset name", path=path)
        seen.add(name.lower())
        if not low <= temp <= high:
            raise cv.Invalid(
                f"Temperature must be between {low} and {high} {unit}", path=path
            )
    return config


CONFIG_SCHEMA = cv.All(
    climate.climate_schema(BalboaSpaThermostat).extend(
        {
            cv.GenerateID(CONF_SPA_ID): cv.use_id(BalboaSpa),
            cv.Optional(CONF_UNIT_OF_MEASUREMENT): cv.one_of(
                UNIT_CELSIUS, UNIT_FAHRENHEIT
            ),
            # Preset name -> target temperature, in unit_of_measurement
            cv.Optional(CONF_PRESETS): cv.All(
                cv.Schema({cv.string_strict: cv.float_}), cv.Length(min=1)
            ),
        }
    ),
    validate_presets,
)


async def to_code(config):
    var = cg.new_Pvariable(config[CONF_ID])
    await cg.register_component(var, config)

    await climate.register_climate(var, config)

    parent = await cg.get_variable(config[CONF_SPA_ID])
    cg.add(var.set_parent(parent))
    if config.get(CONF_UNIT_OF_MEASUREMENT) == UNIT_FAHRENHEIT:
        TEMP_SCALE = balboa_spa_ns.enum("TEMP_SCALE", is_class=True)
        cg.add(var.set_temp_scale(TEMP_SCALE.F))
    for name, temp in config.get(CONF_PRESETS, {}).items():
        if (preset := STANDARD_PRESETS.get(name.lower())) is not None:
            cg.add(var.add_preset(preset, temp))
        else:
            cg.add(var.add_custom_preset(name, temp))
