#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace sampde::net {

// Bit stream compatible with the RakNet 2.x BitStream that SA-MP uses: bits are
// packed most significant bit first, multi-byte values keep x86 (little-endian)
// byte order, and "compressed" integers drop leading zero bytes.
class BitStream {
public:
    BitStream() = default;
    BitStream(const uint8_t* data, size_t bytes);
    // A stream holding exactly `bits` bits of `data` (RPC payloads are not byte sized).
    static BitStream from_bits(const uint8_t* data, size_t bits);

    // ---- writing
    void write_bit(bool value);
    // Writes `count` bits from `in`. right_aligned: in a partial last byte the bits
    // sit at the low end (user data); false means they sit at the high end (stream data).
    void write_bits(const uint8_t* in, size_t count, bool right_aligned = true);
    void write_u8(uint8_t v) { write_bits(&v, 8); }
    void write_u16(uint16_t v);
    void write_u32(uint32_t v);
    void write_float(float v);
    void write_bytes(const void* data, size_t bytes);
    void write_compressed(uint32_t value, int size_bytes);
    void write_compressed_u16(uint16_t v) { write_compressed(v, 2); }
    void write_compressed_u32(uint32_t v) { write_compressed(v, 4); }
    void align_write();
    void write_aligned_bytes(const void* data, size_t bytes);
    // Appends the used bits of another stream.
    void write_stream(const BitStream& other);
    void write_str8(const std::string& s);   // u8 length + bytes
    void write_str32(const std::string& s);  // u32 length + bytes

    // ---- reading (false when the stream is too short)
    bool read_bit(bool& value);
    bool read_bits(uint8_t* out, size_t count, bool align_right = true);
    bool read_u8(uint8_t& v) { return read_bits(&v, 8); }
    bool read_u16(uint16_t& v);
    bool read_u32(uint32_t& v);
    bool read_float(float& v);
    bool read_bytes(void* out, size_t bytes);
    bool read_compressed(uint32_t& value, int size_bytes);
    bool read_compressed_u16(uint16_t& v);
    bool read_compressed_u32(uint32_t& v) { return read_compressed(v, 4); }
    void align_read();
    bool read_aligned_bytes(void* out, size_t bytes);
    bool read_str8(std::string& s);
    bool read_str16(std::string& s, size_t max_len = 4096);
    bool read_str32(std::string& s, size_t max_len = 4096);
    bool skip_bits(size_t count);

    size_t bits() const { return bits_; }
    size_t bytes() const { return (bits_ + 7) / 8; }
    size_t read_pos() const { return rd_; }
    size_t unread_bits() const { return bits_ > rd_ ? bits_ - rd_ : 0; }
    const uint8_t* data() const { return buf_.data(); }

private:
    void reserve_bits(size_t count);

    std::vector<uint8_t> buf_;
    size_t bits_ = 0;  // bits written
    size_t rd_ = 0;    // read offset in bits
};

}  // namespace sampde::net
