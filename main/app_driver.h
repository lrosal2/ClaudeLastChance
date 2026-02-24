#pragma once

#include "esp_err.h"
#include "esp_matter.h"

// ---------------------------------------------------------------------------
// app_driver — LED hardware abstraction
//
// The Matter stack owns the data model (attributes, clusters, endpoints).
// This driver is the thin layer that translates attribute changes coming from
// the stack into actual GPIO operations on the LED.
// ---------------------------------------------------------------------------

/**
 * @brief Initialise the LED GPIO.
 *
 * Must be called once before esp_matter::start().
 * Configures the pin as a push-pull output and leaves the LED off.
 *
 * @return ESP_OK on success, or an esp_err_t on failure.
 */
esp_err_t app_driver_light_init(void);

/**
 * @brief Apply the current data-model values to the hardware.
 *
 * Called once after esp_matter::start() so the LED reflects whatever
 * was stored in NVS from the previous power cycle.
 *
 * @param endpoint_id  The endpoint whose attributes should be applied.
 */
void app_driver_light_set_defaults(uint16_t endpoint_id);

/**
 * @brief Handle an attribute change reported by the Matter stack.
 *
 * The stack calls app_attribute_update_cb() in app_main.cpp whenever an
 * attribute is written.  That callback forwards the relevant changes here.
 *
 * @param endpoint_id   Which endpoint changed.
 * @param cluster_id    Which cluster changed (e.g., OnOff::Id).
 * @param attribute_id  Which attribute changed (e.g., OnOff::Attributes::OnOff::Id).
 * @param val           Pointer to the new attribute value.
 * @return ESP_OK on success.
 */
esp_err_t app_driver_attribute_update(uint16_t endpoint_id,
                                      uint32_t cluster_id,
                                      uint32_t attribute_id,
                                      esp_matter_attr_val_t *val);
