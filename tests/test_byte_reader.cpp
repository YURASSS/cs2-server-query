// Minimal dependency-free tests for the binary parsing core.
// Run via CTest: `ctest --test-dir build` after building.

#include <cassert>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <vector>

#include "csq/byte_reader.hpp"

namespace {

int failures = 0;

#define CHECK(cond)                                                      \
    do {                                                                 \
        if (!(cond)) {                                                   \
            std::cerr << "FAIL: " << #cond << " (line " << __LINE__      \
                      << ")\n";                                          \
            ++failures;                                                  \
        }                                                                \
    } while (0)

void test_integer_reads() {
    // Little-endian on the wire.
    std::vector<uint8_t> data = {0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07};
    csq::ByteReader r(data);
    CHECK(r.read_u8() == 0x01);
    CHECK(r.read_u16() == 0x0302);
    CHECK(r.read_u32() == 0x07060504u);
    CHECK(r.eof());
}

void test_string_read() {
    std::vector<uint8_t> data = {'d', 'e', '_', 'd', 'u', 's', 't', '2', 0,
                                 'x'};
    csq::ByteReader r(data);
    CHECK(r.read_string() == "de_dust2");
    CHECK(r.read_u8() == 'x');  // reading continues right after the null
}

void test_float_read() {
    // 1.0f == 0x3F800000 little-endian.
    std::vector<uint8_t> data = {0x00, 0x00, 0x80, 0x3F};
    csq::ByteReader r(data);
    CHECK(std::fabs(r.read_f32() - 1.0f) < 1e-6f);
}

void test_bounds_checking() {
    std::vector<uint8_t> data = {0x01};
    csq::ByteReader r(data);
    r.read_u8();
    bool threw = false;
    try {
        r.read_u32();  // nothing left -> must throw, not read garbage
    } catch (const csq::ParseError&) {
        threw = true;
    }
    CHECK(threw);
}

void test_unterminated_string_throws() {
    std::vector<uint8_t> data = {'a', 'b', 'c'};  // no null terminator
    csq::ByteReader r(data);
    bool threw = false;
    try {
        r.read_string();
    } catch (const csq::ParseError&) {
        threw = true;
    }
    CHECK(threw);
}

}  // namespace

int main() {
    test_integer_reads();
    test_string_read();
    test_float_read();
    test_bounds_checking();
    test_unterminated_string_throws();

    if (failures == 0) {
        std::cout << "all tests passed\n";
        return 0;
    }
    std::cerr << failures << " test(s) failed\n";
    return 1;
}
