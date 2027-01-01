cmake_minimum_required(VERSION 3.20)
project(samp_de LANGUAGES C CXX ASM_MASM RC)

if(NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
  message(FATAL_ERROR "samp-de targets the x64 game only: configure from an x64 developer prompt")
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
# Static CRT: the proxy must not depend on whatever runtime the user has installed.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

add_library(minhook STATIC
  third_party/minhook/src/buffer.c
  third_party/minhook/src/hook.c
  third_party/minhook/src/trampoline.c
  third_party/minhook/src/hde/hde64.c)
target_include_directories(minhook PUBLIC third_party/minhook/include)

# FreeType rasterizes the UI fonts with hinting (sharp small text).
set(CMAKE_POLICY_DEFAULT_CMP0091 NEW)  # FreeType must use our static CRT too
set(FT_DISABLE_ZLIB ON CACHE BOOL "" FORCE)
set(FT_DISABLE_BZIP2 ON CACHE BOOL "" FORCE)
set(FT_DISABLE_PNG ON CACHE BOOL "" FORCE)
set(FT_DISABLE_HARFBUZZ ON CACHE BOOL "" FORCE)
set(FT_DISABLE_BROTLI ON CACHE BOOL "" FORCE)
set(SKIP_INSTALL_ALL ON CACHE BOOL "" FORCE)
add_subdirectory(third_party/freetype EXCLUDE_FROM_ALL)

# Draws our UI over the game (Direct3D 11).
add_library(imgui STATIC
  third_party/imgui/imgui.cpp
  third_party/imgui/imgui_draw.cpp
  third_party/imgui/imgui_tables.cpp
  third_party/imgui/imgui_widgets.cpp
  third_party/imgui/backends/imgui_impl_dx11.cpp
  third_party/imgui/misc/freetype/imgui_freetype.cpp)
target_link_libraries(imgui PUBLIC freetype)
target_include_directories(imgui SYSTEM PUBLIC third_party/imgui third_party/imgui/backends third_party/imgui/misc/freetype)
target_compile_definitions(imgui PUBLIC
  IMGUI_DISABLE_DEMO_WINDOWS IMGUI_DISABLE_DEBUG_TOOLS IMGUI_DISABLE_WIN32_FUNCTIONS IMGUI_ENABLE_FREETYPE)

# What the music of a server comes as: MP3 (minimp3, a header) and Ogg Vorbis, the parts that decode.
file(GLOB SAMPDE_VORBIS CONFIGURE_DEPENDS third_party/vorbis/lib/*.c)
add_library(vorbis STATIC third_party/ogg/src/bitwise.c third_party/ogg/src/framing.c ${SAMPDE_VORBIS})
target_include_directories(vorbis SYSTEM PUBLIC third_party/ogg/include third_party/vorbis/include)
target_include_directories(vorbis PRIVATE third_party/vorbis/lib)
target_compile_options(vorbis PRIVATE /W0)
add_library(samp_sound STATIC
  client/src/sound/clip.cpp
  client/src/sound/loopvoice.cpp
  client/src/sound/decode.cpp
  client/src/sound/download.cpp
  client/src/sound/player.cpp)
target_include_directories(samp_sound PUBLIC client/src)
target_include_directories(samp_sound SYSTEM PRIVATE third_party/minimp3)
target_compile_definitions(samp_sound PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX UNICODE _UNICODE)
target_compile_options(samp_sound PRIVATE /W4 /permissive- /utf-8 /EHsc)
target_link_libraries(samp_sound PRIVATE vorbis ws2_32 winhttp ole32)

# SA-MP network code (RakNet-compatible transport + SA-MP session), shared by the
# client DLL and the console probe.
add_library(samp_net STATIC
  client/src/debuglog.cpp
  client/src/keynames.cpp
  client/src/lang.cpp
  client/src/net/animations.cpp
  client/src/net/auth.cpp
  client/src/net/sha1.cpp
  client/src/net/bitstream.cpp
  client/src/net/netlog.cpp
  client/src/net/rak.cpp
  client/src/net/strcomp.cpp
  client/src/net/messages.cpp
  client/src/net/samp.cpp
  client/src/servertext.cpp)
target_include_directories(samp_net PUBLIC client/src)
target_compile_definitions(samp_net PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
target_compile_options(samp_net PRIVATE /W4 /permissive- /utf-8 /EHsc)
target_link_libraries(samp_net PUBLIC ws2_32)

# The client's texts are built in, one file for each language. A new file in client/lang is found by itself.
file(GLOB SAMPDE_LANGUAGES CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/client/lang/*.txt")
set(SAMPDE_LANGUAGES_RC "")
foreach(SAMPDE_LANGUAGE ${SAMPDE_LANGUAGES})
  get_filename_component(SAMPDE_LANGUAGE_TAG "${SAMPDE_LANGUAGE}" NAME_WE)
  string(APPEND SAMPDE_LANGUAGES_RC "${SAMPDE_LANGUAGE_TAG} SAMPDE_LANG \"${SAMPDE_LANGUAGE}\"\n")
endforeach()
file(CONFIGURE OUTPUT "${CMAKE_BINARY_DIR}/languages.rc" CONTENT "${SAMPDE_LANGUAGES_RC}")
set_source_files_properties("${CMAKE_BINARY_DIR}/languages.rc" PROPERTIES OBJECT_DEPENDS "${SAMPDE_LANGUAGES}")

# The client is a proxy for the system version.dll, which SanAndreas.exe imports
# from its own folder first.
add_library(samp_client SHARED
  client/version.def
  client/src/proxy_stubs.asm
  client/src/proxy_version.cpp
  client/src/dllmain.cpp
  client/src/log.cpp
  client/src/config.cpp
  client/src/hooks.cpp
  client/src/crashlog.cpp
  client/src/audio.cpp
  client/src/langfiles.cpp
  client/src/settings.cpp
  client/src/userfiles.cpp
  client/src/worldmod.cpp
  client/src/gamepak.cpp
  client/src/input.cpp
  client/src/game/bones.cpp
  client/src/game/boot.cpp
  client/src/game/films.cpp
  client/src/game/bridge.cpp
  client/src/game/camera.cpp
  client/src/game/music.cpp
  client/src/game/platerules.cpp
  client/src/game/plates.cpp
  client/src/game/car.cpp
  client/src/game/carpaint.cpp
  client/src/game/commands.cpp
  client/src/game/crowd.cpp
  client/src/game/driveby.cpp
  client/src/game/arrival.cpp
  client/src/game/finescene.cpp
  client/src/game/streamer.cpp
  client/src/game/footing.cpp
  client/src/game/acting.cpp
  client/src/game/pillion.cpp
  client/src/game/poses.cpp
  client/src/game/shots.cpp
  client/src/game/photos.cpp
  client/src/game/damage.cpp
  client/src/game/firstsight.cpp
  client/src/game/realload.cpp
  client/src/game/climbing.cpp
  client/src/game/playerinfo.cpp
  client/src/game/gunwalk.cpp
  client/src/game/weaponswitch.cpp
  client/src/game/socialclub.cpp
  client/src/game/enginesound.cpp
  client/src/game/firstperson.cpp
  client/src/game/adrift.cpp
  client/src/game/follow.cpp
  client/src/game/limits.cpp
  client/src/game/localplayer.cpp
  client/src/game/native.cpp
  client/src/game/online.cpp
  client/src/game/orders.cpp
  client/src/game/outdoors.cpp
  client/src/game/ped.cpp
  client/src/game/remote.cpp
  client/src/game/riders.cpp
  client/src/game/singleplayer.cpp
  client/src/game/pedmodels.cpp
  client/src/game/skins.cpp
  client/src/game/sky.cpp
  client/src/game/tags.cpp
  client/src/game/vehicles.cpp
  client/src/game/vehicleasset.cpp
  client/src/game/vehicleprototype.cpp
  client/src/game/entrances.cpp
  client/src/game/objects.cpp
  client/src/game/actors.cpp
  client/src/game/worn.cpp
  client/src/perf.cpp
  client/src/game/materials.cpp
  client/src/game/matrules.cpp
  client/src/game/slots.cpp
  client/src/game/pictures.cpp
  client/src/game/textures.cpp
  client/src/game/runmesh.cpp
  client/src/game/sampmodels.cpp
  client/src/ui/png.cpp
  client/src/ui/signtext.cpp
  client/src/game/pakindex.cpp
  client/src/game/buildings.cpp
  client/src/game/surfaces.cpp
  client/src/game/grass.cpp
  client/src/game/grass_stub.asm
  client/src/game/followcam.cpp
  client/src/game/sacamera.cpp
  client/src/game/sakeys.cpp
  client/src/game/seats.cpp
  client/src/game/mapactors.cpp
  client/src/game/ue.cpp
  client/src/game/pickups.cpp
  client/src/game/radar.cpp
  client/src/game/radarmap.cpp
  client/src/game/gangzones.cpp
  client/src/game/gaps.cpp
  client/src/game/goggles.cpp
  client/src/game/gravity.cpp
  client/src/game/aboard.cpp
  client/src/game/edit.cpp
  client/src/game/airborne.cpp
  client/src/game/surfing.cpp
  client/src/game/carriage.cpp
  client/src/game/mounted.cpp
  client/src/game/parachute.cpp
  client/src/game/gametime.cpp
  client/src/game/route.cpp
  client/src/game/mapmark.cpp
  client/src/game/modeltable.cpp
  client/src/game/shapes.cpp
  client/src/game/walkstyle.cpp
  client/src/game/world.cpp
  client/src/game/heads.cpp
  client/src/game/links.cpp
  client/src/game/contact.cpp
  client/src/game/farsounds.cpp
  client/src/game/cameratarget.cpp
  client/src/game/worldcopies.cpp
  client/src/game/worldmap.cpp
  client/src/game/roomlight.cpp
  client/src/game/roomsky.cpp
  client/src/game/outside.cpp
  client/src/game/gamefiles.cpp
  client/src/ui/assets.cpp
  client/src/ui/chat.cpp
  client/src/ui/chatwords.cpp
  client/src/ui/classselect.cpp
  client/src/ui/servermenu.cpp
  client/src/ui/kills.cpp
  client/src/ui/dialog.cpp
  client/src/ui/dx12bridge.cpp
  client/src/ui/editor.cpp
  client/src/ui/bc.cpp
  client/src/ui/enlarge.cpp
  client/src/ui/keyboard.cpp
  client/src/ui/labels.cpp
  client/src/ui/txd.cpp
  client/src/ui/rwmodel.cpp
  client/src/ui/previews.cpp
  client/src/ui/letters.cpp
  client/src/ui/safont.cpp
  client/src/ui/sprites.cpp
  client/src/ui/classic.cpp
  client/src/ui/utexture.cpp
  client/src/ui/upackage.cpp
  client/src/ui/umodel.cpp
  client/src/ui/textdraws.cpp
  client/src/ui/textfield.cpp
  client/src/ui/text.cpp
  client/src/ui/theme.cpp
  client/src/ui/loading.cpp
  client/src/ui/curtain.cpp
  client/src/ui/pointer.cpp
  client/src/ui/overlay.cpp
  client/src/ui/dx12bridge.cpp
  client/src/ui/menu.cpp
  client/src/ui/netstats.cpp
  client/src/ui/nowplaying.cpp
  client/src/ui/platetext.cpp
  client/src/ui/palette.cpp
  client/src/ui/router.cpp
  client/src/ui/scoreboard.cpp
  client/src/ui/screenshot.cpp
  "${CMAKE_BINARY_DIR}/languages.rc"
  client/res/samp_de.rc)
set_target_properties(samp_client PROPERTIES OUTPUT_NAME version)
target_include_directories(samp_client PRIVATE client/src)
target_include_directories(samp_client SYSTEM PRIVATE third_party/stb)
# The .rc file embeds these; CMake does not scan it for them.
set_source_files_properties(client/res/samp_de.rc PROPERTIES OBJECT_DEPENDS
  "${CMAKE_SOURCE_DIR}/client/res/nullcode.png;${CMAKE_SOURCE_DIR}/client/res/nvidia.png;${CMAKE_SOURCE_DIR}/client/res/unreal.png;${CMAKE_SOURCE_DIR}/client/res/openmp.png;${CMAKE_SOURCE_DIR}/client/res/plate.png;${CMAKE_SOURCE_DIR}/LICENSE;${CMAKE_SOURCE_DIR}/THIRD_PARTY_NOTICES.md;${CMAKE_SOURCE_DIR}/client/res/world_main.bin")
target_compile_definitions(samp_client PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX UNICODE _UNICODE)
target_compile_options(samp_client PRIVATE $<$<COMPILE_LANGUAGE:CXX>:/W4 /permissive- /utf-8 /EHsc>)
target_link_libraries(samp_client PRIVATE minhook imgui samp_net samp_sound user32 ole32 shell32 windowscodecs bcrypt)
# RelWithDebInfo links for the debugger unless told otherwise: padded, every call through a table, all unused code kept.
target_link_options(samp_client PRIVATE /INCREMENTAL:NO /OPT:REF /OPT:ICF)

# The test and debug programs live in tools/, which only the development copy has.
if(EXISTS "${CMAKE_SOURCE_DIR}/tools/targets.cmake")
  include(tools/targets.cmake)
endif()
