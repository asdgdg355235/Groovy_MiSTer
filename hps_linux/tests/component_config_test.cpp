// Exercise the production selection and persistence code with host-side file and UIO fixtures.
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

static std::map<std::string,std::vector<uint8_t>> files;
static bool capable=true, loaded=false;
static unsigned chunks=0;
static char core[64]="Groovy";
char *user_io_get_core_name(int) { return core; }
uint16_t spi_uio_cmd_cont(uint16_t command) {
    switch (command) {
    case component::capability: return capable ? 0xc301 : 0;
    case component::status: return loaded ? 9 : 2;
    case component::disable: loaded=false; break;
    case component::begin: chunks=0; break;
    case component::data: ++chunks; break;
    case component::commit: loaded=chunks==154; break;
    }
    return 0;
}
uint16_t spi_uio_cmd(uint16_t cmd) { return spi_uio_cmd_cont(cmd); }
uint16_t fpga_spi(uint16_t) { return 0; }
void DisableIO() {}
int FileLoad(const char *path, void *out, int size) {
    const auto &content=files[path];
    size_t n=std::min(content.size(),size_t(size));
    if (n) memcpy(out,content.data(),n);
    return int(n);
}
int FileLoadConfig(const char *path,void *out,int size) { return FileLoad(path,out,size); }
int FileSaveConfig(const char *path,void *data,int size) {
    auto p=static_cast<uint8_t *>(data);
    files[path].assign(p,p+size);
    return size;
}
int main(int argc,char **argv) {
    assert(argc==2);
    std::ifstream input(argv[1],std::ios::binary);
    files["gamma/display.mcl"]={std::istreambuf_iterator<char>(input),{}};
    component_init();
    assert(component_supported() && !component_enabled());
    assert(component_set("gamma/display.mcl",true));
    assert(component_enabled());
    loaded=false; // External reset while Main is running
    assert(!component_enabled());
    component_init();
    assert(component_enabled());
    strcpy(core,"AnotherCore");
    component_init();
    assert(!component_enabled() && !*component_path());
    strcpy(core,"Groovy");
    component_init();
    assert(component_enabled() && !strcmp(component_path(),"gamma/display.mcl"));
    files["gamma/display.mcl"].pop_back();
    assert(!component_set(component_path(),true) && !component_enabled());
    capable=false;
    component_init();
    assert(!component_supported() && !component_enabled());
}
