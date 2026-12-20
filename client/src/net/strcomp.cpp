#include "net/strcomp.h"

#include <vector>

#include "net/samp_tables.h"

namespace sampde::net {
namespace {

struct Node {
    uint32_t weight = 0;
    int left = -1, right = -1;  // children; both -1 for a leaf
    uint8_t value = 0;
};

// The tree must match RakNet's bit for bit, ties included (HuffmanEncodingTree::
// GenerateFromFrequencyTable): a node goes in front of the first one that weighs at least as
// much, and the two front nodes are merged, the first becoming the left (0) child.
struct Tree {
    std::vector<Node> nodes;
    int root = -1;
    std::vector<std::vector<bool>> codes = std::vector<std::vector<bool>>(256);

    Tree() {
        std::vector<int> sorted;
        auto insert = [&](int index) {
            size_t at = 0;
            while (at < sorted.size() && nodes[static_cast<size_t>(sorted[at])].weight < nodes[static_cast<size_t>(index)].weight) ++at;
            sorted.insert(sorted.begin() + static_cast<std::ptrdiff_t>(at), index);
        };
        nodes.reserve(511);
        for (int c = 0; c < 256; ++c) {
            Node leaf;
            leaf.value = static_cast<uint8_t>(c);
            leaf.weight = tables::kCharFrequencies[c] ? tables::kCharFrequencies[c] : 1;
            nodes.push_back(leaf);
            insert(c);
        }
        while (sorted.size() > 1) {
            Node parent;
            parent.left = sorted[0];
            parent.right = sorted[1];
            parent.weight = nodes[static_cast<size_t>(parent.left)].weight + nodes[static_cast<size_t>(parent.right)].weight;
            sorted.erase(sorted.begin(), sorted.begin() + 2);
            nodes.push_back(parent);
            insert(static_cast<int>(nodes.size() - 1));
        }
        root = sorted[0];
        std::vector<bool> path;
        walk(root, path);
    }

    void walk(int index, std::vector<bool>& path) {
        const Node& n = nodes[static_cast<size_t>(index)];
        if (n.left < 0) {
            codes[n.value] = path;
            return;
        }
        path.push_back(false);
        walk(n.left, path);
        path.back() = true;
        walk(n.right, path);
        path.pop_back();
    }
};

const Tree& tree() {
    static const Tree t;
    return t;
}

}  // namespace

bool read_compressed_string(BitStream& in, std::string& out, size_t max_chars) {
    out.clear();
    uint16_t bit_length = 0;
    if (!in.read_compressed_u16(bit_length) || in.unread_bits() < bit_length) return false;
    const Tree& t = tree();
    int node = t.root;
    for (uint16_t i = 0; i < bit_length; ++i) {
        bool bit = false;
        in.read_bit(bit);
        const Node& n = t.nodes[static_cast<size_t>(node)];
        node = bit ? n.right : n.left;
        const Node& next = t.nodes[static_cast<size_t>(node)];
        if (next.left < 0) {
            if (out.size() < max_chars) out.push_back(static_cast<char>(next.value));
            node = t.root;
        }
    }
    return true;
}

void write_compressed_string(BitStream& out, const std::string& text) {
    const Tree& t = tree();
    BitStream bits;
    for (unsigned char c : text) {
        for (bool b : t.codes[c]) bits.write_bit(b);
    }
    // Pad to a byte with the start of a longer code, so the padding decodes to nothing.
    const size_t spare = (8 - bits.bits() % 8) % 8;
    if (spare) {
        for (const auto& code : t.codes) {
            if (code.size() > spare) {
                for (size_t i = 0; i < spare; ++i) bits.write_bit(code[i]);
                break;
            }
        }
    }
    out.write_compressed_u16(static_cast<uint16_t>(bits.bits()));
    out.write_stream(bits);
}

}  // namespace sampde::net
