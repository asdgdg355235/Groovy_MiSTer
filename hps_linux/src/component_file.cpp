#include "component_file.h"
#include <algorithm>
#include <cstring>

namespace component {
static uint32_t le32(const uint8_t *p) {
    return uint32_t(p[0]) | uint32_t(p[1])<<8 | uint32_t(p[2])<<16 | uint32_t(p[3])<<24;
}
bool parse(const uint8_t *p, size_t size, Table &table) {
    const uint8_t header[] = {'M','C','L','3',1,17,12,3};
    if (size != file_bytes || memcmp(p,header,sizeof(header)) || le32(p+8)!=entries*6) return false;
    uint32_t crc = ~uint32_t(0);
    for (size_t i=16; i<size; ++i) {
        crc ^= p[i];
        for (int bit=0; bit<8; ++bit) crc = (crc>>1) ^ ((crc&1) ? 0xedb88320U : 0U);
    }
    if (~crc != le32(p+12)) return false;
    for (size_t i=0; i<table.words.size(); ++i) {
        uint16_t word = p[16+2*i] | (uint16_t(p[17+2*i])<<8);
        if (word>4095) return false;
        table.words[i] = word;
    }
    table.crc = ~crc;
    return true;
}
bool upload(const Table &table, Transfer tx, void (*wait_ms)()) {
    if (tx(capability,nullptr,0)!=0xc301) return false;
    tx(disable,nullptr,0);
    for (unsigned ms=0; !(tx(status,nullptr,0)&2); ++ms) {
        if (ms>=500) return false;
        wait_ms();
    }
    tx(begin,nullptr,0);
    for (unsigned offset=0; offset<entries; offset+=32) {
        uint16_t chunk[97];
        chunk[0]=offset;
        size_t n=3*std::min(32U,entries-offset);
        std::copy_n(table.words.data()+3*offset,n,chunk+1);
        tx(data,chunk,n+1);
    }
    uint16_t crc[]={uint16_t(table.crc),uint16_t(table.crc>>16)};
    tx(commit,crc,2);
    for (unsigned ms=0; ms<500; ++ms) {
        uint16_t state=tx(status,nullptr,0);
        if ((state&0x19)==9) return true;
        if (!(state&8) || (state&16)) break;
        wait_ms();
    }
    tx(disable,nullptr,0);
    return false;
}
}
