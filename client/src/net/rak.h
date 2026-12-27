#pragma once

#include <array>
#include <cstdint>
#include <deque>
#include <map>
#include <string>
#include <vector>

#include "net/ackpace.h"
#include "net/bitstream.h"

namespace sampde::net {

// RakNet 2.x message ids as SA-MP uses them (RAKNET_LEGACY numbering).
namespace id {
constexpr uint8_t kInternalPing = 6;
constexpr uint8_t kConnectedPong = 9;
constexpr uint8_t kConnectionRequest = 11;
constexpr uint8_t kAuthKey = 12;
constexpr uint8_t kRpc = 20;
constexpr uint8_t kDetectLostConnections = 23;
constexpr uint8_t kOpenConnectionRequest = 24;
constexpr uint8_t kOpenConnectionReply = 25;
constexpr uint8_t kOpenConnectionCookie = 26;
constexpr uint8_t kConnectionAttemptFailed = 29;
constexpr uint8_t kNewIncomingConnection = 30;
constexpr uint8_t kNoFreeIncomingConnections = 31;
constexpr uint8_t kDisconnectionNotification = 32;
constexpr uint8_t kConnectionLost = 33;
constexpr uint8_t kConnectionRequestAccepted = 34;
constexpr uint8_t kConnectionBanned = 36;
constexpr uint8_t kInvalidPassword = 37;
constexpr uint8_t kModifiedPacket = 38;
constexpr uint8_t kTimestamp = 40;
// SA-MP packets
constexpr uint8_t kVehicleSync = 200;
constexpr uint8_t kAimSync = 203;
constexpr uint8_t kStatsUpdate = 205;
constexpr uint8_t kBulletSync = 206;
constexpr uint8_t kPlayerSync = 207;
constexpr uint8_t kMarkersSync = 208;
constexpr uint8_t kUnoccupiedSync = 209;
constexpr uint8_t kTrailerSync = 210;
constexpr uint8_t kPassengerSync = 211;
}  // namespace id

enum class Reliability : uint8_t {
    Unreliable = 6,
    UnreliableSequenced = 7,
    Reliable = 8,
    ReliableOrdered = 9,
    ReliableSequenced = 10,
};

// One message for the application; data[0] is the message id.
struct Packet {
    std::vector<uint8_t> data;
    size_t bits = 0;
};

// Client side of a SA-MP RakNet connection: the SA-MP datagram cipher, the cookie and
// auth-key handshake, and the reliability layer (acks, resends, ordering, split packets).
// Not thread-safe: one thread owns it and calls update() in a loop.
class RakClient {
public:
    enum class State { Idle, Requesting, Connecting, Connected, Closed };

    RakClient();
    ~RakClient();
    RakClient(const RakClient&) = delete;
    RakClient& operator=(const RakClient&) = delete;

    // Resolves the host and starts the handshake. False if the host is not valid.
    bool connect(const std::string& host, uint16_t port, const std::string& password);
    // Tells the server we leave (if connected) and closes the socket.
    void disconnect();

    // Socket I/O, handshake and resend timers. Waits up to wait_ms for data.
    // Messages for the application are appended to `out`; connection events come
    // as one-byte messages like RakNet's (kConnectionRequestAccepted carries its data;
    // after kConnectionLost stands kConnectionBanned if the server refuses this address now).
    void update(std::vector<Packet>& out, int wait_ms);

    bool send(const BitStream& bs, Reliability rel, uint8_t channel = 0);
    bool send_rpc(uint8_t rpc_id, const BitStream& payload, Reliability rel = Reliability::Reliable,
                  uint8_t channel = 0);

    State state() const { return state_; }
    uint32_t token() const { return token_; }
    uint16_t player_index() const { return player_index_; }
    uint32_t ping_ms() const { return srtt_ms_; }

