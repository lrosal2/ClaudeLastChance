cmake_minimum_required(VERSION 3.16)

# ---------------------------------------------------------------------------
# esp-matter path check
#
# Before building, source the esp-matter environment script:
#   cd ~/esp/esp-matter && source ./export.sh
#
# That script sets ESP_MATTER_PATH (and also re-sources ESP-IDF's export.sh
# so IDF_PATH is set too).
# ---------------------------------------------------------------------------
if(NOT DEFINED ENV{ESP_MATTER_PATH})
    message(FATAL_ERROR
        "\nESP_MATTER_PATH is not set.\n"
        "Run:  source ~/esp/esp-matter/export.sh\n"
        "then try again."
    )
endif()

set(ESP_MATTER_PATH $ENV{ESP_MATTER_PATH})

# Tell IDF where to find the esp-matter components.
# - components/      : the Matter stack, device types, clusters, etc.
# - device_hal/device: hardware abstraction helpers (LED, button drivers)
set(EXTRA_COMPONENT_DIRS
    ${ESP_MATTER_PATH}/components
    ${ESP_MATTER_PATH}/device_hal/device
)

include($ENV{IDF_PATH}/tools/cmake/project.cmake)

project(light_bulb)
