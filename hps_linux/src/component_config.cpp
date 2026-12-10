#include "component_config.h"
#include "component_file.h"
#include "spi.h"
#include "file_io.h"
#include "user_io.h"
#include <cstdio>
#include <cstring>
#include <unistd.h>

static struct { uint8_t enabled; char path[1024]; } config;
static char config_name[180];
static bool supported, active;
static uint16_t transfer(component::Command cmd, const uint16_t *words, size_t size) {
    uint16_t reply=spi_uio_cmd_cont(cmd);
    for (size_t i=0; i<size; ++i) spi_w(words[i]);
    DisableIO();
    return reply;
}
static bool apply(bool on) {
    active=false;
    if (!supported) return false;
    transfer(component::disable,nullptr,0);
    if (!on) return true;
    static uint8_t raw[component::file_bytes+1];
    static component::Table table;
    int size=FileLoad(config.path,raw,sizeof(raw));
    if (size!=component::file_bytes || !component::parse(raw,size,table)) return false;
    active=component::upload(table,transfer,[](){ usleep(1000); });
    return active;
}
void component_init() {
    supported=spi_uio_cmd(component::capability)==0xc301;
    active=false;
    memset(&config,0,sizeof(config));
    if (!supported) return;
    snprintf(config_name,sizeof(config_name),"%.150s_component.cfg",user_io_get_core_name());
    if (FileLoadConfig(config_name,&config,sizeof(config))!=sizeof(config) ||
        config.enabled>1 || !memchr(config.path,0,sizeof(config.path))) memset(&config,0,sizeof(config));
    if (!apply(config.enabled)) printf("Component LUT unavailable: %s\n",config.path);
}
bool component_supported() { return supported; }
bool component_enabled() {
    // An FPGA reset can invalidate the table while this Main process keeps running.
    return supported && (transfer(component::status,nullptr,0) & 9) == 9;
}
const char *component_path() { return config.path; }
bool component_set(const char *path, bool on) {
    if (!supported || strlen(path)>=sizeof(config.path)) return false;
    if (path!=config.path) strcpy(config.path,path);
    bool success=apply(on);
    config.enabled=active;
    return FileSaveConfig(config_name,&config,sizeof(config))==sizeof(config) && success;
}
