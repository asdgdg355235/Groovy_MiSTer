// Run the production persistence and capability paths against simulated v1 and extended cores.
#include "../src/component_config.h"
#include "../src/component_file.h"
#include <algorithm>
#include <cassert>
#include <cstring>
#include <fstream>
#include <iterator>
#include <map>
#include <string>
#include <vector>

static std::map<std::string, std::vector<uint8_t>> files;
static bool capable=true, extended=false, loaded=false, enabled=false, eligible=true, uploading=false;
static unsigned chunks=0, starts=0;
static uint16_t command;
static unsigned char type=0xa4;
unsigned char user_io_core_type() { return type; }
static char core[64]="Groovy";

char *user_io_get_core_name(int) { return core; }
uint16_t spi_uio_cmd_cont(uint16_t cmd) {
    command=cmd;
    if (cmd==component::capability) return capable ? 0xc301 : 0;
    assert(capable);
    switch (cmd) {
    case component::status:
        return (extended ? 0xc300 | ((enabled && eligible)<<7) | (eligible<<6) | (enabled<<5) : 0)
            | (loaded<<3) | (uploading<<2) | ((!enabled)<<1) | enabled;
    case component::disable: loaded=enabled=uploading=false; break;
    case component::begin: ++starts; chunks=0; uploading=true; break;
    case component::data: assert(uploading); ++chunks; break;
    case component::commit: loaded=enabled=chunks==154; uploading=false; break;
    }
    return 0;
}
uint16_t spi_uio_cmd(uint16_t cmd) { return spi_uio_cmd_cont(cmd); }
uint16_t fpga_spi(uint16_t w) {
    if(command==component::capability) {
        assert(extended && loaded && (w==0x4f4e || w==0x4f46));
        enabled=w==0x4f4e;
    }
    return 0;
}
void DisableIO() {}
int FileLoad(const char *path, void *out, int size) {
    const auto &bytes=files[path];
    size_t n=std::min(bytes.size(),size_t(size));
    if(n) memcpy(out,bytes.data(),n);
    return int(n);
}
int FileLoadConfig(const char *p,void *out,int n) { return FileLoad(p,out,n); }
int FileSaveConfig(const char *p,void *data,int n) {
    auto bytes=static_cast<uint8_t *>(data);
    files[p].assign(bytes,bytes+n);
    return n;
}
static void state(const char *expected) { assert(std::string(component_status())==expected); }
int main(int argc,char **argv) {
    assert(argc==2);
    std::ifstream stream(argv[1],std::ios::binary);
    const char *file="gamma/display.mcl";
    files[file]={std::istreambuf_iterator<char>(stream),{}};
    assert(files[file].size()==component::file_bytes);
    component_init(); state("No LUT");
    assert(component_set(file,true) && component_enabled()); state("On (unconfirmed)");
    assert(component_toggle() && !component_enabled()); state("No LUT");
    assert(component_toggle()); state("On (unconfirmed)");

    strcpy(core,"NES"); extended=true;
    component_init(); state("No LUT"); assert(!*component_path());
    uploading=true; state("Uploading"); uploading=false;
    assert(component_set(file,true)); state("Active");
    eligible=false; state("Mode bypass"); assert(component_enabled());
    eligible=true; state("Active");
    auto uploads=starts;
    for(int i=0;i<10;++i) {
        assert(component_toggle() && !component_enabled()); state("Loaded, off");
        assert(component_toggle() && component_enabled()); state("Active");
    }
    assert(starts==uploads);
    assert(component_toggle()); component_init(); state("No LUT");
    assert(!strcmp(component_path(), file) && !component_enabled());
    assert(component_toggle()); state("Active");
    loaded=enabled=false; state("No LUT"); // external reset
    component_init(); state("Active");
    files[file].pop_back();
    assert(!component_set(file,true)); state("Load failed");
    assert(!loaded && !enabled);
    capable=false; component_init(); state("Unsupported");
    assert(!component_supported() && !component_enabled() && !*component_path());
    type=0x55; capable=true; component_init(); state("Unsupported");
    type=0xa4; capable=true; extended=false; strcpy(core,"Groovy");
    files[file].clear();
    std::ifstream original(argv[1],std::ios::binary);
    files[file]={std::istreambuf_iterator<char>(original),{}};
    component_init(); state("On (unconfirmed)");
    files["Groovy_component.cfg"]={0xff,0};
    component_init(); state("No LUT"); assert(!*component_path());
    puts("PASS v1 and extended core status, restart, reload, 20 retained-table toggles and core switches");
}
