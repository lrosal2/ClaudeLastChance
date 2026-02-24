/**
 * app_driver.cpp — LED hardware driver
 *
 * This file is intentionally kept as simple as possible.
 * All it does is map the Matter OnOff attribute (a boolean) to a GPIO level.
 *
 * If you later want to add brightness (LevelControl cluster) or colour
 * (ColorControl cluster), this is the file you extend.
 */

#include "app_driver.h"

#include "driver/gpio.h"
#include "esp_log.h"
#include "esp_matter.h"
#include "esp_matter_attribute_utils.h"

// Cluster and attribute IDs come from the auto-generated ZAP headers that
// esp-matter ships with the CHIP SDK.
#include <app-common/zap-generated/ids/Attributes.h>
#include <app-common/zap-generated/ids/Clusters.h>

static const char *TAG = "app_driver";

// ---------------------------------------------------------------------------
// Hardware configuration
//
// GPIO 8 is connected to an LED on many ESP32-C6 DevKit-C1 boards.
// If your board differs, change this value — it is the only thing that
// needs to change for different hardware.
// ---------------------------------------------------------------------------
#define LED_GPIO GPIO_NUM_8

// Track the current LED state so we can log transitions.
static bool s_led_on = false;

// ---------------------------------------------------------------------------
// Internal helper
// ---------------------------------------------------------------------------
static esp_err_t led_set_power(bool power)
{
    s_led_on = power;
    gpio_set_level(LED_GPIO, power ? 1 : 0);
    ESP_LOGI(TAG, "LED → %s", power ? "ON" : "OFF");
    return ESP_OK;
}

// ---------------------------------------------------------------------------
// Public API
// ---------------------------------------------------------------------------

esp_err_t app_driver_light_init(void)
{
    // Configure the LED pin as a simple push-pull output.
    gpio_config_t cfg = {
        .pin_bit_mask = (1ULL << LED_GPIO),
        .mode         = GPIO_MODE_OUTPUT,
        .pull_up_en   = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type    = GPIO_INTR_DISABLE,
    };
    esp_err_t err = gpio_config(&cfg);
    if (err == ESP_OK) {
        gpio_set_level(LED_GPIO, 0);   // start with LED off
        ESP_LOGI(TAG, "LED driver initialised on GPIO %d", LED_GPIO);
    }
    return err;
}

void app_driver_light_set_defaults(uint16_t endpoint_id)
{
    // Read the OnOff attribute from the Matter data model and apply it.
    // After a reboot, esp-matter restores attribute values from NVS,
    // so this call makes the LED match whatever state was last committed.
    esp_matter_attr_val_t val = esp_matter_invalid(NULL);

    esp_matter::attribute::get_val_raw(
        endpoint_id,
        chip::app::Clusters::OnOff::Id,
        chip::app::Clusters::OnOff::Attributes::OnOff::Id,
        &val);

    // val.type will be ESP_MATTER_VAL_TYPE_BOOLEAN after a successful read.
    if (val.type == ESP_MATTER_VAL_TYPE_BOOLEAN) {
        led_set_power(val.val.b);
    } else {
        ESP_LOGW(TAG, "Could not read default OnOff value — leaving LED off");
    }
}

esp_err_t app_driver_attribute_update(uint16_t endpoint_id,
                                      uint32_t cluster_id,
                                      uint32_t attribute_id,
                                      esp_matter_attr_val_t *val)
{
    // We only react to the OnOff cluster's OnOff attribute.
    // All other attribute changes (Identify, Groups, etc.) are handled
    // by the Matter stack itself and require no hardware action here.
    if (cluster_id   == chip::app::Clusters::OnOff::Id &&
        attribute_id == chip::app::Clusters::OnOff::Attributes::OnOff::Id)
    {
        return led_set_power(val->val.b);
    }

    return ESP_OK;
}
