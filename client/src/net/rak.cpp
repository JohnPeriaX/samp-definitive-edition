#include "net/rak.h"

#include <winsock2.h>
#include <ws2tcpip.h>
#include <mstcpip.h>

#include <algorithm>
#include <cstring>

#include "net/auth.h"
#include "net/netlog.h"
#include "net/samp_tables.h"

#ifndef SIO_UDP_CONNRESET
#define SIO_UDP_CONNRESET _WSAIOW(IOC_VENDOR, 12)
#endif

namespace sampde::net {
namespace {

constexpr size_t kMaxDatagram = 576 - 28;  // MTU minus IP and UDP headers, as RakNet counts it
constexpr size_t kMostAckBits = kMaxDatagram * 8 - 1 - 18;  // beside the first bit and the number of ranges
constexpr uint64_t kTellHeldMs = 10000;
constexpr int kRefusedInARow = 5;
constexpr uint16_t kCookieXor = 0x6969;    // SAMP_PETARDED in open.mp
constexpr uint64_t kOpenRetryMs = 1000;
constexpr int kOpenTriesPerReport = 8;
constexpr uint64_t kConnectTimeoutMs = 10000;
constexpr uint64_t kSilenceTimeoutMs = 15000;
constexpr uint32_t kMaxSplitCount = 4096;
constexpr uint64_t kSplitTimeoutMs = 30000;
constexpr SOCKET kNoSocket = INVALID_SOCKET;

uint64_t now_ms() { return GetTickCount64(); }

bool is_reliable(uint8_t rel) { return rel == 8 || rel == 9 || rel == 10; }
bool has_ordering(uint8_t rel) { return rel == 7 || rel == 9 || rel == 10; }

SOCKET sock_of(uintptr_t s) { return static_cast<SOCKET>(s); }

}  // namespace

RakClient::RakClient() {
    WSADATA wsa;
    WSAStartup(MAKEWORD(2, 2), &wsa);
    seen_.assign(65536 / 8, 0);
    sock_ = static_cast<uintptr_t>(kNoSocket);
}

RakClient::~RakClient() {
    close_socket();
    WSACleanup();
}

bool RakClient::connect(const std::string& host, uint16_t port, const std::string& password) {
    close_socket();

    addrinfo hints{};
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_DGRAM;
    hints.ai_protocol = IPPROTO_UDP;
    addrinfo* res = nullptr;
    if (getaddrinfo(host.c_str(), nullptr, &hints, &res) != 0 || !res) {
        NLOG("net: cannot resolve '%s'", host.c_str());
        return false;
    }
    server_addr_ = reinterpret_cast<sockaddr_in*>(res->ai_addr)->sin_addr.s_addr;
    freeaddrinfo(res);
    server_port_ = port;
    password_ = password;

    SOCKET s = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (s == INVALID_SOCKET) {
        NLOG("net: socket() failed: %d", WSAGetLastError());
        return false;
    }
    u_long nonblocking = 1;
    ioctlsocket(s, FIONBIO, &nonblocking);
    // Without this an ICMP "port unreachable" makes the next recvfrom fail with WSAECONNRESET.
    BOOL report_reset = FALSE;
    DWORD ret_bytes = 0;
    WSAIoctl(s, SIO_UDP_CONNRESET, &report_reset, sizeof(report_reset), nullptr, 0, &ret_bytes, nullptr, nullptr);
    int rcvbuf = 512 * 1024;
    setsockopt(s, SOL_SOCKET, SO_RCVBUF, reinterpret_cast<const char*>(&rcvbuf), sizeof(rcvbuf));
    sockaddr_in local{};
    local.sin_family = AF_INET;
    local.sin_addr.s_addr = INADDR_ANY;
    if (bind(s, reinterpret_cast<sockaddr*>(&local), sizeof(local)) != 0) {
        NLOG("net: bind() failed: %d", WSAGetLastError());
        closesocket(s);
        return false;
    }
    sock_ = static_cast<uintptr_t>(s);

    reset_link();
    cookie_ = 0;
    open_tries_ = 0;
    early_ = false;
    next_open_ = 0;
    state_since_ = last_recv_ = now_ms();
    state_ = State::Requesting;
    in_addr a;
    a.s_addr = server_addr_;
    char text[32];
    inet_ntop(AF_INET, &a, text, sizeof(text));
    NLOG("net: connecting to %s:%u", text, port);
    return true;
}

void RakClient::disconnect() {
    if (sock_of(sock_) != kNoSocket && state_ == State::Connected) {
        const uint8_t bye = id::kDisconnectionNotification;
        queue(&bye, 8, Reliability::Reliable, 0);
        flush(now_ms());
        NLOG("net: disconnected");
    }
    close_socket();
    state_ = State::Idle;
}

void RakClient::close_socket() {
    if (sock_of(sock_) != kNoSocket) closesocket(sock_of(sock_));
    sock_ = static_cast<uintptr_t>(kNoSocket);
}

void RakClient::reset_link() {
    next_number_ = 0;
    order_write_.fill(0);
    seq_write_.fill(0);
    order_read_.fill(0);
    seq_read_.fill(0);
    out_.clear();
    acks_.clear();
    refused_ = 0;
    hello_ = false;
    for (auto& h : held_) h.clear();
    splits_.clear();
    std::fill(seen_.begin(), seen_.end(), uint8_t{0});
    seen_any_ = false;
    seen_hi_ = 0;
    numbers_any_ = false;
    srtt_ms_ = 0;
    token_ = 0;
    player_index_ = 0;
}

void RakClient::fail(std::vector<uint8_t> reason, std::vector<Packet>& out) {
    const size_t bits = reason.size() * 8;
    out.push_back(Packet{std::move(reason), bits});
    close_socket();
    state_ = State::Closed;
}

// SA-MP datagram cipher, the inverse of SAMPRakNet::Decrypt: byte 0 is a checksum of the
// plain bytes, then each byte goes through the substitution table, and bytes at even
// positions are also XORed with the low byte of (server port ^ 0xCC).
void RakClient::send_raw(const uint8_t* data, size_t len) {
    if (sock_of(sock_) == kNoSocket || len == 0 || len > 1400) return;
    log_hex("net: >>", data, len);
    ++stats_.datagrams_out;
    stats_.bytes_out += len + 1;
    uint8_t buf[1401];
    uint8_t checksum = 0;
    const uint8_t mask = static_cast<uint8_t>((server_port_ ^ 0xCC) & 0xFF);
    for (size_t i = 0; i < len; ++i) {
        checksum ^= data[i] & 0xAA;
        uint8_t c = tables::kEncrypt[data[i]];
        if (((i + 1) & 1) == 0) c ^= mask;
        buf[i + 1] = c;
    }
    buf[0] = checksum;
    sockaddr_in to{};
    to.sin_family = AF_INET;
    to.sin_addr.s_addr = server_addr_;
    to.sin_port = htons(server_port_);
    sendto(sock_of(sock_), reinterpret_cast<const char*>(buf), static_cast<int>(len + 1), 0,
           reinterpret_cast<const sockaddr*>(&to), sizeof(to));
}

void RakClient::send_open_request() {
    uint8_t b[3] = {id::kOpenConnectionRequest, 0, 0};
    std::memcpy(b + 1, &cookie_, 2);
    send_raw(b, 3);
}

void RakClient::request_connection() {
    reset_link();
    std::vector<uint8_t> request{id::kConnectionRequest};
    request.insert(request.end(), password_.begin(), password_.end());
    queue(request.data(), static_cast<uint32_t>(request.size() * 8), Reliability::Reliable, 0);
}

void RakClient::queue(const uint8_t* data, uint32_t bits, Reliability rel, uint8_t channel) {
    OutMsg m;
    m.number = next_number_++;
    m.rel = rel;
    m.channel = channel & 31;
    if (rel == Reliability::ReliableOrdered)
        m.order_index = order_write_[m.channel]++;
    else if (rel == Reliability::UnreliableSequenced || rel == Reliability::ReliableSequenced)
        m.order_index = seq_write_[m.channel]++;
    m.data.assign(data, data + (bits + 7) / 8);
    m.bits = bits;
    out_.push_back(std::move(m));
}

bool RakClient::send(const BitStream& bs, Reliability rel, uint8_t channel) {
    if (state_ != State::Connected && state_ != State::Connecting) return false;
    if (bs.bits() == 0) return false;
    // open.mp drops split packets from clients, so one message must fit one datagram.
    if (bs.bytes() > kMaxDatagram - 16) {
        NLOG("net: message of %zu bytes is too big to send", bs.bytes());
        return false;
    }
    queue(bs.data(), static_cast<uint32_t>(bs.bits()), rel, channel);
    return true;
}

bool RakClient::send_rpc(uint8_t rpc_id, const BitStream& payload, Reliability rel, uint8_t channel) {
    BitStream bs;
    bs.write_u8(id::kRpc);
    bs.write_u8(rpc_id);
    bs.write_compressed_u32(static_cast<uint32_t>(payload.bits()));
    if (payload.bits() > 0)
        bs.write_stream(payload);
    else
        bs.write_compressed_u32(0);  // RakPeer::RPC writes this for empty calls
    return send(bs, rel, channel);
}

void RakClient::flush(uint64_t now) {
    if (sock_of(sock_) == kNoSocket) return;

    std::vector<OutMsg*> due;
    OutMsg* hello = nullptr;
    for (auto& m : out_) {
        if (hello_ && m.number == hello_number_) hello = &m;
        else if (m.next_send <= now) due.push_back(&m);
    }
    if (hello && due.empty() && hello->next_send <= now) due.push_back(hello);

    BitStream dg;
    const auto put = [&](OutMsg& m) {
        const uint8_t rel = static_cast<uint8_t>(m.rel);
        dg.write_u16(m.number);
        dg.write_bits(&rel, 4);
        if (has_ordering(rel)) {
            dg.write_bits(&m.channel, 5);
            dg.write_u16(m.order_index);
        }
        dg.write_bit(false);  // never split
        dg.write_compressed_u16(static_cast<uint16_t>(m.bits));
        dg.write_aligned_bytes(m.data.data(), m.data.size());
        if (m.sends++ == 0) {
            m.first_send = now;
            ++stats_.messages_out;
        } else {
            ++stats_.resent;
        }
        uint64_t rto = srtt_ms_ ? srtt_ms_ * 2 + 100 : 500;
        rto = std::clamp<uint64_t>(rto, 150, 2000) * std::min(m.sends, 4);
        m.next_send = now + rto;
    };

    size_t i = 0;
    while (i < due.size() || acks_.any(now)) {
        dg = BitStream();
        const std::vector<AckPace::Range> acked = acks_.take(now, kMostAckBits);
        dg.write_bit(!acked.empty());
        if (!acked.empty()) {
            dg.write_compressed_u16(static_cast<uint16_t>(acked.size()));
            for (const AckPace::Range& r : acked) {
                dg.write_bit(r.first == r.second);
                dg.write_u16(r.first);
                if (r.first != r.second) dg.write_u16(r.second);
            }
        }

        // Until the server has the message that completes the connection it throws away whatever else comes, the request to
        // join for good. So nothing goes without that message, or before it.
        if (hello && i < due.size() && due[i] != hello) put(*hello);
        size_t count = 0;
        while (i < due.size()) {
            OutMsg& m = *due[i];
            const size_t header_bits = 16 + 4 + (has_ordering(static_cast<uint8_t>(m.rel)) ? 21 : 0) + 1 + 17 + 7;
            if ((count > 0 || !acked.empty()) && (dg.bits() + header_bits + m.bits + 7) / 8 > kMaxDatagram) break;
            put(m);
            ++count;
            ++i;
        }
        send_raw(dg.data(), dg.bytes());
    }
    if (acks_.waiting() && now - held_told_ >= kTellHeldMs) {
        held_told_ = now;
        NLOG("net: the server sends more messages a second than it lets a client acknowledge: %zu of them wait",
             acks_.waiting());
    }

    // Unreliable messages go out once; reliable ones stay until acked.
    out_.erase(std::remove_if(out_.begin(), out_.end(),
                              [](const OutMsg& m) { return m.sends > 0 && !is_reliable(static_cast<uint8_t>(m.rel)); }),
               out_.end());
}

void RakClient::on_ack(uint16_t number, uint64_t now) {
    if (number == hello_number_) hello_ = false;
    for (auto it = out_.begin(); it != out_.end(); ++it) {
        if (it->number == number && it->sends > 0 && is_reliable(static_cast<uint8_t>(it->rel))) {
            if (it->sends == 1) {
                const uint32_t sample = static_cast<uint32_t>(now - it->first_send);
                srtt_ms_ = srtt_ms_ ? (srtt_ms_ * 7 + sample) / 8 : (sample ? sample : 1);
                if (!stats_.ack_max_ms || sample < stats_.ack_min_ms) stats_.ack_min_ms = sample;
                if (sample > stats_.ack_max_ms) stats_.ack_max_ms = sample;
            }
            out_.erase(it);
            return;
        }
    }
}

// The server numbers every message it sends: a number skipped was lost on the way, unless it comes later.
void RakClient::count_number(uint16_t number) {
    if (!numbers_any_) {
        numbers_any_ = true;
        numbers_hi_ = number;
        return;
    }
    const int16_t ahead = static_cast<int16_t>(number - numbers_hi_);
    if (ahead > 0) {
        stats_.lost_in += static_cast<uint64_t>(ahead - 1);
        numbers_hi_ = number;
    } else if (ahead < 0) {
        ++stats_.late_in;
        if (stats_.lost_in) --stats_.lost_in;
    }
}

RakClient::Stats RakClient::take_stats() {
    Stats s = stats_;
    s.unacked = 0;
    for (const OutMsg& m : out_) {
        if (m.sends > 0 && is_reliable(static_cast<uint8_t>(m.rel))) ++s.unacked;
        if (m.sends == 0) ++s.queued;
    }
    s.acks_held = acks_.waiting();
    stats_.ack_min_ms = stats_.ack_max_ms = 0;
    return s;
}

// Duplicate filter for reliable messages: one bit per message number. Moving the top of the
// window forward clears the numbers half a cycle behind it, which come round again later.
bool RakClient::seen_before(uint16_t number) {
    auto test = [&](uint16_t n) { return (seen_[n >> 3] & (1u << (n & 7))) != 0; };
    auto set = [&](uint16_t n) { seen_[n >> 3] |= static_cast<uint8_t>(1u << (n & 7)); };
    auto clear = [&](uint16_t n) { seen_[n >> 3] &= static_cast<uint8_t>(~(1u << (n & 7))); };
    if (!seen_any_) {
        seen_any_ = true;
        seen_hi_ = number;
        set(number);
        return false;
    }
    const int16_t diff = static_cast<int16_t>(number - seen_hi_);
    if (diff > 0) {
        for (int k = 1; k <= diff; ++k) clear(static_cast<uint16_t>(seen_hi_ + k + 32768));
        seen_hi_ = number;
    }
    if (test(number)) return true;
    set(number);
    return false;
}

void RakClient::update(std::vector<Packet>& out, int wait_ms) {
    if (sock_of(sock_) == kNoSocket) {
        if (wait_ms > 0) Sleep(static_cast<DWORD>(wait_ms));
        return;
    }
    receive(out, wait_ms);
    if (sock_of(sock_) == kNoSocket) return;  // closed while receiving

    const uint64_t now = now_ms();
    switch (state_) {
    case State::Requesting:
        if (now >= next_open_) {
            if (open_tries_ > 0 && open_tries_ % kOpenTriesPerReport == 0) {
                NLOG("net: no answer after %d requests", open_tries_);
                out.push_back(Packet{{id::kConnectionAttemptFailed}, 8});
            }
            send_open_request();
            ++open_tries_;
            next_open_ = now + kOpenRetryMs;
            if (cookie_ && !early_) {
                // Its answer may have been lost. Then the server waits for the next step and ignores every other open request
                // for ten seconds; and one that has not opened the connection ignores the next step.
                request_connection();
                early_ = true;
            }
        }
        break;
    case State::Connecting:
        if (now - state_since_ > kConnectTimeoutMs) {
            NLOG("net: handshake timed out, requesting again");
            reset_link();
            state_ = State::Requesting;
            state_since_ = now;
            open_tries_ = 0;
            early_ = false;
            next_open_ = now;
            out.push_back(Packet{{id::kConnectionAttemptFailed}, 8});
        }
        break;
    case State::Connected:
        if (now - last_recv_ > kSilenceTimeoutMs) {
            NLOG("net: nothing from the server for %llu ms", static_cast<unsigned long long>(now - last_recv_));
            fail({id::kConnectionLost}, out);
            return;
        }
        break;
    default:
        break;
    }

    for (auto it = splits_.begin(); it != splits_.end();) {
        if (now - it->second.last > kSplitTimeoutMs)
            it = splits_.erase(it);
        else
            ++it;
    }
    flush(now);
}

void RakClient::receive(std::vector<Packet>& out, int wait_ms) {
    const SOCKET s = sock_of(sock_);
    if (wait_ms > 0) {
        fd_set set;
        FD_ZERO(&set);
        FD_SET(s, &set);
        timeval tv{0, wait_ms * 1000};
        select(0, &set, nullptr, nullptr, &tv);
    }
    uint8_t buf[2048];
    while (sock_of(sock_) != kNoSocket) {
        sockaddr_in from{};
        int from_len = sizeof(from);
        const int n = recvfrom(s, reinterpret_cast<char*>(buf), sizeof(buf), 0, reinterpret_cast<sockaddr*>(&from),
                               &from_len);
        if (n <= 0) break;
        if (from.sin_addr.s_addr != server_addr_ || ntohs(from.sin_port) != server_port_) continue;
        const uint64_t now = now_ms();
        last_recv_ = now;
        log_hex("net: <<", buf, static_cast<size_t>(n));
        ++stats_.datagrams_in;
        stats_.bytes_in += static_cast<uint64_t>(n);
        // Handshake replies are bare bytes outside the reliability layer; a reliability
        // datagram is never shorter than 3 bytes.
        if (n <= 2 || (n == 3 && buf[0] == id::kOpenConnectionCookie && state_ == State::Requesting))
            on_offline(buf, static_cast<size_t>(n), now, out);
        else if (state_ == State::Requesting && early_) {
            NLOG("net: the server had opened the connection, its answer was lost");
            state_ = State::Connecting;
            state_since_ = now;
        }
        if (n > 2 && (state_ == State::Connecting || state_ == State::Connected))
            on_datagram(buf, static_cast<size_t>(n), now, out);
    }
}

void RakClient::on_offline(const uint8_t* data, size_t len, uint64_t now, std::vector<Packet>& out) {
    switch (data[0]) {
    case id::kOpenConnectionCookie:
        if (len == 3) {
            uint16_t c;
            std::memcpy(&c, data + 1, 2);
            cookie_ = static_cast<uint16_t>(c ^ kCookieXor);
            NLOG("net: got cookie %04x", c);
            send_open_request();
            next_open_ = now + kOpenRetryMs;
        }
        break;
    case id::kOpenConnectionReply:
        if (state_ == State::Requesting) {
            NLOG("net: server opened the connection, sending the connection request");
            if (!early_) request_connection();
            for (OutMsg& m : out_) m.next_send = now;
            state_ = State::Connecting;
            state_since_ = now;
        }
        break;
    case id::kNoFreeIncomingConnections:
    case id::kConnectionAttemptFailed:
        if (state_ == State::Requesting) {
            NLOG("net: connection refused (%u)", data[0]);
            out.push_back(Packet{{data[0]}, 8});
            next_open_ = now + 3000;
        }
        break;
    case id::kConnectionBanned:
        if (state_ == State::Requesting || state_ == State::Connecting) {
            NLOG("net: banned");
            fail({id::kConnectionBanned}, out);
        } else if (state_ == State::Connected && ++refused_ >= kRefusedInARow) {
            // Only an address without a connection gets this answer: the server has closed ours and tells nothing else.
            acks_.stricter();
            NLOG("net: the server has closed the connection and refuses this address for now; from now on %zu acks in %.1f s",
                 acks_.per_window(), AckPace::kWindowMs / 1000.0);
            fail({id::kConnectionLost, id::kConnectionBanned}, out);
        }
        break;
    default:
        break;
    }
}

bool RakClient::parse_message(BitStream& bs, InMsg& m) {
    if (!bs.read_u16(m.number)) return false;
    if (!bs.read_bits(&m.rel, 4)) return false;
    if (m.rel < 6 || m.rel > 10) return false;
    if (has_ordering(m.rel)) {
        if (!bs.read_bits(&m.channel, 5) || !bs.read_u16(m.order_index)) return false;
    }
    if (!bs.read_bit(m.split)) return false;
    if (m.split) {
        if (!bs.read_u16(m.split_id) || !bs.read_compressed_u32(m.split_index) ||
            !bs.read_compressed_u32(m.split_count))
            return false;
    }
    uint16_t bits = 0;
    if (!bs.read_compressed_u16(bits)) return false;
    if (bits == 0 || (bits + 7u) / 8 >= 1500) return false;
    m.bits = bits;
    m.data.resize((bits + 7u) / 8);
    return bs.read_aligned_bytes(m.data.data(), m.data.size());
}

void RakClient::on_datagram(const uint8_t* data, size_t len, uint64_t now, std::vector<Packet>& out) {
    refused_ = 0;
    BitStream bs(data, len);
    bool has_acks = false;
    if (!bs.read_bit(has_acks)) return;
    if (has_acks) {
        uint16_t count = 0;
        if (!bs.read_compressed_u16(count)) return;
        for (uint16_t r = 0; r < count; ++r) {
            bool single = false;
            uint16_t lo = 0, hi = 0;
            if (!bs.read_bit(single) || !bs.read_u16(lo)) return;
            if (single)
                hi = lo;
            else if (!bs.read_u16(hi))
                return;
            if (hi < lo) return;
            for (uint32_t n = lo; n <= hi; ++n) on_ack(static_cast<uint16_t>(n), now);
        }
    }
    while (bs.unread_bits() >= 16 && state_ != State::Closed) {
        InMsg m;
        if (!parse_message(bs, m)) break;
        on_message(std::move(m), now, out);
    }
}

void RakClient::on_message(InMsg&& m, uint64_t now, std::vector<Packet>& out) {
    if (is_reliable(m.rel)) {
        acks_.came(m.number, now, srtt_ms_);  // duplicates too: our first ack may have been lost
        if (seen_before(m.number)) {
            ++stats_.twice_in;
            return;
        }
    }
    ++stats_.messages_in;
    count_number(m.number);

    if (m.split) {
        if (m.split_count == 0 || m.split_count > kMaxSplitCount || m.split_index >= m.split_count) return;
        const uint16_t sid = m.split_id;
        SplitBuf& sb = splits_[sid];
        if (sb.count != m.split_count) {
            sb = SplitBuf{};
            sb.count = m.split_count;
            sb.pieces.resize(m.split_count);
        }
        sb.last = now;
        InMsg& slot = sb.pieces[m.split_index];
        if (slot.bits == 0) {
            slot = std::move(m);
            ++sb.have;
        }
        if (sb.have < sb.count) return;

        InMsg whole;
        const InMsg& head = sb.pieces[0];
        whole.number = head.number;
        whole.rel = head.rel;
        whole.channel = head.channel;
        whole.order_index = head.order_index;
        for (const InMsg& piece : sb.pieces) {
            whole.data.insert(whole.data.end(), piece.data.begin(), piece.data.end());
            whole.bits += piece.bits;
        }
        splits_.erase(sid);
        m = std::move(whole);
    }

    const uint8_t ch = m.channel & 31;
    if (m.rel == 7 || m.rel == 10) {  // sequenced: drop anything older than the newest
        if (static_cast<int16_t>(m.order_index - seq_read_[ch]) < 0) {
            ++stats_.too_old;
            return;
        }
        seq_read_[ch] = static_cast<uint16_t>(m.order_index + 1);
        deliver(std::move(m), now, out);
    } else if (m.rel == 9) {  // ordered: hold until the gap is filled
        const int16_t d = static_cast<int16_t>(m.order_index - order_read_[ch]);
        if (d == 0) {
            deliver(std::move(m), now, out);
            ++order_read_[ch];
            auto& held = held_[ch];
            for (auto it = held.find(order_read_[ch]); it != held.end(); it = held.find(order_read_[ch])) {
                InMsg next = std::move(it->second);
                held.erase(it);
                deliver(std::move(next), now, out);
                ++order_read_[ch];
            }
        } else if (d > 0 && held_[ch].size() < 4096) {
            held_[ch].emplace(m.order_index, std::move(m));
        }
    } else {
        deliver(std::move(m), now, out);
    }
}

void RakClient::deliver(InMsg&& m, uint64_t now, std::vector<Packet>& out) {
    if (m.data.empty()) return;
    const uint8_t mid = m.data[0];
    const size_t bytes = m.data.size();

    switch (mid) {
    case id::kInternalPing:
        if (bytes >= 5) {
            uint32_t sent;
            std::memcpy(&sent, &m.data[1], 4);
            BitStream pong;
            pong.write_u8(id::kConnectedPong);
            pong.write_u32(sent);
            pong.write_u32(static_cast<uint32_t>(now));
            send(pong, Reliability::Unreliable);
        }
        return;
    case id::kDetectLostConnections:
    case id::kConnectedPong:
        return;
    case id::kAuthKey: {
        if (state_ != State::Connecting || bytes < 2) return;
        const size_t len = std::min<size_t>(m.data[1], bytes - 2);
        std::string challenge(reinterpret_cast<const char*>(&m.data[2]), len);
        while (!challenge.empty() && challenge.back() == '\0') challenge.pop_back();
        const std::string answer = auth_answer(challenge);
        BitStream reply;
        reply.write_u8(id::kAuthKey);
        reply.write_u8(static_cast<uint8_t>(answer.size()));
        reply.write_bytes(answer.data(), answer.size());
        send(reply, Reliability::Reliable);
        NLOG("net: answered the auth challenge '%s'", challenge.c_str());
        return;
    }
    case id::kConnectionRequestAccepted: {
        if (state_ != State::Connecting || bytes < 13) return;
        BitStream bs(m.data.data(), bytes);
        bs.skip_bits(8);
        uint32_t my_addr = 0;
        uint16_t my_port = 0;
        bs.read_u32(my_addr);
        bs.read_u16(my_port);
        bs.read_u16(player_index_);
        bs.read_u32(token_);
        state_ = State::Connected;
        state_since_ = now;
        BitStream hello;
        hello.write_u8(id::kNewIncomingConnection);
        hello.write_u32(server_addr_);
        hello.write_u16(server_port_);
        hello_number_ = next_number_;
        hello_ = send(hello, Reliability::Reliable);
        NLOG("net: connected, player index %u", player_index_);
        out.push_back(Packet{std::move(m.data), m.bits});
        return;
    }
    case id::kDisconnectionNotification:
    case id::kConnectionBanned:
    case id::kInvalidPassword:
    case id::kConnectionLost:
        NLOG("net: closed by the server (%u)", mid);
        flush(now);  // ack it
        fail({mid}, out);
        return;
    default:
        out.push_back(Packet{std::move(m.data), m.bits});
        return;
    }
}

}  // namespace sampde::net
