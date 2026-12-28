"""Builds the script SA-MP's world runs on in GTA SA Definitive Edition.

    build_scm.py client/res/world_main.bin      the MAIN code, which the client carries and puts into the
                                                player's own copy of the script (client/src/worldmod.cpp)
    build_scm.py <mainV1.scm> <out.scm>         a whole script file, for looking at it

The game's header stays (globals, models, mission and streamed-script tables), so the engine's sanity checks
pass; only the code of the MAIN thread is ours:

* no missions, zero ped/car density, no wanted level;
* SA-MP "connecting" view: player hidden and frozen, HUD off, camera over the LS beach;
* every frame draws CHAT_LINES text lines (GXT keys SAMPC0..SAMPC9, served by the client
  DLL's CText::Get hook) with colours from bridge globals;
* executes commands the client DLL writes into bridge globals (spawn, back to the view);
* starts the game's own script for the parachute, as its MAIN and SA-MP's do.

Bridge globals (keep in sync with client/src/game/bridge.h):
  $12000 CMD    DLL -> SCM: 1 = spawn, 2 = connecting view, 3 = set position (args 0-2),
                4 = set heading (arg 0), 5 = camera behind player, 6 = time (int args
                hour, minute), 7 = weather (int arg 0); SCM resets it to 0
  $12001..4     spawn x, y, z, heading (float)
  $12005        spawn skin model id
  $12006 STATE  SCM -> DLL: 1 = connecting view, 2 = spawned
  $12007 MAGIC  SCM -> DLL: 0x53414D50 once this script runs
  $12010 + 3*i  chat line i colour r, g, b
  $12040..2     command arguments
  $12044..7     SCM -> DLL while spawned: player x, y, z, heading (float)
  $12048        SCM -> DLL while spawned: player health (int)
  $12049        SCM internal: the empty decision maker (m_empty.ped) for remote players
  $12050..2     SCM -> DLL while spawned: player velocity, game units per frame (float)
  slots         32 remote players x 16 globals at 0xF1B0 (inside MAIN, skipped by its first jump):
                +0 CMD (1 create, 2 delete, 3 teleport, 4 walk, 5 stop), +1 skin, +2..4 x y z,
                +5 heading, +6 move state, +7 char handle, +8 STATE (1 = exists), +9..11 char x y z
"""
import struct, sys

MAIN_CODE_OFFSET = 0xF1A8  # first opcode of MAIN (03A4 script_name 'MAIN')
GLOBALS_END = 0xC180       # end of the global variable space (first segment)


END = ('end',)             # after the last argument of a command that takes any number of them


class Asm:
    def __init__(self, base):
        self.base, self.buf, self.labels, self.fixups = base, bytearray(), {}, []

    def here(self):
        return self.base + len(self.buf)

    def label(self, name):
        assert name not in self.labels, name
        self.labels[name] = self.here()

    def op(self, code, *args):
        self.buf += struct.pack('<H', code)
        for a in args:
            if isinstance(a, float):
                self.buf += b'\x06' + struct.pack('<f', a)
            elif isinstance(a, tuple) and a[0] == 'g':
                self.buf += b'\x02' + struct.pack('<H', a[1] * 4)
            elif isinstance(a, tuple) and a[0] == 'str8':
                self.buf += b'\x09' + a[1].encode().ljust(8, b'\0')
            elif a is END:
                self.buf += b'\x00'
            elif isinstance(a, tuple) and a[0] == 'label':
                self.buf += b'\x01'
                self.fixups.append((len(self.buf), a[1]))
                self.buf += b'\0\0\0\0'
            elif -128 <= a <= 127:
                self.buf += b'\x04' + struct.pack('<b', a)
            elif -32768 <= a <= 32767:
                self.buf += b'\x05' + struct.pack('<h', a)
            else:
                self.buf += b'\x01' + struct.pack('<i', a)

    def finish(self):
        for pos, name in self.fixups:
            struct.pack_into('<i', self.buf, pos, self.labels[name])
        return bytes(self.buf)


G = lambda i: ('g', i)
L = lambda name: ('label', name)
PLAYER_CHAR, PLAYER_ACTOR, ONMISSION = G(2), G(3), G(410)  # same globals as the original script

