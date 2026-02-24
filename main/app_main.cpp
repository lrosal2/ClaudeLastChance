/**
 * app_main.cpp — Matter OnOff Light entry point
 *
 * This file does five things, in order:
 *   1. Initialise NVS (Matter uses it to persist fabric/key data)
 *   2. Initialise the LED GPIO driver
 *   3. Build the Matter data model  (node → endpoint → clusters)
 *   4. Start the Matter stack       (Thread + BLE commissioning)
 *   5. Restore LED state from NVS   (so reboots look seamless)
 *
 * The Matter data model lives entirely in RAM and is managed by esp-matter.
 * You describe what kind of device you are (OnOff Light), and the stack
 * takes care of the ZCL attribute store, the commissioning flows, Thread
 * networking, and over-the-air updates.
 */

#include "esp_log.h"
#include "esp_matter.h"
#include "esp_matter_console.h"
#include "nvs_flash.h"

#include "app_driver.h"

// These using-declarations bring the esp-matter C++ API into scope so we
// can write  node::create(...)  instead of  esp_matter::node::create(...).
using namespace esp_matter;
using namespace esp_matter::attribute;
using namespace esp_matter::endpoint;

static const char *TAG = "app_main";

// Endpoint ID assigned to our light by the Matter stack.
// Endpoint 0 is always the Root Node (created automatically).
// Our light will be endpoint 1.
static uint16_t s_light_endpoint_id = 0;

// ---------------------------------------------------------------------------
// Matter platform event callback
//
// The Matter stack posts events here as commissioning, Thread connectivity,
// and fabric management progress.  For a learning project, logging them is
// the most useful thing to do.
// ---------------------------------------------------------------------------
static void app_event_cb(const ChipDeviceEvent *event, intptr_t arg)
{
    switch (event->Type) {

    case chip::DeviceLayer::DeviceEventType::kCommissioningComplete:
        ESP_LOGI(TAG, "✓ Commissioning complete — device is now in a Matter fabric");
        break;

    case chip::DeviceLayer::DeviceEventType::kFailSafeTimerExpired:
        ESP_LOGW(TAG, "Commissioning failed: fail-safe timer expired");
        break;

    case chip::DeviceLayer::DeviceEventType::kThreadConnectivityChange:
        ESP_LOGI(TAG, "Thread connectivity changed");
        break;

    case chip::DeviceLayer::DeviceEventType::kInterfaceIpAddressChanged:
        ESP_LOGI(TAG, "IP address changed (Thread got a routable address)");
        break;

    default:
        break;
    }
}

// ---------------------------------------------------------------------------
// Attribute update callback
//
// The Matter stack calls this EVERY time an attribute is written, whether
// by a remote controller or by our own code.
//
// callback_type_t has two values:
//   PRE_UPDATE  — called before the new value is written to the attribute store.
//                 Return an error here to reject the change.
//   POST_UPDATE — called after the value is committed.
//                 This is where we push the change to hardware.
//
// We ignore PRE_UPDATE and act on POST_UPDATE.
// ---------------------------------------------------------------------------
static esp_err_t app_attribute_update_cb(attribute::callback_type_t type,
                                         uint16_t endpoint_id,
                                         uint32_t cluster_id,
                                         uint32_t attribute_id,
                                         esp_matter_attr_val_t *val,
                                         void *priv_data)
{
    if (type == PRE_UPDATE) {
        return ESP_OK;   // nothing to validate for this simple example
    }

    // POST_UPDATE: forward to driver
    return app_driver_attribute_update(endpoint_id, cluster_id, attribute_id, val);
}