    // Counters since connect(), for the debug log.
    struct Stats {
        uint64_t datagrams_in = 0, datagrams_out = 0, bytes_in = 0, bytes_out = 0;
        uint64_t messages_in = 0;   // new ones, a message that came again is not counted
        uint64_t messages_out = 0;  // first sends
        uint64_t resent = 0;        // our reliable messages sent again: lost on the way, or their ack was
        uint64_t lost_in = 0;       // message numbers of the server that never came
        uint64_t late_in = 0;       // came after a newer one
        uint64_t twice_in = 0;      // reliable messages that came again: our ack was lost or late
        uint64_t too_old = 0;       // sequenced messages older than the newest one: thrown away
        uint32_t ack_min_ms = 0, ack_max_ms = 0;  // how long the acks took since the last take_stats()
        size_t unacked = 0;         // our reliable messages without an ack yet
        size_t queued = 0;          // messages not sent yet
        size_t acks_held = 0;       // the server's messages whose ack has to wait, see AckPace
    };
    Stats take_stats();

private:
    struct OutMsg {
        uint16_t number = 0;
        Reliability rel = Reliability::Reliable;
        uint8_t channel = 0;
        uint16_t order_index = 0;
        std::vector<uint8_t> data;
        uint32_t bits = 0;
        uint64_t next_send = 0;  // 0 = not sent yet
        uint64_t first_send = 0;
        int sends = 0;
    };
    struct InMsg {
        uint16_t number = 0;
        uint8_t rel = 0;
        uint8_t channel = 0;
        uint16_t order_index = 0;
        bool split = false;
        uint16_t split_id = 0;
        uint32_t split_index = 0;
        uint32_t split_count = 0;
        std::vector<uint8_t> data;
        uint32_t bits = 0;
    };
    struct SplitBuf {
        uint32_t count = 0;
        uint32_t have = 0;
        std::vector<InMsg> pieces;
        uint64_t last = 0;
    };

    void reset_link();
    void close_socket();
    void fail(std::vector<uint8_t> reason, std::vector<Packet>& out);
    void send_raw(const uint8_t* data, size_t len);
    void send_open_request();
    void request_connection();
    void queue(const uint8_t* data, uint32_t bits, Reliability rel, uint8_t channel);
    void flush(uint64_t now);
    void receive(std::vector<Packet>& out, int wait_ms);
    void on_datagram(const uint8_t* data, size_t len, uint64_t now, std::vector<Packet>& out);
    void on_offline(const uint8_t* data, size_t len, uint64_t now, std::vector<Packet>& out);
    bool parse_message(BitStream& bs, InMsg& m);
    void on_message(InMsg&& m, uint64_t now, std::vector<Packet>& out);
    void deliver(InMsg&& m, uint64_t now, std::vector<Packet>& out);
    void on_ack(uint16_t number, uint64_t now);
    bool seen_before(uint16_t number);
    void count_number(uint16_t number);

    State state_ = State::Idle;
    uintptr_t sock_ = ~uintptr_t(0);
    uint32_t server_addr_ = 0;  // network byte order
    uint16_t server_port_ = 0;
    std::string password_;

    uint16_t cookie_ = 0;
    int open_tries_ = 0;
    bool early_ = false;      // the connection request is on its way although nobody has said that the server opened it
    uint64_t next_open_ = 0;
    uint64_t state_since_ = 0;
    uint64_t last_recv_ = 0;
    uint32_t token_ = 0;
    uint16_t player_index_ = 0;

    // reliability layer
    uint16_t next_number_ = 0;
    std::array<uint16_t, 32> order_write_{};
    std::array<uint16_t, 32> seq_write_{};
    std::deque<OutMsg> out_;
    AckPace acks_;
    uint64_t held_told_ = 0;  // when the log last said that acks have to wait
    int refused_ = 0;         // answers in a row that the server has banned this address
    bool hello_ = false;      // the message that completes the connection has not been acknowledged yet
    uint16_t hello_number_ = 0;
    std::array<uint16_t, 32> order_read_{};
    std::array<uint16_t, 32> seq_read_{};
    std::array<std::map<uint16_t, InMsg>, 32> held_;
    std::map<uint16_t, SplitBuf> splits_;
    std::vector<uint8_t> seen_;  // 65536-bit window of received reliable numbers
    bool seen_any_ = false;
    uint16_t seen_hi_ = 0;
    uint32_t srtt_ms_ = 0;

    Stats stats_;
    bool numbers_any_ = false;
    uint16_t numbers_hi_ = 0;
};

}  // namespace sampde::net