BRIDGE = 12000
CMD, SX, SY, SZ, SA, SKIN, STATE, MAGIC = (G(BRIDGE + i) for i in range(8))
COLOUR_BASE = BRIDGE + 10
MAGIC_VALUE = 0x53414D50
CMD_SPAWN, CMD_VIEW, CMD_SETPOS, CMD_HEADING, CMD_CAMBEHIND, CMD_TIME, CMD_WEATHER = 1, 2, 3, 4, 5, 6, 7
ARG0, ARG1, ARG2 = (G(BRIDGE + 40 + i) for i in range(3))
POSX, POSY, POSZ, POSA, HEALTH = (G(BRIDGE + 44 + i) for i in range(5))
DECISION_MAKER = G(BRIDGE + 49)
VELX, VELY, VELZ = (G(BRIDGE + 50 + i) for i in range(3))
BRIDGE_TOP = BRIDGE + 53  # first global after the bridge block

# Remote player slots, keep in sync with client/src/game/bridge.h.
SLOT_OFFSET = 0xF1B0      # MAIN starts with a jump over this block
SLOT_SIZE, SLOT_COUNT = 16, 32
SLOT_END = SLOT_OFFSET + SLOT_SIZE * SLOT_COUNT * 4
SLOT_CREATE, SLOT_DELETE, SLOT_TELEPORT, SLOT_WALK, SLOT_STOP = 1, 2, 3, 4, 5
PEDTYPE_CIVMALE = 4
STATE_VIEW, STATE_SPAWNED = 1, 2

# The parachute: free fall, opening, steering and landing are a streamed script of the game's, the first in its header.
# MAIN gives it the numbers of the flight and runs it while the player has a parachute.
WEAPON_PARACHUTE, SCRIPT_PARACHUTE, PARACHUTES_RUNNING = 46, 0, G(716)
PARACHUTE_FLIGHT = ((2910, 5.0), (2911, -5.0), (2912, 8.5), (2913, -1.5), (2914, -30.0), (2915, 32.0), (2920, 1))

CHAT_LINES = 10
CHAT_X, CHAT_Y, CHAT_STEP = 3.0, 4.0, 9.0  # 640x448 script text space
CHAT_SCALE = (0.21, 0.90)

# SA-MP's camera while connecting (CNetGame ctor): over Verona Beach looking at Santa Maria.
VIEW_CAM = (1093.0, -2036.0, 90.0)
VIEW_LOOK = (384.0, -1557.0, 20.0)


def connecting_view(a):
    a.op(0x01B4, PLAYER_CHAR, 0)          # set_player_control off
    a.op(0x0337, PLAYER_ACTOR, 0)         # set_char_visible off
    a.op(0x04D7, PLAYER_ACTOR, 1)         # freeze_char_position on
    a.op(0x0860, PLAYER_ACTOR, 0)         # link_char_to_interior, set_interior: the view is outside, wherever the
    a.op(0x04BB, 0)                       # player was; in an interior the game keeps the sky and the land hidden
    a.op(0x00A1, PLAYER_ACTOR, *VIEW_LOOK)  # park the player under the view (streaming focus)
    a.op(0x0826, 0)                       # display_hud off
    a.op(0x0581, 0)                       # display_radar off
    a.op(0x015F, *VIEW_CAM, 0.0, 0.0, 0.0)  # set_fixed_camera_position
    a.op(0x0160, *VIEW_LOOK, 2)           # point_camera_at_point (jump cut)
    a.op(0x0004, STATE, STATE_VIEW)
    a.op(0x0004, CMD, 0)


def chat_lines(a):
    a.op(0x03F0, 1)                       # use_text_commands
    for i in range(CHAT_LINES):
        r, g, b = (G(COLOUR_BASE + 3 * i + k) for k in range(3))
        a.op(0x0349, 1)                   # set_text_font (1 = standard)
        a.op(0x033F, *CHAT_SCALE)         # set_text_scale
        a.op(0x0348, 1)                   # set_text_proportional
        a.op(0x0343, 640.0)               # set_text_wrapx
        a.op(0x0340, r, g, b, 255)        # set_text_colour
        a.op(0x081C, 1, 0, 0, 0, 255)     # set_text_edge 1, black
        a.op(0x033E, CHAT_X, CHAT_Y + CHAT_STEP * i, ('str8', 'SAMPC%d' % i))  # display_text


