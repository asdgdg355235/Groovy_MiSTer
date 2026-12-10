// Compile with the production parser/uploader; emit the bus traffic for RTL replay.
#include "../src/component_file.h"
#include <fstream>
#include <iostream>
#include <vector>
#include <iterator>
#include <cstdlib>

static bool supported=true, stalled=false, committed=false;
static uint16_t transfer(component::Command cmd,const uint16_t *words,size_t size) {
    if (cmd==component::disable) committed=false;
    if (cmd==component::commit) committed=true;
    uint16_t reply=0;
    if (cmd==component::capability) reply=supported ? 0xc301 : 0;
    if (cmd==component::status) reply=stalled ? 0 : committed ? 9 : 2;
    if (supported && !stalled) {
        std::cout<<unsigned(cmd)<<" "<<size<<" "<<reply;
        for (size_t i=0;i<size;++i) std::cout<<" "<<words[i];
        std::cout<<"\n";
    }
    return reply;
}
int main(int argc,char **argv) {
    if (argc!=2) return 1;
    std::ifstream file(argv[1],std::ios::binary);
    std::vector<uint8_t> raw((std::istreambuf_iterator<char>(file)),{});
    component::Table table;
    if (!component::parse(raw.data(),raw.size(),table)) return 2;
    auto wait=[](){};
    supported=false;
    if (component::upload(table,transfer,wait)) return 3;
    supported=true; stalled=true;
    if (component::upload(table,transfer,wait)) return 4;
    stalled=false;
    return component::upload(table,transfer,wait) ? 0 : 5;
}
