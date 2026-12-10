#include "component_config.h"
#include "component_file.h"
#include "spi.h"
#include "file_io.h"
#include "user_io.h"
#include <cstdio>
#include <cstring>
#include <unistd.h>

// Keep the existing on-disk layout for deployed Groovy installations.
static struct { uint8_t enabled; char path[1024]; } config;
static char config_name[180];
static bool supported, extended, failed;
static constexpr uint16_t valid = 8, ack = 1, ready = 2, loading = 4, error = 16;
static constexpr uint16_t requested = 32, eligible = 64, active = 128;

static uint16_t transfer(component::Command cmd, const uint16_t *words, size_t size) {
    uint16_t reply = spi_uio_cmd_cont(cmd);
    for (size_t i = 0; i < size; ++i) spi_w(words[i]);
    DisableIO();
    return reply;
}
static uint16_t status() { return spi_uio_cmd(component::status); }

static bool apply_file(bool on) {
    transfer(component::disable, nullptr, 0);
    if (!on) return true;
    static uint8_t raw[component::file_bytes + 1];
    static component::Table table;
    int size = FileLoad(config.path, raw, sizeof(raw));
    if (size != component::file_bytes || !component::parse(raw, size, table)) return false;
    return component::upload(table, transfer, [](){ usleep(1000); });
}

void component_init() {
    supported = user_io_core_type() == CORE_TYPE_8BIT && spi_uio_cmd(component::capability) == 0xc301;
    extended = supported && (status() >> 8) == 0xc3;
    failed = false;
    memset(&config, 0, sizeof(config));
    if (!supported) return;
    snprintf(config_name, sizeof(config_name), "%.150s_component.cfg", user_io_get_core_name());
    if (FileLoadConfig(config_name, &config, sizeof(config)) != sizeof(config) ||
        config.enabled > 1 || !memchr(config.path, 0, sizeof(config.path)))
        memset(&config, 0, sizeof(config));
    failed = !apply_file(config.enabled);
    if (failed) printf("Component LUT unavailable: %s\n", config.path);
}

bool component_supported() { return supported; }
bool component_enabled() {
    if (!supported) return false;
    uint16_t s = status();
    return (s & valid) && (s & (extended ? requested : ack));
}
const char *component_path() { return config.path; }

const char *component_status() {
    if (!supported) return "Unsupported";
    uint16_t s = status();
    if (failed || (s & error)) return "Load failed";
    if (s & loading) return "Uploading";
    if (!(s & valid)) return "No LUT";
    if (!extended) return (s & ack) ? "On (unconfirmed)" : "Pending";
    if (s & active) return "Active";
    if (!(s & requested)) return "Loaded, off";
    return (s & eligible) ? "Pending" : "Mode bypass";
}
static bool save(bool on, bool success) {
    failed = !success;
    config.enabled = success && on;
    return FileSaveConfig(config_name, &config, sizeof(config)) == sizeof(config) && success;
}

bool component_set(const char *path, bool on) {
    if (!supported || strlen(path) >= sizeof(config.path)) return false;
    if (path != config.path) strcpy(config.path, path);
    return save(on, apply_file(on));
}
bool component_toggle() {
    if (!supported) return false;
    uint16_t s = status();
    if (!extended || !(s & valid)) return component_set(config.path, !component_enabled());
    bool on = !(s & requested);
    uint16_t action = on ? 0x4f4e : 0x4f46;
    transfer(component::capability, &action, 1);
    for (unsigned ms = 0; ms < 500; ++ms) {
        s = status();
        if (!(s & valid) || (s & error)) break;
        if (on ? (s & ack) && (s & requested) : (s & ready)) return save(on, true);
        usleep(1000);
    }
    transfer(component::disable, nullptr, 0);
    return save(false, false);
}
