// Parser tests built from synthetic ROM images. No NVIDIA data is included.

#include "nvbios_reader.hpp"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

int failures = 0;

void expect(bool condition, const std::string& message) {
    if (!condition) {
        ++failures;
        std::cerr << "FAILED: " << message << '\n';
    }
}

void expect_equal(
    const std::string& actual, const std::string& expected, const std::string& message) {
    expect(actual == expected, message + ": got '" + actual + "', expected '" + expected + "'");
}

class Rom {
public:
    explicit Rom(std::size_t size) : data(size, 0) {}

    void u8(std::size_t offset, std::uint32_t value) {
        data.at(offset) = static_cast<std::uint8_t>(value & 0xFFU);
    }
    void u16(std::size_t offset, std::uint32_t value) {
        u8(offset, value);
        u8(offset + 1, value >> 8U);
    }
    void u32(std::size_t offset, std::uint32_t value) {
        u16(offset, value);
        u16(offset + 2, value >> 16U);
    }
    void bytes(std::size_t offset, const std::vector<std::uint8_t>& values) {
        for (std::size_t i = 0; i < values.size(); ++i) u8(offset + i, values[i]);
    }

    std::vector<std::uint8_t> data;
};

constexpr std::size_t legacy_base = 0x400;
constexpr std::size_t legacy_length = 0x1000;
constexpr std::size_t uefi_length = 0x400;

void add_image(Rom& rom, std::size_t base, std::size_t length, std::uint8_t code_type) {
    rom.bytes(base, {0x55, 0xAA});
    rom.u16(base + 0x18, 0x40);
    rom.bytes(base + 0x40, {'P', 'C', 'I', 'R'});
    rom.u16(base + 0x44, 0x10DE);
    rom.u16(base + 0x46, 0x2B85);
    rom.u16(base + 0x50, static_cast<std::uint32_t>(length / 512));
    rom.u8(base + 0x54, code_type);
}

// Three memory groups, four clock ranges, and timing data placed after the UEFI
// image so that the pointer adjustment is exercised.
Rom make_rom(
    std::uint8_t family, std::uint8_t die, const std::vector<std::uint32_t>& descriptors) {
    Rom rom(0x3000);
    add_image(rom, legacy_base, legacy_length, 0);
    add_image(rom, legacy_base + legacy_length, uefi_length, 3);

    const std::size_t bit = legacy_base + 0x100;
    rom.bytes(bit, {0xFF, 0xB8, 'B', 'I', 'T', 0, 0, 1, 12, 6, 3});
    const auto token = [&](std::size_t index, char id, std::uint8_t version,
                           std::uint16_t length, std::uint16_t pointer) {
        const std::size_t offset = bit + 12 + index * 6;
        rom.u8(offset, static_cast<std::uint8_t>(id));
        rom.u8(offset + 1, version);
        rom.u16(offset + 2, length);
        rom.u16(offset + 4, pointer);
    };
    token(0, 'i', 2, 16, 0x200);
    token(1, 'M', 2, 5, 0x220);
    token(2, 'P', 2, 12, 0x240);

    rom.bytes(legacy_base + 0x200, {0x00, 0x2E, die, family, 0xCF});

    // Codes 0-7 select groups 0-2 in turn; codes 8-10 repeat groups 0-2.
    rom.u8(legacy_base + 0x220, 11);
    rom.u16(legacy_base + 0x221, 0x260);
    rom.u16(legacy_base + 0x223, 0x280);
    rom.bytes(legacy_base + 0x260, {0, 1, 2, 3, 3, 3, 3, 3, 0, 1, 2});
    rom.bytes(legacy_base + 0x280,
              {0x10, 7, 22, static_cast<std::uint8_t>(descriptors.size())});
    for (std::size_t i = 0; i < descriptors.size(); ++i) {
        rom.u32(legacy_base + 0x287 + i * 22, descriptors[i]);
    }

    constexpr std::uint32_t map_pointer = 0x1100;
    constexpr std::uint32_t table_pointer = 0x1200;
    rom.u32(legacy_base + 0x244, map_pointer);
    rom.u32(legacy_base + 0x248, table_pointer);

    const std::size_t map = legacy_base + map_pointer + uefi_length;
    rom.bytes(map, {0x11, 6, 4, 1, 4, 5});
    const std::vector<std::vector<std::uint32_t>> ranges{
        {0, 540, 0, 2, 0xFF, 3},
        {541, 1249, 1, 1, 0xFF, 2},
        {2005, 14749, 2, 0, 0xFF, 1},
        {14750, 19999, 3, 0xFF, 0xFF, 0},
        {0, 0, 0, 0, 0, 0},
    };
    for (std::size_t i = 0; i < ranges.size(); ++i) {
        rom.u16(map + 6 + i * 8, ranges[i][0]);
        rom.u16(map + 8 + i * 8, ranges[i][1]);
        for (std::size_t group = 0; group < 4; ++group) {
            rom.u8(map + 10 + i * 8 + group, ranges[i][2 + group]);
        }
    }

    const std::size_t table = legacy_base + table_pointer + uefi_length;
    rom.bytes(table, {0x20, 6, 24, 0, 0, 4});
    const std::vector<std::uint32_t> rc{5, 9, 79, 84};
    for (std::size_t i = 0; i < rc.size(); ++i) rom.u32(table + 6 + i * 24, rc[i]);
    return rom;
}