def parachute(a):
    a.op(0x00D6, 0)                       # if
    a.op(0x0491, PLAYER_ACTOR, WEAPON_PARACHUTE)  # has_char_got_weapon
    a.op(0x004D, L('no_parachute'))       # else_jump
    a.op(0x0926, SCRIPT_PARACHUTE, PARACHUTES_RUNNING)  # get_number_of_instances_of_streamed_script
    a.op(0x00D6, 0)                       # if
    a.op(0x0038, PARACHUTES_RUNNING, 0)   #   none
    a.op(0x004D, L('parachute_done'))     # else_jump
    a.op(0x08A9, SCRIPT_PARACHUTE)        # stream_script
    a.op(0x00D6, 0)                       # if
    a.op(0x08AB, SCRIPT_PARACHUTE)        #   has_streamed_script_loaded
    a.op(0x004D, L('parachute_done'))     # else_jump: again next frame
    a.op(0x0913, SCRIPT_PARACHUTE, END)   # start_new_streamed_script
    a.op(0x0002, L('parachute_done'))
    a.label('no_parachute')
    a.op(0x090F, SCRIPT_PARACHUTE)        # mark_streamed_script_as_no_longer_needed
    a.label('parachute_done')


def spawn(a):
    a.op(0x0247, SKIN)                    # request_model
    a.op(0x038B)                          # load_all_models_now
    a.label('spawn_wait')
    a.op(0x00D6, 0)                       # if
    a.op(0x0248, SKIN)                    #   has_model_loaded
    a.op(0x004D, L('spawn_not_loaded'))   # else_jump
    a.op(0x0002, L('spawn_loaded'))
    a.label('spawn_not_loaded')
    a.op(0x0001, 0)                       # wait 0
    a.op(0x0002, L('spawn_wait'))
    a.label('spawn_loaded')
    a.op(0x09C7, PLAYER_CHAR, SKIN)       # set_player_model
    a.op(0x0249, SKIN)                    # mark_model_as_no_longer_needed
    a.op(0x04E4, SX, SY)                  # request_collision
    a.op(0x03CB, SX, SY, SZ)              # load_scene
    a.op(0x00A1, PLAYER_ACTOR, SX, SY, SZ)  # set_char_coordinates
    a.op(0x0173, PLAYER_ACTOR, SA)        # set_char_heading
    a.op(0x0337, PLAYER_ACTOR, 1)         # set_char_visible on
    a.op(0x04D7, PLAYER_ACTOR, 0)         # freeze_char_position off
    a.op(0x02EB)                          # restore_camera_jumpcut
    a.op(0x0373)                          # set_camera_behind_player
    a.op(0x0826, 1)                       # display_hud on
    a.op(0x0581, 1)                       # display_radar on
    a.op(0x01B4, PLAYER_CHAR, 1)          # set_player_control on
    a.op(0x0004, STATE, STATE_SPAWNED)
    a.op(0x0004, CMD, 0)


