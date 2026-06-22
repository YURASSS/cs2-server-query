#pragma once

#include <cstdint>
#include <cstring>
#include <stdexcept>
#include <string>
#include <vector>

namespace csq {

// Thrown when a read would run past the end of the buffer.
class ParseError : public std::runtime_error {
public:
    explicit ParseError(const std::string& what) : std::runtime_error(what) {}
};

// Little-endian, bounds-checked reader over a byte buffer.
//
// The A2S protocol is a packed little-endian binary format, so the whole parser
// is built on top of this single primitive. Every read validates that enough
// bytes remain before touching memory, which keeps the higher-level parsing code
// free of manual offset bookkeeping and immune to malformed/short responses.
class ByteReader {
public:
    explicit ByteReader(const std::vector<uint8_t>& data) : data_(data) {}

    std::size_t remaining() const { return data_.size() - pos_; }
    std::size_t position() const { return pos_; }
    bool eof() const { return pos_ >= data_.size(); }

    void skip(std::size_t n) {
        require(n);
        pos_ += n;
    }

    uint8_t read_u8() {
        require(1);
        return data_[pos_++];
    }

    int8_t read_i8() { return static_cast<int8_t>(read_u8()); }

    uint16_t read_u16() {
        require(2);
        uint16_t v = static_cast<uint16_t>(data_[pos_]) |
                     (static_cast<uint16_t>(data_[pos_ + 1]) << 8);
        pos_ += 2;
        return v;
    }

    int16_t read_i16() { return static_cast<int16_t>(read_u16()); }

    uint32_t read_u32() {
        require(4);
        uint32_t v = static_cast<uint32_t>(data_[pos_]) |
                     (static_cast<uint32_t>(data_[pos_ + 1]) << 8) |
                     (static_cast<uint32_t>(data_[pos_ + 2]) << 16) |
                     (static_cast<uint32_t>(data_[pos_ + 3]) << 24);
        pos_ += 4;
        return v;
    }

    int32_t read_i32() { return static_cast<int32_t>(read_u32()); }

    uint64_t read_u64() {
        require(8);
        uint64_t v = 0;
        for (int i = 0; i < 8; ++i) {
            v |= static_cast<uint64_t>(data_[pos_ + i]) << (8 * i);
        }
        pos_ += 8;
        return v;
    }

    float read_f32() {
        uint32_t bits = read_u32();
        float f;
        std::memcpy(&f, &bits, sizeof(f));
        return f;
    }

    // Reads a null-terminated UTF-8 string (the Valve "string" type).
    std::string read_string() {
        std::string out;
        while (true) {
            uint8_t c = read_u8();
            if (c == 0) break;
            out.push_back(static_cast<char>(c));
        }
        return out;
    }

private:
    void require(std::size_t n) const {
        if (pos_ + n > data_.size()) {
            throw ParseError("unexpected end of packet while reading " +
                             std::to_string(n) + " byte(s)");
        }
    }

    const std::vector<uint8_t>& data_;
    std::size_t pos_ = 0;
};

}  // namespace csq
