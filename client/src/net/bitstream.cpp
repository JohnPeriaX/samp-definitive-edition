#include "net/bitstream.h"

#include <cstring>

namespace sampde::net {

BitStream::BitStream(const uint8_t* data, size_t bytes) : buf_(data, data + bytes), bits_(bytes * 8) {}

BitStream BitStream::from_bits(const uint8_t* data, size_t bits) {
    BitStream s;
    s.write_bits(data, bits, false);
    return s;
}

void BitStream::reserve_bits(size_t count) {
    const size_t need = (bits_ + count + 7) / 8;
    if (buf_.size() < need) buf_.resize(need, 0);
}

void BitStream::write_bit(bool value) {
    reserve_bits(1);
    if (value) buf_[bits_ >> 3] |= static_cast<uint8_t>(0x80 >> (bits_ & 7));
    ++bits_;
}

void BitStream::write_bits(const uint8_t* in, size_t count, bool right_aligned) {
    if (count == 0) return;
    reserve_bits(count);
    int left = static_cast<int>(count);
    size_t off = 0;
    while (left > 0) {
        uint8_t b = in[off];
        if (left < 8) {
            if (right_aligned) b = static_cast<uint8_t>(b << (8 - left));
            b &= static_cast<uint8_t>(0xFF << (8 - left));
        }
        const int mod = static_cast<int>(bits_ & 7);
        uint8_t* dst = &buf_[bits_ >> 3];
        if (mod == 0) {
            *dst = b;
        } else {
            *dst |= static_cast<uint8_t>(b >> mod);
            const int n = left < 8 ? left : 8;
            if (8 - mod < n) dst[1] = static_cast<uint8_t>(b << (8 - mod));
        }
        bits_ += left >= 8 ? 8 : static_cast<size_t>(left);
        left -= 8;
        ++off;
    }
}

void BitStream::write_u16(uint16_t v) {
    uint8_t b[2];
    std::memcpy(b, &v, 2);
    write_bits(b, 16);
}

void BitStream::write_u32(uint32_t v) {
    uint8_t b[4];
    std::memcpy(b, &v, 4);
    write_bits(b, 32);
}

void BitStream::write_float(float v) {
    uint32_t u;
    std::memcpy(&u, &v, 4);
    write_u32(u);
}

void BitStream::write_bytes(const void* data, size_t bytes) {
    write_bits(static_cast<const uint8_t*>(data), bytes * 8);
}

// RakNet BitStream::WriteCompressed for unsigned data: from the top byte down, a 1 bit
// stands for a zero byte; the first non-zero byte ends it with a 0 bit and the raw
// remaining bytes. The last byte is sent as 1 + low nibble when its high nibble is 0.
void BitStream::write_compressed(uint32_t value, int size_bytes) {
    uint8_t in[4];
    std::memcpy(in, &value, 4);
    int cur = size_bytes - 1;
    while (cur > 0) {
        if (in[cur] == 0) {
            write_bit(true);
        } else {
            write_bit(false);
            write_bits(in, static_cast<size_t>(cur + 1) * 8);
            return;
        }
        --cur;
    }
    if ((in[0] & 0xF0) == 0) {
        write_bit(true);
        write_bits(in, 4);
    } else {
        write_bit(false);
        write_bits(in, 8);
    }
}

void BitStream::align_write() {
    bits_ = (bits_ + 7) & ~static_cast<size_t>(7);
    if (buf_.size() < bits_ / 8) buf_.resize(bits_ / 8, 0);
}

void BitStream::write_aligned_bytes(const void* data, size_t bytes) {
    align_write();
    write_bytes(data, bytes);
}

void BitStream::write_stream(const BitStream& other) {
    write_bits(other.data(), other.bits(), false);
}

void BitStream::write_str8(const std::string& s) {
    const size_t n = s.size() > 255 ? 255 : s.size();
    write_u8(static_cast<uint8_t>(n));
    if (n) write_bytes(s.data(), n);
}

void BitStream::write_str32(const std::string& s) {
    write_u32(static_cast<uint32_t>(s.size()));
    if (!s.empty()) write_bytes(s.data(), s.size());
}

bool BitStream::read_bit(bool& value) {
    if (unread_bits() < 1) return false;
    value = (buf_[rd_ >> 3] & (0x80 >> (rd_ & 7))) != 0;
    ++rd_;
    return true;
}

bool BitStream::read_bits(uint8_t* out, size_t count, bool align_right) {
    if (count == 0) return true;
    if (unread_bits() < count) return false;
    std::memset(out, 0, (count + 7) / 8);
    const int mod = static_cast<int>(rd_ & 7);
    int left = static_cast<int>(count);
    size_t off = 0;
    while (left > 0) {
        const uint8_t* src = &buf_[rd_ >> 3];
        out[off] |= static_cast<uint8_t>(src[0] << mod);
        if (mod > 0 && left > 8 - mod) out[off] |= static_cast<uint8_t>(src[1] >> (8 - mod));
        left -= 8;
        if (left < 0) {
            if (align_right)
                out[off] = static_cast<uint8_t>(out[off] >> -left);
            else
                out[off] &= static_cast<uint8_t>(0xFF << -left);
            rd_ += static_cast<size_t>(8 + left);
        } else {
            rd_ += 8;
        }
        ++off;
    }
    return true;
}

bool BitStream::read_u16(uint16_t& v) {
    uint8_t b[2];
    if (!read_bits(b, 16)) return false;
    std::memcpy(&v, b, 2);
    return true;
}

bool BitStream::read_u32(uint32_t& v) {
    uint8_t b[4];
    if (!read_bits(b, 32)) return false;
    std::memcpy(&v, b, 4);
    return true;
}

bool BitStream::read_float(float& v) {
    uint32_t u;
    if (!read_u32(u)) return false;
    std::memcpy(&v, &u, 4);
    return true;
}

bool BitStream::read_bytes(void* out, size_t bytes) {
    if (bytes == 0) return true;
    return read_bits(static_cast<uint8_t*>(out), bytes * 8);
}

bool BitStream::read_compressed(uint32_t& value, int size_bytes) {
    uint8_t out[4] = {0, 0, 0, 0};
    int cur = size_bytes - 1;
    while (cur > 0) {
        bool b;
        if (!read_bit(b)) return false;
        if (b) {
            out[cur] = 0;
            --cur;
        } else {
            if (!read_bits(out, static_cast<size_t>(cur + 1) * 8)) return false;
            std::memcpy(&value, out, 4);
            return true;
        }
    }
    bool b;
    if (!read_bit(b)) return false;
    if (!read_bits(out, b ? 4 : 8)) return false;
    std::memcpy(&value, out, 4);
    return true;
}

bool BitStream::read_compressed_u16(uint16_t& v) {
    uint32_t tmp = 0;
    if (!read_compressed(tmp, 2)) return false;
    v = static_cast<uint16_t>(tmp);
    return true;
}

void BitStream::align_read() {
    rd_ = (rd_ + 7) & ~static_cast<size_t>(7);
}

bool BitStream::read_aligned_bytes(void* out, size_t bytes) {
    align_read();
    if (unread_bits() < bytes * 8) return false;
    std::memcpy(out, &buf_[rd_ >> 3], bytes);
    rd_ += bytes * 8;
    return true;
}

bool BitStream::read_str8(std::string& s) {
    uint8_t n;
    if (!read_u8(n)) return false;
    s.resize(n);
    return read_bytes(s.data(), n);
}

bool BitStream::read_str16(std::string& s, size_t max_len) {
    uint16_t n;
    if (!read_u16(n) || n > max_len) return false;
    s.resize(n);
    return read_bytes(s.data(), n);
}

bool BitStream::read_str32(std::string& s, size_t max_len) {
    uint32_t n;
    if (!read_u32(n) || n > max_len) return false;
    s.resize(n);
    return read_bytes(s.data(), n);
}

bool BitStream::skip_bits(size_t count) {
    if (unread_bits() < count) return false;
    rd_ += count;
    return true;
}

}  // namespace sampde::net
