#pragma once
#include <array>
#include <cstddef>
#include <cstdint>

namespace component {
constexpr unsigned entries = 17*17*17;
constexpr unsigned file_bytes = 16 + entries*6;
struct Table {
    std::array<uint16_t, entries*3> words;
    uint32_t crc;
};
bool parse(const uint8_t *bytes, size_t size, Table &table);
enum Command : uint16_t { capability=0x6d, status, begin, data, commit, disable };
using Transfer = uint16_t (*)(Command, const uint16_t *, size_t);
bool upload(const Table &table, Transfer transfer, void (*wait_ms)());
}
