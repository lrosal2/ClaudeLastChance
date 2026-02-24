# main/CMakeLists.txt
#
# Registers this directory as an ESP-IDF component called "main".
# idf_component_register() tells the build system:
#   - which source files to compile
#   - which include paths are public
#   - which other components we privately depend on

idf_component_register(
    SRCS
        "app_main.cpp"
        "app_driver.cpp"
    INCLUDE_DIRS
        "."
    PRIV_REQUIRES
        # Core Matter stack — device types, clusters, attributes
        esp_matter
        # Non-volatile storage (Matter uses it for fabric/key storage)
        nvs_flash
        # Factory-reset button helper from esp-matter device_hal
        app_reset
        # OpenThread — pulled in transitively by esp_matter, listed here
        # explicitly so the linker can see the Thread-specific symbols
        openthread
)