def remote_slot(a, i):
    """One remote player: runs the command the DLL left in the slot, reports where the char is."""
    v = [G(SLOT_OFFSET // 4 + i * SLOT_SIZE + k) for k in range(12)]
    cmd, skin, x, y, z, heading, move, char, state, px, py, pz = v
    p = 'slot%d_' % i

    def unless(cond_op, *args, to):        # jump to `to` when the condition is false
        a.op(0x00D6, 0)
        a.op(cond_op, *args)
        a.op(0x004D, L(to))

    unless(0x0038, cmd, SLOT_CREATE, to=p + 'not_create')
    a.op(0x0247, skin)                    # request_model
    unless(0x0248, skin, to=p + 'next')   # has_model_loaded, else try again next frame
    a.op(0x009A, PEDTYPE_CIVMALE, skin, x, y, z, char)  # create_char
    a.op(0x0173, char, heading)           # set_char_heading
    a.op(0x060B, char, DECISION_MAKER)    # set_char_decision_maker: no reactions of its own
    a.op(0x02AB, char, 1, 1, 1, 1, 1)     # set_char_proofs: the server owns its health
    a.op(0x0568, char, 1)                 # set_char_never_targetted
    a.op(0x087E, char, 0)                 # set_char_drops_weapons_when_dead off
    a.op(0x0249, skin)                    # mark_model_as_no_longer_needed
    a.op(0x0004, state, 1)
    a.op(0x0004, cmd, 0)
    a.op(0x0002, L(p + 'next'))
    a.label(p + 'not_create')

    unless(0x0038, cmd, SLOT_DELETE, to=p + 'not_delete')
    unless(0x0038, state, 1, to=p + 'deleted')
    unless(0x056D, char, to=p + 'deleted')  # does_char_exist
    a.op(0x009B, char)                    # delete_char
    a.label(p + 'deleted')
    a.op(0x0004, state, 0)
    a.op(0x0004, cmd, 0)
    a.op(0x0002, L(p + 'next'))
    a.label(p + 'not_delete')

    unless(0x0038, state, 1, to=p + 'absent')
    unless(0x056D, char, to=p + 'lost')
    unless(0x0038, cmd, SLOT_TELEPORT, to=p + 'not_teleport')
    a.op(0x0972, char, x, y, z)           # set_char_coordinates_no_offset
    a.op(0x0173, char, heading)
    a.op(0x0004, cmd, 0)
    a.label(p + 'not_teleport')
    unless(0x0038, cmd, SLOT_WALK, to=p + 'not_walk')
    a.op(0x05D3, char, x, y, z, move, 2000)  # task_go_straight_to_coord
    a.op(0x0004, cmd, 0)
    a.label(p + 'not_walk')
    unless(0x0038, cmd, SLOT_STOP, to=p + 'not_stop')
    a.op(0x0687, char)                    # clear_char_tasks
    a.op(0x0173, char, heading)
    a.op(0x0004, cmd, 0)
    a.label(p + 'not_stop')
    a.op(0x00A0, char, px, py, pz)        # get_char_coordinates
    a.op(0x0002, L(p + 'next'))
    a.label(p + 'lost')                   # the game removed it: the DLL creates it again
    a.op(0x0004, state, 0)
    a.label(p + 'absent')
    a.op(0x0004, cmd, 0)                  # nothing to move
    a.label(p + 'next')


def main_code():
    assert COLOUR_BASE + 3 * CHAT_LINES <= BRIDGE + 40
    assert SLOT_END < 0x10000  # globals use 16-bit offsets
    a = Asm(MAIN_CODE_OFFSET)
    a.op(0x0002, L('start'))              # jump over the remote player slots
    assert a.here() <= SLOT_OFFSET
    a.buf += bytes(SLOT_END - a.here())   # the slots start zeroed
    a.label('start')
    a.op(0x03A4, ('str8', 'MAIN'))        # script_name
    a.op(0x016A, 0, 0)                    # do_fade 0ms out
    a.op(0x08F8, 0)                       # no stat update boxes
    a.op(0x042C, 0)                       # total missions = 0
    a.op(0x0111, 0)                       # no wasted/busted script check
    a.op(0x00C0, 12, 0)                   # time 12:00
    a.op(0x01B6, 1)                       # force_weather_now 1 (SA-MP default)
    a.op(0x04E4, VIEW_LOOK[0], VIEW_LOOK[1])  # request_collision
    a.op(0x03CB, *VIEW_LOOK)              # load_scene
    a.op(0x0053, 0, *VIEW_LOOK, PLAYER_CHAR)  # create_player
    a.op(0x01F5, PLAYER_CHAR, PLAYER_ACTOR)   # get_player_char
    a.op(0x0180, ONMISSION)               # declare on-mission flag var
    a.op(0x01F0, 0)                       # max wanted level 0
    a.op(0x04BB, 0)                       # interior 0
    a.op(0x060A, 0, DECISION_MAKER)       # load_char_decision_maker 0 = m_empty.ped
    for number, value in PARACHUTE_FLIGHT:
        a.op(0x0005 if isinstance(value, float) else 0x0004, G(number), value)
    a.op(0x0004, MAGIC, MAGIC_VALUE)
    a.label('view')
    connecting_view(a)
    a.op(0x016A, 1000, 1)                 # fade in 1s
    a.label('loop')
    a.op(0x0001, 0)                       # wait 0
    a.op(0x01EB, 0.0)                     # car density 0
    a.op(0x03DE, 0.0)                     # ped density 0
    chat_lines(a)
    parachute(a)
    # While spawned, report the player for the on-foot sync.
    a.op(0x00D6, 0)                       # if
    a.op(0x0038, STATE, STATE_SPAWNED)    #   $STATE == spawned
    a.op(0x004D, L('no_report'))          # else_jump
    a.op(0x00A0, PLAYER_ACTOR, POSX, POSY, POSZ)  # get_char_coordinates
    a.op(0x0172, PLAYER_ACTOR, POSA)      # get_char_heading
    a.op(0x0226, PLAYER_ACTOR, HEALTH)    # get_char_health
    a.op(0x083D, PLAYER_ACTOR, VELX, VELY, VELZ)  # get_char_velocity
    a.label('no_report')
    for i in range(SLOT_COUNT):
        remote_slot(a, i)
    a.op(0x00D6, 0)                       # if
    a.op(0x0038, CMD, CMD_SPAWN)          #   $CMD == spawn
    a.op(0x004D, L('not_spawn'))          # else_jump
    spawn(a)
    a.op(0x0002, L('loop'))
    a.label('not_spawn')
    a.op(0x00D6, 0)                       # if
    a.op(0x0038, CMD, CMD_VIEW)           #   $CMD == connecting view
    a.op(0x004D, L('not_view'))           # else_jump
    a.op(0x0002, L('view'))
    a.label('not_view')
    a.op(0x00D6, 0)                       # if
    a.op(0x0038, CMD, CMD_SETPOS)         #   $CMD == set position
    a.op(0x004D, L('not_setpos'))         # else_jump
    a.op(0x04E4, ARG0, ARG1)              # request_collision
    a.op(0x00A1, PLAYER_ACTOR, ARG0, ARG1, ARG2)  # set_char_coordinates
    a.op(0x0004, CMD, 0)
    a.op(0x0002, L('loop'))
    a.label('not_setpos')
    a.op(0x00D6, 0)                       # if
    a.op(0x0038, CMD, CMD_HEADING)        #   $CMD == set heading
    a.op(0x004D, L('not_heading'))        # else_jump
    a.op(0x0173, PLAYER_ACTOR, ARG0)      # set_char_heading
    a.op(0x0004, CMD, 0)
    a.op(0x0002, L('loop'))
    a.label('not_heading')
    a.op(0x00D6, 0)                       # if
    a.op(0x0038, CMD, CMD_CAMBEHIND)      #   $CMD == camera behind player
    a.op(0x004D, L('not_cambehind'))      # else_jump
    a.op(0x02EB)                          # restore_camera_jumpcut
    a.op(0x0373)                          # set_camera_behind_player
    a.op(0x0004, CMD, 0)
    a.op(0x0002, L('loop'))
    a.label('not_cambehind')
    a.op(0x00D6, 0)                       # if
    a.op(0x0038, CMD, CMD_TIME)           #   $CMD == time of day
    a.op(0x004D, L('not_time'))           # else_jump
    a.op(0x00C0, ARG0, ARG1)              # set_time_of_day
    a.op(0x0004, CMD, 0)
    a.op(0x0002, L('loop'))
    a.label('not_time')
    a.op(0x00D6, 0)                       # if
    a.op(0x0038, CMD, CMD_WEATHER)        #   $CMD == weather
    a.op(0x004D, L('loop'))               # else_jump
    a.op(0x01B6, ARG0)                    # force_weather_now
    a.op(0x0004, CMD, 0)
    a.op(0x0002, L('loop'))

    return a.finish()


def build(src, dst):
    data = bytearray(open(src, 'rb').read())
    main_size = struct.unpack_from('<I', data, 0xE664 + 8)[0]
    top = BRIDGE_TOP * 4
    assert top < GLOBALS_END and not any(data[BRIDGE * 4:top]), 'bridge globals overlap data'
    code = main_code()
    assert MAIN_CODE_OFFSET + len(code) < main_size, 'MAIN code too big'
    data[MAIN_CODE_OFFSET:MAIN_CODE_OFFSET + len(code)] = code
    open(dst, 'wb').write(data)
    print(f'wrote {dst}: {len(code)} bytes of MAIN code, size {len(data)}')


if __name__ == '__main__':
    if len(sys.argv) == 2:
        code = main_code()
        open(sys.argv[1], 'wb').write(code)
        print(f'wrote {sys.argv[1]}: {len(code)} bytes of MAIN code')
    else:
        build(sys.argv[1], sys.argv[2])
