#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "net/bitstream.h"

// What the server says about the world around the players, one struct per RPC. The fields come in the order
// of open.mp's write() functions (refs/open.mp/Shared/NetCode). read() is false on a payload that is too
// short. Colours are 0xRRGGBBAA unless noted.
namespace sampde::net::msg {

struct Vec {
    float x = 0, y = 0, z = 0;
};

constexpr uint16_t kNobody = 0xFFFF;  // an attachment id that is not set

// ---- players
struct PlayerColour {
    static constexpr uint8_t kId = 72;
    uint16_t player = 0;
    uint32_t colour = 0;
    bool read(BitStream& in);
};
struct PlayerName {
    static constexpr uint8_t kId = 11;
    uint16_t player = 0;
    std::string name;
    uint8_t success = 0;
    bool read(BitStream& in);
    // As samp.dll takes it: at most 24 letters, and for the others only a change that came about.
    bool counts(bool own) const { return name.size() <= 24 && (own || success == 1); }
};
struct ShowNameTag {
    static constexpr uint8_t kId = 80;
    uint16_t player = 0;
    uint8_t show = 1;
    bool read(BitStream& in);
};
struct ChatBubble {
    static constexpr uint8_t kId = 59;
    uint16_t player = 0;
    uint32_t colour = 0;
    float distance = 0;
    uint32_t time_ms = 0;
    std::string text;
    bool read(BitStream& in);
};

// ---- 3D text labels
struct LabelShow {
    static constexpr uint8_t kId = 36;
    uint16_t id = 0;
    uint32_t colour = 0;
    Vec pos;  // an offset when attached
    float distance = 0;
    uint8_t test_los = 0;
    uint16_t player = kNobody, vehicle = kNobody;
    std::string text;
    bool read(BitStream& in);
};
struct LabelHide {
    static constexpr uint8_t kId = 58;
    uint16_t id = 0;
    bool read(BitStream& in);
};

// ---- text draws
struct TextDrawShow {
    static constexpr uint8_t kId = 134;
    uint16_t id = 0;
    bool box = false, proportional = false;
    uint8_t align = 1;  // 1 = left, 2 = centre, 3 = right
    float letter_w = 0, letter_h = 0;
    uint32_t letter_colour = 0;  // 0xAABBGGRR like the next two
    float size_x = 0, size_y = 0;
    uint32_t box_colour = 0;
    uint8_t shadow = 0, outline = 0;
    uint32_t back_colour = 0;
    uint8_t font = 0, selectable = 0;
    float x = 0, y = 0;  // in 640x448 units
    uint16_t model = 0;
    Vec rotation;
    float zoom = 1;
    int16_t colour1 = -1, colour2 = -1;
    std::string text;
    bool read(BitStream& in);
};
struct TextDrawHide {
    static constexpr uint8_t kId = 135;
    uint16_t id = 0;
    bool read(BitStream& in);
};
struct TextDrawText {
    static constexpr uint8_t kId = 105;
    uint16_t id = 0;
    std::string text;
    bool read(BitStream& in);
};

// ---- vehicles
struct VehicleAdd {
    static constexpr uint8_t kId = 164;
    uint16_t id = 0;
    uint32_t model = 0;
    Vec pos;
    float angle = 0;
    uint8_t colour1 = 0, colour2 = 0;
    float health = 1000;
    uint8_t interior = 0;
    uint32_t doors = 0, panels = 0;
    uint8_t lights = 0, tyres = 0, siren = 0;
    uint8_t mods[14] = {};  // component - 999, 0 = none
    uint8_t paintjob = 0;
    uint32_t body_colour1 = 0xFFFFFFFF, body_colour2 = 0xFFFFFFFF;  // instead of the colours, unless -1
    bool read(BitStream& in);
};
struct VehicleRemove {
    static constexpr uint8_t kId = 165;
    uint16_t id = 0;
    bool read(BitStream& in);
};
struct PutInVehicle {  // this client's player
    static constexpr uint8_t kId = 70;
    uint16_t vehicle = 0;
    uint8_t seat = 0;
    bool read(BitStream& in);
};
struct PlayerEntersVehicle {  // another player starts to get in
    static constexpr uint8_t kId = 26;
    uint16_t player = 0, vehicle = 0;
    uint8_t passenger = 0;
    bool read(BitStream& in);
};
struct PlayerLeavesVehicle {
    static constexpr uint8_t kId = 154;
    uint16_t player = 0, vehicle = 0;
    bool read(BitStream& in);
};
struct VehiclePos {
    static constexpr uint8_t kId = 159;
    uint16_t id = 0;
    Vec pos;
    bool read(BitStream& in);
};
struct VehicleAngle {
    static constexpr uint8_t kId = 160;
    uint16_t id = 0;
    float angle = 0;
    bool read(BitStream& in);
};
struct VehicleHealth {
    static constexpr uint8_t kId = 147;
    uint16_t id = 0;
    float health = 0;
    bool read(BitStream& in);
};
struct VehicleParams {
    static constexpr uint8_t kId = 24;
    static constexpr uint8_t kUnset = 0xFF;
    uint16_t id = 0;
    uint8_t engine = kUnset, lights = kUnset, alarm = kUnset, doors = kUnset, bonnet = kUnset, boot = kUnset;
    uint8_t objective = kUnset, siren = kUnset;
    uint8_t door[4] = {kUnset, kUnset, kUnset, kUnset};    // driver, passenger, back left, back right
    uint8_t window[4] = {kUnset, kUnset, kUnset, kUnset};  // 0 is an open one
    bool read(BitStream& in);
};
struct VehicleForPlayer {  // SetVehicleParamsForPlayer
    static constexpr uint8_t kId = 161;
    uint16_t id = 0;
    uint8_t objective = 0, locked = 0;
    bool read(BitStream& in);
};
struct VehicleInterior {
    static constexpr uint8_t kId = 65;
    uint16_t id = 0;
    uint8_t interior = 0;
    bool read(BitStream& in);
};
struct VehicleDamage {
    static constexpr uint8_t kId = 106;
    uint16_t id = 0;
    uint32_t panels = 0, doors = 0;
    uint8_t lights = 0, tyres = 0;
    bool read(BitStream& in);
};
struct VehicleTyres {  // as in VehicleDamage, by themselves
    static constexpr uint8_t kId = 98;
    uint16_t id = 0;
    uint8_t tyres = 0;
    bool read(BitStream& in);
};
struct VehicleSpeed {  // of the vehicle this client's player drives
    static constexpr uint8_t kId = 91;
    uint8_t turn = 0;  // 1 = the turn speed
    Vec speed;
    bool read(BitStream& in);
};
struct VehicleTuning {
    static constexpr uint8_t kId = 96;
    enum Event : uint32_t { Paintjob = 1, Component = 2, Colours = 3, ModShop = 4 };
    uint16_t player = 0;
    uint32_t event = 0, vehicle = 0, arg1 = 0, arg2 = 0;
    bool read(BitStream& in);
};
struct VehicleComponentGone {
    static constexpr uint8_t kId = 57;
    uint16_t id = 0, component = 0;
    bool read(BitStream& in);
};
struct VehiclePlate {  // SetVehicleNumberPlate
    static constexpr uint8_t kId = 123;
    uint16_t id = 0;
    std::string text;
    bool read(BitStream& in);
};
struct VehicleCollisions {  // DisableRemoteVehicleCollisions
    static constexpr uint8_t kId = 167;
    bool off = false;
    bool read(BitStream& in);
};
struct TrailerAttach {
    static constexpr uint8_t kId = 148;
    uint16_t trailer = 0, vehicle = 0;
    bool read(BitStream& in);
};
struct TrailerDetach {
    static constexpr uint8_t kId = 149;
    uint16_t vehicle = 0;
    bool read(BitStream& in);
};
constexpr uint8_t kLeaveVehicle = 71;  // this client's player gets out; no payload

// ---- objects
// SetObjectMaterial / SetObjectMaterialText: in CreateObject and in RPC 84.
struct ObjectMaterial {
    uint8_t type = 0;   // 1: a texture of a dictionary, 2: a text
    uint8_t index = 0;  // of the model's materials
    // type 1
    uint16_t model = 0;
    std::string txd, texture;
    uint32_t colour = 0;  // AABBGGRR (RenderWare RGBA bytes); 0: as it is
    // type 2
    uint8_t size = 0;  // OBJECT_MATERIAL_SIZE_*: 10 (32x32) ... 140 (512x512)
    std::string font;
    uint8_t font_size = 0, bold = 0;
    uint32_t font_colour = 0, back_colour = 0;  // ARGB
    uint8_t align = 0;  // 0 left, 1 centre, 2 right
    std::string text;
    bool read(BitStream& in);  // all of it, the type first
};
struct ObjectMaterialSet {
    static constexpr uint8_t kId = 84;
    uint16_t object = 0;
    ObjectMaterial material;
    bool read(BitStream& in);
};
struct ObjectCreate {
    static constexpr uint8_t kId = 44;
    uint16_t id = 0;
    int32_t model = 0;
    Vec pos, rot;  // degrees
    float distance = 0;
    uint8_t no_camera_collision = 0;
    uint16_t vehicle = kNobody, object = kNobody;  // what it is attached to
    Vec offset, offset_rot;
    uint8_t sync_rotation = 0;
    uint8_t materials = 0;  // how many follow
    std::vector<ObjectMaterial> material_list;
    bool read(BitStream& in);
};
struct ObjectDestroy {
    static constexpr uint8_t kId = 47;
    uint16_t id = 0;
    bool read(BitStream& in);
};
struct ObjectPos {
    static constexpr uint8_t kId = 45;
    uint16_t id = 0;
    Vec pos;
    bool read(BitStream& in);
};
struct ObjectRot {
    static constexpr uint8_t kId = 46;
    uint16_t id = 0;
    Vec rot;
    bool read(BitStream& in);
};
struct ObjectMove {
    static constexpr uint8_t kId = 99;
    uint16_t id = 0;
    Vec from, to;
    float speed = 0;  // metres per second
    Vec rot;          // the rotation to end with, below -999 = keep
    bool read(BitStream& in);
};
struct ObjectStop {
    static constexpr uint8_t kId = 122;
    uint16_t id = 0;
    bool read(BitStream& in);
};

// ---- pickups, icons, checkpoints
struct PickupCreate {
    static constexpr uint8_t kId = 95;
    uint32_t id = 0, model = 0, type = 0;
    Vec pos;
    bool read(BitStream& in);
};
struct PickupDestroy {
    static constexpr uint8_t kId = 63;
    uint32_t id = 0;
    bool read(BitStream& in);
};
struct MapIconSet {
    static constexpr uint8_t kId = 56;
    uint8_t id = 0;
    Vec pos;
    uint8_t type = 0;
    uint32_t colour = 0;
    uint8_t style = 0;
    bool read(BitStream& in);
};
struct MapIconRemove {
    static constexpr uint8_t kId = 144;
    uint8_t id = 0;
    bool read(BitStream& in);
};
struct CheckpointSet {
    static constexpr uint8_t kId = 107;
    Vec pos;
    float size = 0;
    bool read(BitStream& in);
};
struct SetPlayerShopName {  // loads or unloads a shop script of the game; empty = none
    static constexpr uint8_t kId = 33;
    std::string name;  // 32 bytes, filled up with zeros
    bool read(BitStream& in);
};

// ---- actors
struct ActorShow {
    static constexpr uint8_t kId = 171;
    uint16_t id = 0;
    uint32_t skin = 0;
    Vec pos;
    float angle = 0, health = 100;
    uint8_t invulnerable = 1;
    bool read(BitStream& in);
};
struct ActorHide {
    static constexpr uint8_t kId = 172;
    uint16_t id = 0;
    bool read(BitStream& in);
};

struct ActorAnimation {  // also the animation of a player, with a player id
    static constexpr uint8_t kId = 173;
    static constexpr uint8_t kPlayerId = 86;
    uint16_t id = 0;
    std::string file, name;
    float delta = 4.1f;
    bool loop = false, lock_x = false, lock_y = false, freeze = false;
    uint32_t time = 0;  // ms, 0 = as long as the animation
    bool read(BitStream& in);
};
struct ActorStop {  // ClearActorAnimations; with a player id ClearAnimations of a player (87)
    static constexpr uint8_t kId = 174;
    static constexpr uint8_t kPlayerId = 87;
    uint16_t id = 0;
    bool read(BitStream& in);
};
struct ActorAngle {
    static constexpr uint8_t kId = 175;
    uint16_t id = 0;
    float angle = 0;
    bool read(BitStream& in);
};
struct ActorPos {
    static constexpr uint8_t kId = 176;
    uint16_t id = 0;
    Vec pos;
    bool read(BitStream& in);
};
struct ActorHealth {
    static constexpr uint8_t kId = 178;
    uint16_t id = 0;
    float health = 0;
    bool read(BitStream& in);
};

// ---- this client's player
struct ArmedWeapon {
    static constexpr uint8_t kId = 67;
    uint32_t weapon = 0;
    bool read(BitStream& in);
};
struct Ammo {
    static constexpr uint8_t kId = 145;
    uint8_t weapon = 0;
    uint16_t ammo = 0;
    bool read(BitStream& in);
};
struct SpecialAction {
    static constexpr uint8_t kId = 88;
    uint8_t action = 0;
    bool read(BitStream& in);
};
struct PlayerSpeed {
    static constexpr uint8_t kId = 90;
    Vec speed;  // game units per 1/50 s
    bool read(BitStream& in);
};
struct DrunkLevel {
    static constexpr uint8_t kId = 35;
    int32_t level = 0;
    bool read(BitStream& in);
};
struct DrunkEffect {
    static constexpr uint8_t kId = 92;
    uint32_t level = 0;
    bool read(BitStream& in);
};
struct PlayerOpcode03FD {
    static constexpr uint8_t kId = 150;
    uint32_t value = 0;
    bool read(BitStream& in);
};
struct WantedLevel {
    static constexpr uint8_t kId = 133;
    uint8_t level = 0;
    bool read(BitStream& in);
};
struct PosFindZ {
    static constexpr uint8_t kId = 13;
    Vec pos;
    bool read(BitStream& in);
};
struct FightingStyle {
    static constexpr uint8_t kId = 89;
    uint16_t player = 0;
    uint8_t style = 4;
    bool read(BitStream& in);
};
struct SkillLevel {
    static constexpr uint8_t kId = 34;
    uint16_t player = 0;
    uint32_t skill = 0;  // WEAPONSKILL_*
    uint16_t level = 0;  // 0..999
    bool read(BitStream& in);
};
struct PlayerTeam {
    static constexpr uint8_t kId = 69;
    uint16_t player = 0;
    uint8_t team = 255;
    bool read(BitStream& in);
};
struct WorldBounds {
    static constexpr uint8_t kId = 17;
    float max_x = 0, min_x = 0, max_y = 0, min_y = 0;
    bool read(BitStream& in);
};
struct WorldTime {  // SetWorldTime: the hour
    static constexpr uint8_t kId = 94;
    uint8_t hour = 12;
    bool read(BitStream& in);
};
struct Clock {
    static constexpr uint8_t kId = 30;
    uint8_t show = 0;
    bool read(BitStream& in);
};
struct Gravity {
    static constexpr uint8_t kId = 146;
    float gravity = 0.008f;
    bool read(BitStream& in);
};
struct VirtualWorld {
    static constexpr uint8_t kId = 48;
    int32_t world = 0;
    bool read(BitStream& in);
};
struct Widescreen {
    static constexpr uint8_t kId = 111;
    uint8_t on = 0;
    bool read(BitStream& in);
};
struct PlaySound {
    static constexpr uint8_t kId = 16;
    uint32_t sound = 0;
    Vec pos;
    bool read(BitStream& in);
};
struct Explosion {
    static constexpr uint8_t kId = 79;
    Vec pos;
    uint32_t type = 0;
    float radius = 0;
    bool read(BitStream& in);
};
struct PlayerDeath {  // another player died
    static constexpr uint8_t kId = 166;
    uint16_t player = 0;
    bool read(BitStream& in);
};
struct DeathMessage {  // a line of the kill list
    static constexpr uint8_t kId = 55;
    uint16_t killer = kNobody, player = kNobody;
    uint8_t reason = 0;  // a weapon, or 200 and up for other deaths
    bool read(BitStream& in);
};
struct InterpolateCamera {
    static constexpr uint8_t kId = 82;
    bool position = false;  // the place of the camera moves, else the point it looks at
    Vec from, to;
    uint32_t time = 0;
    uint8_t cut = 2;  // 1 = move smoothly
    bool read(BitStream& in);
};
struct Spectating {
    static constexpr uint8_t kId = 124;
    uint32_t on = 0;
    bool read(BitStream& in);
};
struct SpectatePlayer {
    static constexpr uint8_t kId = 126;
    uint16_t player = 0;
    uint8_t mode = 1;  // 1 normal, 2 fixed, 3 side
    bool read(BitStream& in);
};
struct SpectateVehicle {
    static constexpr uint8_t kId = 127;
    uint16_t vehicle = 0;
    uint8_t mode = 1;
    bool read(BitStream& in);
};

// ---- more of the world
struct RemoveBuilding {
    static constexpr uint8_t kId = 43;
    uint32_t model = 0;  // -1 = all
    Vec pos;
    float radius = 0;
    bool read(BitStream& in);
};
struct RaceCheckpointSet {
    static constexpr uint8_t kId = 38;
    uint8_t type = 0;
    Vec pos, next;
    float size = 0;
    bool read(BitStream& in);
};
constexpr uint8_t kRaceCheckpointHide = 39;  // no payload
struct GangZoneShow {
    static constexpr uint8_t kId = 108;
    uint16_t id = 0;
    float min_x = 0, min_y = 0, max_x = 0, max_y = 0;
    uint32_t colour = 0;  // 0xAABBGGRR
    bool read(BitStream& in);
};
struct GangZoneHide {
    static constexpr uint8_t kId = 120;
    uint16_t id = 0;
    bool read(BitStream& in);
};
struct GangZoneFlash {
    static constexpr uint8_t kId = 121;
    uint16_t id = 0;
    uint32_t colour = 0;  // 0xAABBGGRR
    bool read(BitStream& in);
};
struct GangZoneStop {
    static constexpr uint8_t kId = 85;
    uint16_t id = 0;
    bool read(BitStream& in);
};
struct AttachObjectToPlayer {
    static constexpr uint8_t kId = 75;
    uint16_t object = 0, player = 0;
    Vec offset, rot;
    bool read(BitStream& in);
};
struct AttachedObject {  // SetPlayerAttachedObject
    static constexpr uint8_t kId = 113;
    uint16_t player = 0;
    uint32_t index = 0;
    bool create = false;
    uint32_t model = 0, bone = 0;
    Vec offset, rot, scale;
    uint32_t colour1 = 0, colour2 = 0;  // 0xAABBGGRR
    bool read(BitStream& in);
};
struct AudioStream {  // PlayAudioStreamForPlayer
    static constexpr uint8_t kId = 41;
    std::string url;
    Vec pos;
    float distance = 0;   // from pos, then it is not heard any more
    uint8_t around = 0;   // only there; else everywhere
    bool read(BitStream& in);
};
constexpr uint8_t kAudioStreamStop = 42;  // StopAudioStreamForPlayer
struct MenuCreate {  // CreateMenu and all that belongs to it, sent before the menu is shown
    static constexpr uint8_t kId = 76;
    static constexpr int kRows = 12, kColumns = 2;
    uint8_t id = 0;
    int columns = 1;
    std::string title;
    float x = 0, y = 0;         // in SA's 640 x 448
    float width[kColumns] = {};
    bool enabled = true;        // DisableMenu
    bool row_enabled[kRows] = {};  // DisableMenuRow
    std::string header[kColumns];
    std::vector<std::string> rows[kColumns];
    bool read(BitStream& in);
};
struct MenuShow {
    static constexpr uint8_t kId = 77;
    uint8_t id = 0;
    bool read(BitStream& in);
};
struct MenuHide {
    static constexpr uint8_t kId = 78;
    uint8_t id = 0;
    bool read(BitStream& in);
};
struct CameraOnObject {  // AttachCameraToObject
    static constexpr uint8_t kId = 81;
    uint16_t object = 0;
    bool read(BitStream& in);
};
struct ObjectNoCamera {  // SetObjectNoCameraCol
    static constexpr uint8_t kId = 169;
    uint16_t object = 0;
    bool read(BitStream& in);
};
struct CameraTargeting {  // EnablePlayerCameraTarget: the server wants to know what the camera looks at
    static constexpr uint8_t kId = 170;
    bool on = false;
    bool read(BitStream& in);
};
constexpr uint8_t kObjectSelect = 27;  // SelectObject, nothing in it; the client answers with the same number
constexpr uint8_t kEditCancel = 28;    // CancelEdit
struct EditWorn {  // EditAttachedObject, and with what became of it the client's answer
    static constexpr uint8_t kId = 116;
    int32_t slot = 0;
    bool read(BitStream& in);
};
struct EditObject {  // EditObject, EditPlayerObject, the same
    static constexpr uint8_t kId = 117;
    bool player_object = false;
    uint16_t object = 0;
    bool read(BitStream& in);
};
struct TextDrawSelect {  // SelectTextDraw / CancelSelectTextDraw
    static constexpr uint8_t kId = 83;
    bool on = false;
    uint32_t hover_colour = 0;  // 0xRRGGBBAA, not like the colours of the text draws themselves
    bool read(BitStream& in);
};
struct Scores {  // the answer to our request for the score board
    static constexpr uint8_t kId = 155;
    struct Row {
        uint16_t player = 0;
        int32_t score = 0;
        uint32_t ping = 0;
    };
    std::vector<Row> rows;
    bool read(BitStream& in);
};

// An unused word, followed by no action.
struct Rpc64 {
    static constexpr uint8_t kId = 64;
    uint16_t ignored = 0;
    bool read(BitStream& in);
};
// Twenty-four network stat samples from the server, kept for the connection panel.
struct SrvNetStats {
    static constexpr uint8_t kId = 102;
    uint8_t history[0x128] = {};
    bool read(BitStream& in);
};
// A short crime preview: whose crime, which model and colour, and where it happened.
struct PlayCrimeReport {
    static constexpr uint8_t kId = 112;
    bool use_vehicle = false;
    uint32_t model = 0, colour = 0, first = 0;
    Vec pos;
    bool read(BitStream& in);
};
constexpr uint8_t kRpc125 = 125;  // an empty notification
// A weapon pickup removed by its owner.
struct DestroyWeaponPickup {
    static constexpr uint8_t kId = 151;
    uint8_t owner = 0;
    bool read(BitStream& in);
};

// The RPCs above plus the ones without a payload (37 = no checkpoint, kLeaveVehicle, kRaceCheckpointHide): the network
// thread hands them to the game as they are.
bool is_world_rpc(uint8_t id);

// One line for a log, empty for an RPC that is not one of these. Moves the read position.
std::string describe(uint8_t id, BitStream& in);

}  // namespace sampde::net::msg
