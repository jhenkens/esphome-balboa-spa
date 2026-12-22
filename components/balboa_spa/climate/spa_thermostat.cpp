#include "esphome.h"
#include "esphome/core/log.h"
#include "spa_thermostat.h"
#include "esphome/components/climate/climate_mode.h"

namespace esphome
{
    namespace balboa_spa
    {
        static const char *TAG = "balboa_spa.climate";

        void BalboaSpaThermostat::set_parent(BalboaSpa *parent)
        {
            spa_temp_init(parent);
        }

        void BalboaSpaThermostat::setup()
        {
            std::vector<const char *> custom_names;
            for (const auto &p : presets_)
            {
                if (p.custom_name != nullptr)
                    custom_names.push_back(p.custom_name);
            }
            if (!custom_names.empty())
                this->set_supported_custom_presets(custom_names);
        }

        climate::ClimateTraits BalboaSpaThermostat::traits()
        {
            update_traits();
            return traits_;
        }

        void BalboaSpaThermostat::update_traits()
        {
            traits_.set_supported_modes({climate::CLIMATE_MODE_OFF, climate::ClimateMode::CLIMATE_MODE_HEAT});
            traits_.add_feature_flags(climate::CLIMATE_SUPPORTS_ACTION | climate::CLIMATE_SUPPORTS_CURRENT_TEMPERATURE);
            if (presets_.empty())
            {
                traits_.set_supported_presets({climate::ClimatePreset::CLIMATE_PRESET_HOME, climate::ClimatePreset::CLIMATE_PRESET_ECO});
            }
            else
            {
                // NONE is what gets reported when the target matches no preset
                traits_.add_supported_preset(climate::CLIMATE_PRESET_NONE);
                for (const auto &p : presets_)
                {
                    if (p.custom_name == nullptr)
                        traits_.add_supported_preset(p.preset);
                }
            }
            traits_.set_visual_min_temperature(range_min());
            traits_.set_visual_max_temperature(range_max());
            traits_.set_visual_temperature_step(temp_step());
            traits_.set_temperature_unit(is_fahrenheit() ? esphome::TemperatureUnit::FAHRENHEIT : esphome::TemperatureUnit::CELSIUS);
        }

        void BalboaSpaThermostat::control(const climate::ClimateCall &call)
        {
            if (presets_.empty() && call.get_preset().has_value())
                spa_->set_highrange(*call.get_preset() == climate::ClimatePreset::CLIMATE_PRESET_HOME);

            // An explicit target or mode wins over a preset in the same call
            const Preset *preset = find_requested_preset(call);
            if (call.get_target_temperature().has_value())
                spa_->set_temp(to_internal(*call.get_target_temperature()));
            else if (preset != nullptr)
                spa_->set_temp(to_internal(preset->temp));
            if (preset != nullptr && !call.get_mode().has_value())
                spa_->set_rest_mode(false);

            if (call.get_mode().has_value())
            {
                auto requested_mode = *call.get_mode();
                bool is_in_rest = spa_->get_restmode();

                if (requested_mode == climate::CLIMATE_MODE_HEAT && is_in_rest)
                {
                    ESP_LOGD(TAG, "Toggle from Rest to Heat (Ready)");
                    spa_->set_rest_mode(false);
                }
                else if (requested_mode == climate::CLIMATE_MODE_OFF && !is_in_rest)
                {
                    ESP_LOGD(TAG, "Toggle from Heat to Rest");
                    spa_->set_rest_mode(true);
                }
            }
        }

        const BalboaSpaThermostat::Preset *BalboaSpaThermostat::find_requested_preset(const climate::ClimateCall &call) const
        {
            for (const auto &p : presets_)
            {
                if (p.custom_name != nullptr)
                {
                    if (call.has_custom_preset() && call.get_custom_preset() == p.custom_name)
                        return &p;
                }
                else if (call.get_preset().has_value() && *call.get_preset() == p.preset)
                {
                    return &p;
                }
            }
            return nullptr;
        }

        // Returns true if the reported preset changed.
        bool BalboaSpaThermostat::sync_preset(const SpaState *s)
        {
            if (presets_.empty())
                return this->set_preset_(spa_->get_highrange() ? climate::CLIMATE_PRESET_HOME : climate::CLIMATE_PRESET_ECO);

            // A preset includes being out of rest mode
            if (spa_->get_restmode())
                return this->set_preset_(climate::CLIMATE_PRESET_NONE);

            for (const auto &p : presets_)
            {
                // Compare in the spa's unit so conversion error can't hide a match
                if (spa_->round_to_spa_step(to_internal(p.temp)) != s->target_temp)
                    continue;
                if (p.custom_name != nullptr)
                    return this->set_custom_preset_(p.custom_name);
                return this->set_preset_(p.preset);
            }
            return this->set_preset_(climate::CLIMATE_PRESET_NONE);
        }

        void BalboaSpaThermostat::update()
        {
            const SpaState *s = spa_->get_current_state();
            bool needs_update = false;
            if (!spa_sync_temps(s, this->target_temperature, this->current_temperature, needs_update))
                return;

            auto new_action = spa_->get_heating() ? climate::CLIMATE_ACTION_HEATING : climate::CLIMATE_ACTION_IDLE;
            needs_update |= (new_action != this->action);
            this->action = new_action;

            auto new_mode = spa_->get_restmode() ? climate::CLIMATE_MODE_OFF : climate::CLIMATE_MODE_HEAT;
            needs_update |= (new_mode != this->mode);
            this->mode = new_mode;

            needs_update |= sync_preset(s);

            if (needs_update)
                this->publish_state();
        }

    } // namespace balboa_spa
} // namespace esphome