nvbr::Document inspect(const Rom& rom) {
    const auto path = std::filesystem::temp_directory_path() / "nvbr-synthetic-test.rom";
    {
        std::ofstream output(path, std::ios::binary);
        output.write(reinterpret_cast<const char*>(rom.data.data()),
                     static_cast<std::streamsize>(rom.data.size()));
    }
    try {
        auto document = nvbr::inspect_vbios(path);
        std::filesystem::remove(path);
        return document;
    } catch (...) {
        std::filesystem::remove(path);
        throw;
    }
}

const std::vector<std::uint32_t> gddr7_descriptors{
    0x0360100D, // Samsung, 16 Gbit
    0x0360F11D, // Micron, 16 Gbit
    0x0360622D, // Hynix, 16 Gbit
    0x0000033F, // Skip
};

void test_blackwell() {
    const auto document = inspect(make_rom(0x98, 0x02, gddr7_descriptors));
    expect_equal(document.chip, "GB202", "chip");
    expect_equal(document.vbios_version, "98.02.2E.00.CF", "VBIOS version");
    expect(document.memory.size() == 4, "four memory entries");
    if (document.memory.size() != 4) return;

    const auto& samsung = document.memory[0];
    expect_equal(samsung.type, "GDDR7", "memory type");
    expect_equal(samsung.vendor, "Samsung", "vendor");
    expect_equal(samsung.density, "16 Gbit", "density");
    expect_equal(samsung.organization, "single-sided (inferred)", "organization");
    expect_equal(samsung.physical_straps, "0: L/L/L (00000), 8: L/L/M? (01000)", "straps");
    expect_equal(samsung.coverage, "FULL", "rising timings");
    expect_equal(document.memory[1].coverage, "PARTIAL, OUT OF ORDER", "falling timings");
    expect_equal(document.memory[2].coverage, "EMPTY (all FF)", "empty timings");
    expect(document.memory[3].skipped, "skip entry");
    expect_equal(document.memory[3].coverage, "N/A", "skip entry coverage");
    expect(samsung.timings.size() == 5 && samsung.timings[2].device_high_mhz == 14749.0 / 8.0,
           "GDDR7 device clock is MCLK/8");

    for (const auto& strap : document.strap_translation) {
        const bool confirmed = strap.physical_code <= 4 || strap.physical_code == 7;
        expect(strap.levels_inferred != confirmed,
               "inferred level flag for code " + std::to_string(strap.physical_code));
    }
}

