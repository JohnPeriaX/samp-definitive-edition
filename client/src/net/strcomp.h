#pragma once

#include <string>

#include "net/bitstream.h"

namespace sampde::net {

// RakNet StringCompressor strings (dialog bodies, 3D labels, object material text):
// compressed u16 bit length, then Huffman codes from a fixed English frequency table.
bool read_compressed_string(BitStream& in, std::string& out, size_t max_chars = 8192);
void write_compressed_string(BitStream& out, const std::string& text);

}  // namespace sampde::net
