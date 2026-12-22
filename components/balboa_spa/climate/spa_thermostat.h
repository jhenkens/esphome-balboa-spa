#pragma once

#include "esphome/core/component.h"
#include "esphome/components/climate/climate.h"
#include "../balboaspa.h"
#include "../spa_temperature_base.h"
#include <vector>

namespace esphome
{
    namespace balboa_spa
    {
        class BalboaSpaThermostat : public climate::Climate, public Component, public SpaTemperatureBase
        {
        public:
            BalboaSpaThermostat() {};

            void update() override;
            void set_parent(BalboaSpa *parent);
            void update_traits() override;
            void setup() override;
            // Temperatures are in the display unit. With no presets configured,
            // Home/Eco select the high/low range instead.
            void add_preset(climate::ClimatePreset preset, float temp) { presets_.push_back({preset, nullptr, temp}); }
            void add_custom_preset(const char *name, float temp) { presets_.push_back({climate::CLIMATE_PRESET_NONE, name, temp}); }

        protected:
            void control(const climate::ClimateCall &call) override;
            climate::ClimateTraits traits() override;
            climate::ClimateTraits traits_ = climate::ClimateTraits();

            struct Preset
            {
                climate::ClimatePreset preset;
                const char *custom_name; // nullptr for built-in presets
                float temp;
            };
            std::vector<Preset> presets_;

            const Preset *find_requested_preset(const climate::ClimateCall &call) const;
            bool sync_preset(const SpaState *s);
        };

    } // namespace balboa_spa
} // namespace esphome