void test_blackwell_other_chips() {
    // A double-sided card: codes seen on RTX 5060 Ti 16 GB and RTX PRO 6000 Blackwell ROMs.
    const auto document = inspect(make_rom(0x98, 0x06, {
        0x0260100D, 0x0A60611D, 0x0270144D, 0x0000033F}));
    expect_equal(document.chip, "GB206", "chip");
    expect_equal(document.memory.at(0).organization, "double-sided clamshell (inferred)", "GDDR7 organization 2");
    expect_equal(document.memory.at(1).vendor, "Hynix", "vendor with bit 27 set");
    expect_equal(document.memory.at(1).organization, "double-sided clamshell (inferred)", "organization ignores bit 27");
    expect_equal(document.memory.at(2).density, "24 Gbit (inferred)", "GDDR7 density 7");
    expect_equal(inspect(make_rom(0x98, 0x07, gddr7_descriptors)).chip, "GB207", "GB207");
    expect_equal(inspect(make_rom(0x98, 0x03, gddr7_descriptors)).chip, "GB203", "GB203");
    expect_equal(inspect(make_rom(0x98, 0x05, gddr7_descriptors)).chip, "GB205", "GB205");
    expect_equal(inspect(make_rom(0x98, 0x08, gddr7_descriptors)).chip, "Unknown (BIOS code 0x9808)", "unknown chip stays unknown");
}

void test_older_chips() {
    const auto pascal = inspect(make_rom(0x86, 0x02, {0x0350F008, 0x0000033F}));
    expect_equal(pascal.chip, "GP102", "GP102");
    expect_equal(pascal.memory.at(0).type, "GDDR5X", "GDDR5X type");
    expect_equal(pascal.memory.at(0).density, "8 Gbit", "GDDR5X density");
    const auto volta = inspect(make_rom(0x88, 0x00, {0x03301006, 0x0000033F}));
    expect_equal(volta.chip, "GV100", "GV100");
    expect_equal(volta.memory.at(0).type, "HBM2", "HBM2 type");
    expect_equal(volta.memory.at(0).density, "Undecoded 0x3", "HBM2 density is not decoded");
    expect_equal(inspect(make_rom(0x92, 0x00, {0x04A31886, 0x0000033F})).chip, "GA100", "GA100");
    // Density 7 is only given a meaning on GDDR7.
    expect_equal(inspect(make_rom(0x94, 0x04, {0x02701009, 0x0000033F})).memory.at(0).density,
                 "Unknown 0x7", "density 7 on GDDR6");
}

void test_earlier_generation_unchanged() {
    const auto document = inspect(make_rom(0x94, 0x04, {
        0x02501009, 0x0250F119, 0x02506229, 0x0000033F}));
    expect_equal(document.chip, "GA104", "chip");
    expect_equal(document.memory.at(0).type, "GDDR6", "GDDR6 type");
    expect_equal(document.memory.at(0).organization, "x16 / single-sided", "GDDR6 organization");
    expect_equal(document.memory.at(0).physical_straps,
                 "0: L/L/L (00000), 8: L/L/M (01000)", "GDDR6 straps");
    for (const auto& strap : document.strap_translation) {
        expect(!strap.levels_inferred, "no inferred levels before Blackwell");
    }
}

void test_truncated_rom() {
    for (const std::size_t size : {std::size_t{1}, std::size_t{0x410}, std::size_t{0x520},
                                   std::size_t{0x690}, std::size_t{0x13FF}}) {
        Rom rom = make_rom(0x98, 0x02, gddr7_descriptors);
        rom.data.resize(size);
        bool rejected = false;
        try {
            static_cast<void>(inspect(rom));
        } catch (const std::exception&) {
            rejected = true;
        }
        expect(rejected, "truncated ROM of " + std::to_string(size) + " bytes is rejected");
    }
    // Losing only the timing data must not lose the strap table.
    Rom rom = make_rom(0x98, 0x02, gddr7_descriptors);
    rom.data.resize(legacy_base + legacy_length + uefi_length);
    const auto document = inspect(rom);
    expect_equal(document.memory.at(0).coverage, "UNAVAILABLE", "missing timing table");
    expect(document.strap_translation.size() == 11, "straps survive a missing timing table");
}

} // namespace

int main() {
    try {
        test_blackwell();
        test_blackwell_other_chips();
        test_older_chips();
        test_earlier_generation_unchanged();
        test_truncated_rom();
    } catch (const std::exception& error) {
        std::cerr << "FAILED: unexpected exception: " << error.what() << '\n';
        return 1;
    }
    if (failures == 0) std::cout << "All parser tests passed\n";
    return failures == 0 ? 0 : 1;
}