// ---------------------------------------------------------------------------
// app_main — FreeRTOS entry point (called by IDF startup code)
// ---------------------------------------------------------------------------
extern "C" void app_main()
{
    esp_err_t err = ESP_OK;

    // ------------------------------------------------------------------
    // 1. Non-Volatile Storage
    //
    // NVS stores Matter fabric credentials, group keys, ACLs, and the
    // persisted attribute values (so the light remembers its on/off state
    // after a reboot).
    // ------------------------------------------------------------------
    err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_LOGW(TAG, "NVS needs to be erased and re-initialised");
        ESP_ERROR_CHECK(nvs_flash_erase());
        err = nvs_flash_init();
    }
    ESP_ERROR_CHECK(err);
    ESP_LOGI(TAG, "NVS initialised");

    // ------------------------------------------------------------------
    // 2. LED driver
    // ------------------------------------------------------------------
    ESP_ERROR_CHECK(app_driver_light_init());

    // ------------------------------------------------------------------
    // 3. Build the Matter data model
    //
    // The data model is a tree:
    //
    //   Node  (represents this physical device)
    //   └─ Endpoint 0  — Root Node (automatic, holds commissioning clusters)
    //   └─ Endpoint 1  — OnOff Light  ← we create this
    //       ├─ Identify cluster
    //       ├─ Groups cluster
    //       ├─ OnOff cluster        ← the one we care about
    //       └─ ... other mandatory clusters added by esp-matter
    //
    // esp-matter creates all mandatory clusters when you call
    // on_off_light::create().  You only need to set the initial attribute
    // values in the config struct.
    // ------------------------------------------------------------------

    // 3a. Create the top-level node.
    //     node_config holds the Basic Information cluster attributes
    //     (vendor name, product name, software version, etc.).
    //     The defaults set by esp-matter are fine for a learning project.
    node::config_t node_config;

    // node::create() registers the attribute-update callback.
    // The second argument (NULL) would be an "identify" callback; we skip it.
    node_t *node = node::create(&node_config, app_attribute_update_cb, NULL);
    if (node == NULL) {
        ESP_LOGE(TAG, "Failed to create Matter node — aborting");
        abort();
    }
    ESP_LOGI(TAG, "Matter node created");

    // 3b. Create the OnOff Light endpoint.
    //     on_off_light::config_t bundles the initial values for every cluster
    //     on this endpoint.  We only override on_off (starts off).
    on_off_light::config_t light_config;
    light_config.on_off.on_off = false;               // LED starts off
    light_config.on_off.lighting.start_up_on_off = nullptr; // use last NVS value on boot

    // ENDPOINT_FLAG_NONE means a normal endpoint (not a bridged device).
    // The last argument (NULL) is private data passed back in callbacks.
    endpoint_t *endpoint = on_off_light::create(node, &light_config,
                                                ENDPOINT_FLAG_NONE, NULL);
    if (endpoint == NULL) {
        ESP_LOGE(TAG, "Failed to create light endpoint — aborting");
        abort();
    }

    s_light_endpoint_id = endpoint::get_id(endpoint);
    ESP_LOGI(TAG, "OnOff Light endpoint created, id=%d", s_light_endpoint_id);

    // ------------------------------------------------------------------
    // 4. Start the Matter stack
    //
    // This call:
    //   - Initialises OpenThread and the native 802.15.4 radio
    //   - Starts BLE advertising (so a controller can find and pair us)
    //   - Launches the Matter task loop
    //
    // After this returns, the device is discoverable and waiting for a
    // controller to commission it.
    // ------------------------------------------------------------------
    err = esp_matter::start(app_event_cb);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "esp_matter::start() failed: %d", err);
        abort();
    }
    ESP_LOGI(TAG, "Matter stack started — device is now advertising over BLE");

    // ------------------------------------------------------------------
    // 5. Restore LED state from NVS
    //
    // After start(), the attribute store has loaded persisted values from
    // NVS.  We read the OnOff attribute and apply it to the GPIO so the
    // LED reflects the last-known state.
    // ------------------------------------------------------------------
    app_driver_light_set_defaults(s_light_endpoint_id);

    // ------------------------------------------------------------------
    // Optional: Matter shell
    //
    // If CONFIG_ENABLE_CHIP_SHELL=y in sdkconfig.defaults, this starts an
    // interactive UART console.  Useful commands:
    //   matter onoff toggle        — toggle the light locally
    //   matter dns resolve <addr>  — test DNS-SD
    //   matter config              — show fabric/commissioning info
    // ------------------------------------------------------------------
#if CONFIG_ENABLE_CHIP_SHELL
    esp_matter::console::diagnostics_register_commands();
    esp_matter::console::wifi_register_commands();
    esp_matter::console::init();
    esp_matter::console::run();   // blocks; runs the shell on this task
#endif

    ESP_LOGI(TAG, "Ready. Waiting for commissioning...");
    // app_main() can return here — the Matter task loop runs on its own task.
}
