#pragma once

#include <cstdint>

// Addresses in SanAndreas.exe 1.113.49697469 (GTA SA Definitive Edition, UE 4.26),
// as RVAs from the module base. Found with tools/re/sa.py; see PLAN.md.
namespace sampde::off {

// PE header of the supported build: anything else disables the game features.
constexpr uint32_t kExeTimeDateStamp = 0x673450de;
constexpr uint32_t kExeSizeOfImage = 0x5ca4400;

// Globals
constexpr uintptr_t kGameInstance = 0x5725750;  // UGameterface* (the UGameInstance)
constexpr uintptr_t kArchives = 0x1d0;           // its TArray of IMGFile*: vgd-overrides, gta3, gta3_int, ...
constexpr uintptr_t kArchiveFiles = 0x30;        // TArray of an IMGFile: FString name, TArray<uint8>, 0x20 bytes each
// CColStore's loading of a file of shapes, bool(const uint8_t* data, int size, uint8_t slot): the second reads which
// models it holds, before the slot is known. Both take a shape from vgd-overrides instead when it has one of that name
// with any bytes.
constexpr uintptr_t kFnLoadShapes = 0x113f6f0;
constexpr char kSigLoadShapes[] = "4C 8B DC 55 41 54 41 55 41 56 41 57 49 8D 6B B8 48 81 EC 20 01 00 00";
constexpr uintptr_t kFnLoadShapesFirst = 0x1137a20;
constexpr char kSigLoadShapesFirst[] = "4C 8B DC 55 41 54 41 56 41 57 49 8D AB 28 FF FF FF 48 81 EC B8 01 00 00";
constexpr uintptr_t kScriptSpace = 0x51beae0;   // CTheScripts::ScriptSpace: mainV1.scm image, $N at N*4
constexpr uintptr_t kScmMainCode = 0xF1A8;      // offset of the MAIN code inside mainV1.scm

// "gta.StopAutoPause" (bool console variable): true = no pause menu when the window loses
// focus. Checked by the focus loss handler 0x1297d20 through IConsoleVariable::GetBool.
constexpr uintptr_t kCvarStopAutoPause = 0x537b2a0;  // IConsoleVariable*
constexpr uintptr_t kCvarBoolVtable = 0x445b1c0;     // vtable of the bool console variable class
constexpr uintptr_t kCvarBoolValue = 0x48;           // bool[2]: game thread, render thread

// The live game instance is a subclass of UGameterface with this vtable (base: 0x41f9078).
// It overrides e.g. 0x538 (latest save slot), 0x568 (LoadDataInSlot), 0x4f0 (calls the base).
constexpr uintptr_t kGameterfaceVtable = 0x431aea8;

// UGameterface fields
constexpr uintptr_t kGtMainUi = 0x348;          // root frontend widget
constexpr uintptr_t kGtIntroWidget = 0x7b0;     // intro movie widget while it plays
constexpr uintptr_t kGtAutoStartGame = 0x7f1;   // bool: start the game once the legal screens are done.
                                                // Set by a platform "launch into game" delegate (0xb2a490);
                                                // Tick (0xaf82c0) consumes it and calls StartNewGameFromMenu.

// UGameterface virtual slots (byte offsets into the vtable)
constexpr uintptr_t kVtGetWorld = 0x158;
constexpr uintptr_t kVtStartNewGameFromMenu = 0x4f0;

// Functions, with the bytes expected at their start
constexpr uintptr_t kFnStartIntroMovie = 0xb04280;   // void(UGameterface*)
constexpr char kSigStartIntroMovie[] = "40 53 48 83 EC 40 48 83 B9 98 07 00";
constexpr uintptr_t kFnStopIntroMovie = 0xb044f0;    // void(UGameterface*)
constexpr char kSigStopIntroMovie[] = "40 53 48 83 EC 40 48 8B D9 48 8B 89";
constexpr uintptr_t kFnStartNewGameFromMenu = 0xafebb0;  // void(UGameterface*), vtable 0x4f0
constexpr char kSigStartNewGameFromMenu[] = "40 55 53 41 57 48 8B EC 48 83 EC 60";
constexpr uintptr_t kFnUiLoadSlot = 0xaff010;        // void(UGameterface*, bool, int slot), vtable 0x580
constexpr char kSigUiLoadSlot[] = "48 89 5C 24 10 48 89 74 24 18 57 48";
constexpr uintptr_t kFnLaunchGame = 0xbc5af0;        // void(UObject* ctx, const FString& game)
constexpr char kSigLaunchGame[] = "48 83 EC 28 48 89 5C 24 30 4C 8B C1";
// bool(UGameterface*, bool quiet): whether keys and clicks may go to the game, false until the Social Club has signed the
// player in. Without `quiet` a system's window says so and the game stands still until it is closed.
constexpr uintptr_t kFnMayInput = 0xb039d0;
constexpr char kSigMayInput[] = "40 53 48 83 EC 50 48 83 3D ?? ?? ?? ?? 00 0F B6 DA 0F 84 ?? ?? ?? ?? 80 79 31 00 0F 84";
constexpr uintptr_t kFnLoadDataInSlot = 0x1299170;   // bool(UGameterface*, int slot), subclass vtable 0x568;
                                                     // slot -1 = last used slot
constexpr char kSigLoadDataInSlot[] = "48 89 5C 24 08 48 89 6C 24 10 48 89";
constexpr uintptr_t kFnTextGet = 0x1378fd0;          // const wchar_t* CText::Get(CText*, const char* key);
                                                     // the GXT lookup behind HUD, script text and UI
constexpr char kSigTextGet[] = "40 57 48 83 EC 70 48 8B 05 0B C1 CA";
constexpr uintptr_t kFnRunningScriptProcess = 0x10b66a0;  // CRunningScript::Process(this)
constexpr char kSigRunningScriptProcess[] = "48 89 5C 24 08 48 89 74 24 10 48 89";

// CRunningScript (x64 layout)
constexpr uintptr_t kScriptName = 0x10;       // char[8]
constexpr uintptr_t kScriptBaseIp = 0x18;     // uint8_t*
constexpr uintptr_t kScriptIp = 0x20;         // uint8_t*
constexpr uintptr_t kScriptLocals = 0x6c;     // int32[]
constexpr uintptr_t kScriptCondResult = 0x115;  // bool: what the last condition command said
constexpr uintptr_t kScriptBrain = 0x119;     // int8, -1 = not an object/ped brain script
constexpr uintptr_t kScriptNotFlag = 0x122;   // bool: bit 15 of the opcode
constexpr uintptr_t kScriptWastedCheck = 0x123;  // bool

// Script commands. A handler is bool(CRunningScript*, uint16 opcode) and reads its parameters at kScriptIp.
constexpr uintptr_t kOpcodeTable = 0x4307d00;    // handlers by opcode / 100, below kOpcodeHighFirst
constexpr uintptr_t kFnOpcodesHigh = 0x10d3560;  // handler of kOpcodeHighFirst and up
constexpr uint16_t kOpcodeHighFirst = 0xa8c;
constexpr uintptr_t kScriptParams = 0x5212f90;   // int32[]: the collected parameters

// Models
constexpr uintptr_t kModelInfos = 0x5242fe0;     // CBaseModelInfo*[20000]
constexpr uintptr_t kVtModelInfoType = 0x20;     // uint8 CBaseModelInfo::GetModelType()
constexpr uintptr_t kVtModelCollision = 0x28;    // CColModel* CBaseModelInfo::GetColModel()
constexpr uintptr_t kPlainModelVtable = 0x43173a8;  // CAtomicModelInfo: things without moving parts
constexpr uintptr_t kPlainModelSize = 0x60;
constexpr uintptr_t kModelAlpha = 0x24;          // uint8
constexpr uintptr_t kModelEntry = 0x58;          // what this game's own table (GTASA_ModelData) says of it:
constexpr uintptr_t kEntryModel = 0x10;          //   int32, its number
constexpr uintptr_t kEntryMesh = 0x18;           //   TSoftObjectPtr, its mesh
constexpr uintptr_t kEntryClass = 0x40;          //   TSoftClassPtr, the class of actor that shows it; none: by its mesh
constexpr uintptr_t kAssetPath = 0x10;           //   in both: the FName of its path, 0 = none; at +0 a weak pointer
constexpr uintptr_t kModelEffects = 0x25;        // uint8: how many lights and the like it has
constexpr uintptr_t kModelEffectsFirst = 0x26;   // int16: the first of them
constexpr uintptr_t kModelObjectInfo = 0x28;     // int16: its line of object.dat, -1: none, heavy and does not move
constexpr uintptr_t kModelFlags = 0x2a;          // uint16
constexpr uint16_t kModelCulled = 0x40;          // only seen from its front; 0x80: the collision goes with the model
constexpr uintptr_t kModelCollision = 0x30;      // CColModel*
constexpr uintptr_t kModelDistance = 0x38;       // float: metres it is drawn from
// CColModel: box from +0 (min, max), sphere, slot, flags, then the shapes, null while they are not loaded. This game
// unpacks them: numbers are floats and int32s, no longer SA's shorts.
constexpr uintptr_t kCollisionData = 0x30;       // CCollisionData*
constexpr uintptr_t kShapesBoxes = 0x2;          // uint16
constexpr uintptr_t kShapesTriangles = 0x4;      // uint16
constexpr uintptr_t kShapesBox = 0x10;           // float min[3], max[3], surface
constexpr uintptr_t kShapesBoxSize = 0x1c;
constexpr uintptr_t kShapesVertex = 0x20;        // float[3]
constexpr uintptr_t kShapesTriangle = 0x28;      // int32 corners[3], surface
constexpr uintptr_t kShapesTriangleSize = 0x10;
constexpr uintptr_t kModelPicture = 0x40;        // not null once the model is loaded
constexpr uintptr_t kModelEffectsList = 0x48;    // TArray: those that came with its assets
constexpr uintptr_t kModelAssets = 0x58;         // what knows its Unreal assets
// CColModel* out: what the game makes of an entry of a collision file, "COL3". `data` follows the entry's name and
// number, `size` is the rest of it; it writes into the data; without a name it looks for no replacement.
constexpr uintptr_t kFnReadCollision = 0x1140350;  // void(uint8_t* data, int32 size, CColModel* out, const char* name)
constexpr char kSigReadCollision[] = "4C 8B DC 4D 89 4B 20 55 53 57 41 54 41 57 49 8D 6B A1 48 81 EC B0 00 00 00";
constexpr uintptr_t kCollisionSlots = 0x572b208;  // CPool*: CColStore; objects count themselves in their slot
// CStreamingInfo by model and more: { void* assets, int16 next, int16 previous, uint8 flags, uint8 state }
constexpr uintptr_t kStreamingInfos = 0x5297f90;
constexpr uintptr_t kStreamingInfoSize = 0x10;
constexpr uintptr_t kStreamingLinks = 0x8;
constexpr uintptr_t kStreamingFlags = 0xc;
constexpr uint8_t kStreamingGameNeeds = 0x2;     // stays when nothing uses it
constexpr uint8_t kStreamingKeep = 0x8;          // is not given up while it is being loaded
constexpr uintptr_t kStreamingState = 0xd;
constexpr uint8_t kStreamingLoaded = 1;
// Asked for a plain model that a part of its map will bring (the caller says so), the game only sets that state: its
// mesh is there as long as such a part is. A later request finds the model loaded and does nothing. See realload.h.
constexpr uintptr_t kFnRequestModel = 0x1288560;  // void CStreaming::RequestModel(int32 model, int32 flags, bool with_the_map)
constexpr char kSigRequestModel[] = "40 55 53 56 41 54 41 55 41 57 48 8D AC 24 68 F8 FF FF 48 81 EC 98 08 00 00 48 8B 05";
constexpr uintptr_t kFnRemoveModel = 0x1289000;   // void CStreaming::RemoveModel(int32 model)
constexpr char kSigRemoveModel[] = "40 55 57 41 55 41 57 48 83 EC 58 48 63 F9 48 8D 2D ?? ?? ?? ?? 4C 8B FF 49 C1 E7 04";

// Players and peds
constexpr uintptr_t kPlayers = 0x53eb720;        // CWorld::Players[2] (CPlayerInfo)
constexpr uintptr_t kPlayerInfoSize = 0x1c0;
constexpr uintptr_t kPlayerInfoPed = 0x0;        // CPlayerPed*
constexpr uintptr_t kPlayerInfoData = 0x8;       // CPlayerPedData, ped+kPedPlayerData points at it
constexpr uintptr_t kPlayerDataSize = 0xe0;
constexpr uintptr_t kPlayerInfoState = 0x110;    // uint8: 0 = playing, 1 / 2 = wasted / busted
constexpr uintptr_t kPaysForDeath = 0x5030d96;   // uint8: being wasted costs the player money and its weapons
constexpr uintptr_t kPlayerDataSprint = 0x24;    // float: sprint energy
constexpr uintptr_t kPlayerDataEffort = 0x28;    // float: how hard the sprint key is worked, see legs.h
constexpr uintptr_t kPlayerDataNoSprint = 0xa0;  // bool
constexpr uintptr_t kPlayerDataFired = 0x38;     // float: how long it has been firing; its bullets scatter the more
constexpr uintptr_t kPlayerDataFlags = 0x48;     // uint32
constexpr uint32_t kPlayerAimsFreely = 0x8;      //   by the camera, at nobody in particular
constexpr uintptr_t kPlayerDataLookPitch = 0x68; // float: how far up it aims, radians
constexpr uintptr_t kPlayerInfoDrunk = 0x60;     // uint8: drunkenness, script command 052C
constexpr uintptr_t kPlayerInfoMoney = 0xe8;     // int32, script command 0109
constexpr uintptr_t kPlayerInfoMaxHealth = 0x183;  // uint8, every frame from the statistic
constexpr uintptr_t kStatMaxHealth = 0x522c7a0;    // float: statistic 24, up to 1000
constexpr uintptr_t kFnDrawBars = 0x11e8460;       // void(widget, CPlayerPed*, CPlayerInfo*): health, armour and breath
constexpr char kSigDrawBars[] = "48 89 6C 24 18 56 57 41 56 48 83 EC 30 4C 8B F1 49 8B E8 48 81 C1 5C 01 00 00 48 8B F2";
constexpr uintptr_t kPedPool = 0x572b5a0;        // CPool*: { objects, uint8 flags[], int32 size }
constexpr uintptr_t kPedSize = 0xb10;
constexpr uintptr_t kPads = 0x53e8810;           // CPad[2]
constexpr uintptr_t kPadSize = 0x188;
constexpr uintptr_t kPadDisabled = 0x30;         // uint16: controls are off while not 0
constexpr uintptr_t kPadNoCrouch = 0x15e;        // bool
constexpr uintptr_t kPadNoStats = 0x163;         // bool: the box with the statistics of the player
constexpr uintptr_t kPadsWait = 0x5725738;       // int32: frames for which some keys do not count, the crouch too

// CPed
constexpr uintptr_t kEntityMatrix = 0x18;        // CMatrix*: right +0, forward +0x10, up +0x20, position +0x30
constexpr uintptr_t kEntityPosition = 0x8;       // vec3, used while there is no matrix
constexpr uintptr_t kEntityHeading = 0x14;       // float, the same
constexpr uintptr_t kEntityModel = 0x3a;         // int16
constexpr uintptr_t kEntityArea = 0x57;          // uint8: interior id
constexpr uintptr_t kPhysicalSpeed = 0x7c;       // vec3, game units per 1/50 s
constexpr uintptr_t kPhysicalFlags = 0x78;       // uint32
constexpr uint32_t kPhysicalUnderWater = 0x100;  // the script's "is the car sunk" (02BF, 0x10da4ef)
constexpr uint32_t kPhysicalStaysPut = 0x2000;   // bDontApplySpeed, script command 04D7: nothing moves it
constexpr uintptr_t kPedPlayerData = 0x5f0;      // CPlayerPedData*
constexpr uintptr_t kPedType = 0x7e0;            // int32: 0 and 1 are players, the game looks them up in Players
constexpr uint32_t kPedTypeCivilian = 4;
constexpr uintptr_t kPedState = 0x5fc;           // int32, kPedDying...
constexpr int32_t kPedDying = 54, kPedDead = 55;
constexpr uintptr_t kPedMoveState = 0x600;       // int32: 1 stands, 4 walks, 6 runs, 7 sprints
constexpr uintptr_t kPedAttachedTo = 0x160;      // CEntity*
constexpr uintptr_t kPedFlags = 0x634;           // uint32, kPedStanding...
constexpr uint32_t kPedStanding = 0x1;
constexpr uint32_t kPedInVehicle = 0x100;
constexpr uint32_t kPedDucking = 0x4000000;
constexpr uintptr_t kPedHealth = 0x76c;          // float
constexpr uintptr_t kPedMaxHealth = 0x770;       // float
constexpr uintptr_t kPedArmour = 0x774;          // float
constexpr uintptr_t kPedHeading = 0x784;         // float, radians
constexpr uintptr_t kPedHeadingTarget = 0x788;   // float, radians
constexpr uintptr_t kPedVehicle = 0x7c8;         // CVehicle*, valid with kPedInVehicle
constexpr uintptr_t kPedWeaponActors[] = {0x700, 0x708, 0x710};  // AActor*: what it has in its hands
constexpr uintptr_t kPedWeapons = 0x7f0;         // CWeapon[13], the type is the first field
constexpr uintptr_t kWeaponSize = 0x28;
constexpr uintptr_t kWeaponAmmo = 0xc;           // int32: all of it, the clip included (script command 041A)
constexpr int kWeaponSlots = 13;
constexpr uintptr_t kPedLastDamageWeapon = 0xa6c;  // int8, script command 031D
constexpr uintptr_t kPedLastDamageBy = 0xa70;      // CEntity*, script command 051A
constexpr uintptr_t kPedWeaponSlot = 0xa10;      // int8
constexpr uintptr_t kPedAimsAt = 0xad0;          // CPed*: under the crosshair of the player's gun
constexpr uintptr_t kPedIntelligence = 0x5e8;    // CPedIntelligence*
constexpr uintptr_t kIntelligenceTasks = 0x8;    // CTaskManager inside it: first the tasks a ped can have at a time,
constexpr int kPrimaryTasks = 5;                 //   the first of them that is there runs, the last is the default one
constexpr int kScriptedTask = 3;                 //   and this one comes from script commands
constexpr int kAttackTask = 5;                   // then those that go along with them: first a shot, a blow, a reload
constexpr uintptr_t kVtDelete = 0x0;             // void CTask::~CTask(this, 1): its memory goes back to the pool
constexpr uintptr_t kVtSubTask = 0x10;           // CTask* CTask::GetSubTask(this)
constexpr uintptr_t kVtTaskType = 0x20;          // int CTask::GetTaskType(this)
constexpr uintptr_t kVtMakeAbortable = 0x30;     // bool CTask::MakeAbortable(this, CPed*, int how, const CEvent*)
constexpr int kAbortSoon = 1;                    //   how: with the end of its animation,
constexpr int kAbortNow = 2;                     //   or without

// Jumping and falling. A CTaskComplexJump gets ready, then it makes a CTaskComplexInAirAndLand, as an event does with who
// walks over an edge.
constexpr uintptr_t kFnNewTask = 0x12d2e20;      // void* CTask::operator new(size): out of a pool, zeroed; 0: it is full
constexpr char kSigNewTask[] = "48 89 5C 24 08 57 48 83 EC 20 4C 8B 05 ?? ?? ?? ?? 32 D2 48 8B F9 33 DB 45 8B 58 10 41 8B 40 14";
constexpr uintptr_t kFnSetTask = 0x104ab70;      // void CPedIntelligence::...(this, CTask*): what the ped does, kScriptedTask
constexpr char kSigSetTask[] = "48 89 5C 24 10 57 48 83 EC 20 48 8D 79 08 48 8B DA 48 85 D2 75 0D 48 8B 4F 18 48 85 C9 0F 85";
constexpr size_t kSmallTaskSize = 0x20;
constexpr uintptr_t kVtableJump = 0x43229d8;     // CTaskComplexJump, all its fields 0 (made at 0x1363788)
constexpr uintptr_t kJumpMade = 0x1363788;
constexpr char kSigJumpMade[] = "B9 20 00 00 00 E8 ?? ?? ?? ?? 48 85 C0 74 15 4C 89 68 08 4C 89 68 10 48 89 28 44 89 68 18 44 88 68 1C";
constexpr uintptr_t kVtableInAirAndLand = 0x4322568;
constexpr uintptr_t kFlightMade = 0x1353cca;
constexpr char kSigFlightMade[] = "B9 20 00 00 00 E8 ?? ?? ?? ?? 48 8B F8 48 85 C0 74 1D 48 89 58 08 48 8D 0D ?? ?? ?? ?? 48 89 58 10 48 89 08 66 C7 40 18 01 00";
constexpr uintptr_t kInAirByJump = 0x18;         //   uint8: it looks like a jump, not like a fall
constexpr int kTaskComplexJump = 211, kTaskSimpleJump = 210;
constexpr int kTaskComplexInAirAndLand = 240, kTaskSimpleInAir = 241, kTaskSimpleLand = 242, kTaskSimpleClimb = 254;
constexpr int kTaskSwim = 1304;

// Tasks of a ped that have to do with vehicles
constexpr uintptr_t kFnFindActiveTask = 0x1359de0;  // CTask* CTaskManager::FindActiveTaskByType(this, int type)
constexpr int kTaskEnterAsPassenger = 700;
constexpr int kTaskEnterAsDriver = 701;
constexpr int kTaskLeaveVehicle = 704;
constexpr int kTaskCarDrive = 709;               // CTaskSimpleCarDrive: sits in a vehicle, the driver and everybody else
constexpr uintptr_t kCarDriveFlags = 0x70;       //   uint8: 8 not in its place yet, 0x10 has got a passenger's pose
constexpr int kTaskDriveBy = 1022;               // CTaskSimpleGangDriveBy: a passenger leans out and shoots
constexpr int kTaskHandsUp = 413;
constexpr int kTaskJetpack = 1303;
constexpr uintptr_t kFnClimb = 0x1354020;        // bool CTaskSimpleClimb::ProcessPed(this, CPed*) -> it is over
constexpr char kSigClimb[] = "48 8B C4 48 89 58 18 55 56 57 41 56 41 57 48 8D 6C 24 90 48 81 EC 70 01 00 00 0F 29 70 C8 0F 29 78 B8";
constexpr uintptr_t kClimbedEntity = 0x30;       //   CEntity*, what has the ledge
constexpr uintptr_t kFnSpeedOfPoint = 0x115dc30;  // CVector* CPhysical::GetSpeed(this, CVector& out, const CVector& offset)
constexpr char kSigSpeedOfPoint[] = "48 83 EC 48 F6 41 78 40 0F 57 E4 0F 29 74 24 30 0F 57 F6 0F 29 7C 24 20";
constexpr int kTaskNamedAnimation = 401;         // CTaskSimpleRunNamedAnim, what the script commands 0605 and 0812 start:
constexpr uintptr_t kNamedAnimationName = 0x20;  //   char[24]
constexpr uintptr_t kNamedAnimationFile = 0x38;  //   char[16]
constexpr uintptr_t kNamedAnimationDelta = 0x48; //   float
constexpr uintptr_t kNamedAnimationTime = 0x58;  //   int32, ms
constexpr uintptr_t kNamedAnimationFlags = 0x74; //   uint32: 2 looped, 8 goes when it ends, 0x40 and 0x80 move the ped
constexpr uintptr_t kTaskVehicle = 0x18;         // CVehicle* in all three

// Weapons. The slot of a weapon and more is in its CWeaponInfo.
constexpr uintptr_t kWeaponInfos = 0x5685100;
constexpr uintptr_t kWeaponInfoSize = 0x70;
constexpr uintptr_t kWeaponInfoFires = 0;        // int32: how, 0: not at all, one hits with it
constexpr uintptr_t kWeaponInfoSlot = 0x14;      // int32, -1: none
constexpr uintptr_t kWeaponInfoFlags = 0x18;
constexpr uint32_t kWeaponIsHeavy = 0x200;
constexpr int kLastWeapon = 46;
constexpr uintptr_t kWeaponState = 0x4;          // int32 of a CWeapon: 0 ready, 1 fires, 2 reloads, 3 empty
constexpr uintptr_t kWeaponClip = 0x8;           // int32: what it can still fire without reloading
constexpr uintptr_t kFnGiveWeapon = 0x1222990;   // int CPed::GiveWeapon(ped, int weapon, int ammo): its slot
constexpr char kSigGiveWeapon[] = "40 56 41 54 41 55 41 56 41 57 48 83 EC 20 4C 63 E2";
constexpr uintptr_t kFnSetCurrentWeapon = 0x1222c60;  // void CPed::SetCurrentWeapon(ped, int slot)
constexpr char kSigSetCurrentWeapon[] = "48 89 5C 24 08 57 48 83 EC 20 48 63 FA 48 8B D9 83 FF FF";
constexpr uintptr_t kFnRemoveWeaponModel = 0x1222440;  // void CPed::RemoveWeaponModel(ped, CWeapon*): out of its hand
constexpr char kSigRemoveWeaponModel[] = "48 89 5C 24 08 57 48 83 EC 20 44 8B 1A 48 8B D9 41 8B D3 E8";
constexpr uintptr_t kFnAddWeaponModel = 0x1222010;  // void CPed::AddWeaponModel(ped, int model, bool left): into its hand
constexpr char kSigAddWeaponModel[] = "4C 8B DC 55 56 41 54 41 57 49 8D AB 28 FF FF FF 48 81 EC B8 01 00 00";
// CWeapon's ways to fire: bool(weapon, CEntity* by, ...)
constexpr uintptr_t kFnFireInstantHit = 0x13eeb10;
constexpr char kSigFireInstantHit[] = "4C 8B DC 55 41 56 49 8D AB A8 FD FF FF 48 81 EC 48 03 00 00";
constexpr uintptr_t kFnFireSniper = 0x13f38d0;
constexpr char kSigFireSniper[] = "40 55 56 41 54 41 56 41 57 48 8D 6C 24 90 48 81 EC 70 01 00 00";
constexpr uintptr_t kFnTakePhotograph = 0x13f4000;
constexpr char kSigTakePhotograph[] = "40 55 53 41 54 48 8D AC 24 10 FF FF FF 48 81 EC F0 01 00 00";
constexpr uintptr_t kPhotoTaken = 0x572c0d8;   // uint8: the display is not drawn for the picture
constexpr uintptr_t kPhotoOver = 0x572be1c;    // uint8: it is drawn again from the next frame on
constexpr uintptr_t kPhotoFrames = 0x572c0d4;  // int32: the same after so many turns of a player
// bool CWeapon::ProcessLineOfSight(CVector& start, CVector& end, CColPoint& hit, CEntity*& what, ...): ten more, of which
// its callers give only the last. A shot of FireInstantHit begins with one such line, whatever it aims by; what comes
// after it in the same shot are the lines of what went through.
constexpr uintptr_t kFnWeaponLine = 0x13f89a0;
constexpr char kSigWeaponLine[] = "48 8B C4 48 89 58 08 48 89 70 10 48 89 78 18 4C 89 60 20 55 41 56 41 57 48 8D 68 E1";
// CBulletInfo, the bullets that take their time: those of the sniper rifle. Update moves them, once a frame.
constexpr uintptr_t kFnUpdateBullets = 0x13e80e0;
constexpr char kSigUpdateBullets[] =
    "48 8B C4 48 89 58 08 48 89 70 10 48 89 78 18 55 41 54 41 55 41 56 41 57 48 8D A8 A8 FE FF FF";
constexpr uintptr_t kBullets = 0x56826a0;
constexpr int kBulletCount = 8;
constexpr uintptr_t kBulletSize = 0x38;
constexpr uintptr_t kBulletBy = 0x8;             // CEntity*
constexpr uintptr_t kBulletFlies = 0x14;         // uint8
constexpr uintptr_t kBulletPlace = 0x18;         // vec3
constexpr uintptr_t kBulletSpeed = 0x24;         // vec3; half of it is its way in 1/50 s
constexpr float kBulletWorld = 3000.0f;          // beyond this in x or y it is gone
// What a line of sight meets apart from what it is asked for, until the next one: uint8 each.
constexpr uintptr_t kLineDeadPeds = 0x522bcf7;
constexpr uintptr_t kLineBikers = 0x523a39b;
constexpr uintptr_t kLineTyres = 0x523a39a;
constexpr uintptr_t kWeaponInfoMuzzle = 0x24;    // vec3, from the hand that holds it
constexpr uintptr_t kWeaponInfoLoopStart = 0x40; // float, seconds: the part of its animation that goes on while it fires,
constexpr uintptr_t kWeaponInfoLoopEnd = 0x44;   // one shot each time
// CVector* CPed::GetBonePosition(ped, CVector& out, const CVector* offset, int bone): 0 0 0 without a body
constexpr uintptr_t kFnBonePosition = 0x1226590;
constexpr char kSigBonePosition[] = "48 89 5C 24 18 55 56 57 48 81 EC D0 00 00 00";
constexpr int kBoneRightHand = 24;
// void CAEWeaponAudioEntity::WeaponFire(this, int weapon, CEntity* by, int event): the sound of one shot
constexpr uintptr_t kFnGunSound = 0x102ed20;
constexpr char kSigGunSound[] = "4D 85 C0 0F 84 1E 0A 00 00 4C 8B DC 53 56 57 48 81 EC 00 01 00 00";
constexpr uintptr_t kPedGunSounds = 0x4f8;       // the CAEWeaponAudioEntity of a ped
constexpr uintptr_t kGunSoundsReady = 0xe0;      // uint8
constexpr int kEventGunFires = 0x91;
constexpr uintptr_t kFnGunSetPedPosition = 0x12e5b20;  // bool CTaskSimpleUseGun::SetPedPosition(task, ped): it fires
constexpr char kSigGunSetPedPosition[] = "48 89 5C 24 08 57 48 83 EC 20 48 0F BE 82 10 0A 00 00 48 8B FA";
constexpr uintptr_t kWeaponSkills = 0x522c854;   // float[11]: the stats 69..79, one set for every player ped
constexpr int kWeaponSkillCount = 11;

// Animations. An actor's clump data has the animations it plays and its bones.
constexpr uintptr_t kActorClump = 0x300;
constexpr uintptr_t kClumpNodes = 0x10;          // int32
constexpr uintptr_t kClumpFrames = 0x20;         // one for each bone:
constexpr uintptr_t kClumpFrameSize = 0x20;
constexpr uintptr_t kClumpFramePose = 0x18;      //   float*: the turn against its parent (x, y, z, w), then the place
constexpr uintptr_t kFnAddAnimation = 0xff1190;  // association*(actor, int group, int id)
constexpr char kSigAddAnimation[] = "48 89 5C 24 08 57 48 83 EC 20 8B C2 48 8B D9 8B C8 41 8B D0 E8";
constexpr uintptr_t kFnBlendAnimation = 0xff20b0;  // association*(actor, int group, int id, float blend)
constexpr char kSigBlendAnimation[] = "48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18 57 41 56 41 57 48 83 EC 40 45 8B D0";
// An animation it plays (CAnimBlendAssociation) hangs in the list the clump data begins with by a pair of pointers:
constexpr uintptr_t kAnimationLink = 0x8;
constexpr uintptr_t kAnimationGroup = 0x1a;      // int16
constexpr uintptr_t kAnimationBlend = 0x30;      // float, 0..1
constexpr uintptr_t kAnimationBlendDelta = 0x34;  // float per second
constexpr uintptr_t kAnimationSpeed = 0x3c;      // float
constexpr uintptr_t kAnimationId = 0x44;         // int16
constexpr uintptr_t kAnimationFlags = 0x46;      // uint16: 4 goes when it has faded out, 0x10 lies over the others
constexpr uintptr_t kAnimationCallsWhen = 0x48;  // int32: 0 never, 1 at its end, 2 when it goes
constexpr uintptr_t kAnimationCalls = 0x50;      // void(association, void* argument), the argument behind it
constexpr int kAnimationOfNoGroup = -1;          // group and number of one that a script ordered by its name
constexpr uintptr_t kAnimationGroups = 0x572a450;  // CAnimBlendAssocGroup*
constexpr uintptr_t kAnimationGroupSize = 0x20;
constexpr uintptr_t kGroupAnimations = 0x8;      // its CAnimBlendStaticAssociations
constexpr uintptr_t kGroupCount = 0x10;          // int32
constexpr uintptr_t kGroupFirst = 0x14;          // int32: the number of the first
constexpr uintptr_t kGroupAnimationSize = 0x20;
constexpr uintptr_t kGroupAnimationHierarchy = 0x18;  // it begins with the key of its name

// Every entity
constexpr uintptr_t kEntityFlags = 0x30;         // uint32
constexpr uint32_t kEntityUsesCollision = 0x1;
constexpr uint32_t kEntityAsleep = 0x4;          // static: out of the list of moving things
constexpr uint32_t kEntityWaitsForGround = 0x40000;  // frozen until the collision around it is loaded
constexpr uintptr_t kEntityStatus = 0x6a;        // uint8: entity type in the low 3 bits, the status above them
constexpr uint8_t kEntityIsPed = 3;
// CPed::SpecialEntityPreCollisionStuff(other, bool shift, bool& no collision, bool& ignored, bool& fixed, bool& stuck),
// slot 0x78 of every ped class; asked by the two loops that move things and push them out of each other (0x1167aa0,
// 0x11698e0), which leave a pair alone that has "no collision".
constexpr uintptr_t kFnPedPreCollision = 0x1224b40;
constexpr char kSigPedPreCollision[] = "40 53 48 83 EC 20 44 0F B6 52 6A 45 0F B6 D8 41 80 E2 07 48 8B D9 41 80 FA 02 75";
constexpr uintptr_t kFnVehiclePreCollision = 0x13c74d0;  // CVehicle's, of all eleven classes
constexpr char kSigVehiclePreCollision[] = "48 89 5C 24 10 48 89 74 24 18 48 89 7C 24 20 55 48 8D 6C 24 C1 48 81 EC B0 00 00 00 44 0F B6 52 6A";
// CGameLogic::IsPlayerAllowedToGoInThisDirection: bool(CPed*, const CVector* direction, float). The two-player game
// keeps its players within 20 m of each other: with two in CWorld::Players it says no to walking away.
constexpr uintptr_t kFnMayWalkAway = 0x108bfa0;
constexpr char kSigMayWalkAway[] = "48 89 5C 24 10 4C 8B 0D ?? ?? ?? ?? 0F 28 E2 4C 8B C2 4C 8B D9 4D 85 C9";
constexpr int kEntityIsVehicle = 2;
constexpr int kEntityIsObject = 4;
// bool CEventInAir::AffectsPed(event, CPed*): whether a ped with nothing under it starts to fall.
constexpr uintptr_t kFnInAirAffects = 0x11a16b0;
constexpr char kSigInAirAffects[] = "48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 20 48 8B 8A E8 05 00 00";
constexpr uintptr_t kFnCivilianControl = 0x1218050;  // CCivilianPed::ProcessControl(this), slot 0x50 of its class 0x4318808
constexpr char kSigCivilianControl[] = "40 53 48 83 EC 20 80 B9 F8 05 00 00 03 48 8B D9 74 3C E8";
// void CPed::UpdatePosition(this): turns the speed of its animation into the speed of the ped. On an object or a car the
// place below lets it change by 0.01 a tick only (r9: what the ped stands on).
constexpr uintptr_t kFnPedUpdatePosition = 0x121ceb0;
constexpr uintptr_t kPedOnSomething = 0x121d20d;
constexpr char kSigPedOnSomething[] = "49 39 B9 60 01 00 00 0F 85 3D 02 00 00 41 8B 41 78 A8 04 74 08 A8 08 0F 84";
constexpr uintptr_t kPedAnimationSpeed = 0x77c;  // 2 floats: what the animation wants, along the ground
constexpr uintptr_t kPedStandsOn = 0x798;        // CEntity*: an object or a vehicle under its feet, or none
// CPedDamageResponseCalculator::ComputeDamageResponse(this, CPed*, CPedDamageResponse&, bool speak): works out what a
// hit does and takes it off the ped's armour and health.
constexpr uintptr_t kFnDamageResponse = 0x119ae90;
constexpr char kSigDamageResponse[] = "48 8B C4 48 89 58 18 48 89 70 20 55 57 41 56 48 8D 68 A1 48 81 EC A0 00 00 00 41 80 78 0A 00";
constexpr uintptr_t kDamageBy = 0x0;         // the calculator: CEntity*, a ped or a vehicle, or none
constexpr uintptr_t kDamageAmount = 0x8;     // float
constexpr uintptr_t kDamagePart = 0xc;       // int32, ePedPieceTypes 3..9 = BODY_PART_*
constexpr uintptr_t kDamageWeapon = 0x10;    // int32, eWeaponType
constexpr uintptr_t kDamageWorkedOut = 0xa;  // the response: bool, nothing is done any more
// void CPed::AddGogglesModel(this, int32 model, bool& effect): goggles on its head; `effect` colours the picture.
constexpr uintptr_t kFnPutOnGoggles = 0x12225a0;
constexpr char kSigPutOnGoggles[] = "40 53 57 41 56 48 83 EC 40 48 63 DA 4D 8B F0 48 8B F9 83 FB FF 0F 84 81 01 00 00 48 8B 87 20";
// void CVehicle::InflictDamage(this, CEntity* by, int32 weapon, float amount, CVector place)
constexpr uintptr_t kFnVehicleHurt = 0x13c96b0;
constexpr char kSigVehicleHurt[] = "F3 0F 11 5C 24 20 55 53 57 41 57 48 8D 6C 24 C9 48 81 EC B8 00 00 00 4D 63 F8";
constexpr uintptr_t kVtTeleport = 0x70;          // void(this, const CVector*, bool reset rotation), stops it too
constexpr uintptr_t kFnAddToMovingList = 0x115d580;  // void CPhysical::AddToMovingList(this)
constexpr uintptr_t kFnUpdateActor = 0x112faa0;  // void(CEntity*): hands the matrix to the UE actor
// void CWorld::Process(): everything that moves, once a frame, at its end also what hangs on something.
constexpr uintptr_t kFnWorldProcess = 0x118eb30;
constexpr char kSigWorldProcess[] = "48 8B C4 48 89 58 20 55 56 57 41 54 41 55 41 56 41 57 48 8D 68 B8 48 81 EC 10 01 00 00 0F 29 70 B8";
constexpr uintptr_t kFnHasCollision = 0x104d7e0;  // bool CColStore::HasCollisionLoaded(const CVector&, int area)
constexpr uintptr_t kFnHasIpls = 0x1038e70;      // bool CIplStore::HaveIplsLoaded(const CVector&, int area)

// CVehicle
constexpr uintptr_t kVehiclePool = 0x572b598;    // CPool*
constexpr uintptr_t kVehicleSize = 0xdb8;
constexpr uintptr_t kPhysicalTurnSpeed = 0x88;   // vec3
constexpr uintptr_t kVehicleSiren = 0x675;       // uint8, bit 7 = on
constexpr uintptr_t kVehicleHandling = 0x5b0;    // tHandlingData*
constexpr uintptr_t kHandlingAnimations = 0xde;  //   uint8: those its people get in, sit and lean out with
constexpr uintptr_t kVehicleDriver = 0x6a8;      // CPed*
constexpr uintptr_t kVehiclePassengers = 0x6b0;  // CPed*[8]
constexpr int kVehiclePassengerCount = 8;
constexpr uintptr_t kVehicleMaxPassengers = 0x6f4;  // uint8
constexpr uintptr_t kVehicleEngine = 0x670;      // uint8, bit 4 = running
constexpr uintptr_t kVehicleHealth = 0x79c;      // float
constexpr uintptr_t kVehicleTowedBy = 0x7a0;     // CVehicle* that pulls it
constexpr uintptr_t kVehicleTrailer = 0x7a8;     // CVehicle* it pulls
constexpr uintptr_t kVehicleDoorLock = 0x7ec;    // int32: 1 = open, 2 = locked
constexpr uintptr_t kVehicleHorn = 0x80c;        // int32: sounds while it is not 0
constexpr uintptr_t kVehicleKind = 0x894;        // int32, car::Kind
constexpr uintptr_t kVehicleType = 0x890;        // int32: which class drives it, the same numbers
constexpr int32_t kTypeAutomobile = 0, kTypeBike = 9;
constexpr int32_t kKindQuad = 2, kKindHeli = 3, kKindPlane = 4, kKindBoat = 5;
constexpr uintptr_t kVehicleFlags = 0x5c0;       // uint32, as in handling.cfg
// Riding a motorbike or a quad. In CVehicle's table: const tRideAnimData*(this), 0 where people sit inside; it begins
// with the group (int32) of the animations.
constexpr uintptr_t kVtRideAnimations = 0x1b0;
constexpr uintptr_t kFnBikeAnimations = 0x1395740;
constexpr char kSigBikeAnimations[] = "48 8D 81 58 09 00 00 C3";
constexpr int kAnimRide = 196, kAnimRideStill = 197, kAnimRidePassenger = 207;  // in every such group
// uint8[2]: 0 = the game does not lay the driver's left, right hand on the handlebars in this frame. The control of
// everybody on the bike clears both, the driver's sets them again.
constexpr uintptr_t kBikeHands = 0xb2c;
constexpr uintptr_t kVehicleUpgrades = 0x682;    // int16[15]: the models of its components, -1 none
constexpr int kVehicleUpgradeCount = 15;
constexpr uintptr_t kFnNitrousControl = 0x1390720;  // void CAutomobile::NitrousControl(car, int8 boosts): more than 0 fills it
constexpr char kSigNitrousControl[] = "40 53 48 83 EC 40 0F 29 74 24 30 48 8B D9 0F 29 7C 24 20 84 D2 7E 2E";
constexpr uint32_t kVehicleHydraulics = 0x20000;
constexpr uintptr_t kVehicleHopping = 0xd0a;     // uint8, of an automobile: its hydraulics are at work
constexpr uintptr_t kCarWheelsDown = 0xcdc;      // uint8: how many wheels are on the ground
constexpr uintptr_t kBikeWheelsDown = 0xb98;
constexpr uintptr_t kCarRestHeight = 0xc00;      // float: its middle above the road it stands on, GetHeightAboveRoad 0x1368780
constexpr uintptr_t kBikeRestHeight = 0xb08;     // 0x1395730
constexpr uintptr_t kVtAboveRoad = 0x1e0;        // float(): the height of its middle over the road
constexpr uintptr_t kPlaneGearUp = 0xd54;        // float, 1 = retracted
// Of something on two wheels: how it leans to the side, and how it would like to by its speed and its handlebars.
constexpr uintptr_t kBikeLean = 0x960, kBikeLeanWanted = 0x964;  // float
constexpr uintptr_t kBikeLeanDone = 0x8d0;  // bool: the matrix it is drawn with, and its people sit on, has that lean
// The part a driver moves with keys of its own: a ramp, forks, a bed, a hook, the nozzles of a Hydra. See carriage.h.
constexpr uintptr_t kVehiclePart = 0xbd4;        // uint16: where it is, from 0 to 2500, 5000 or 20000
constexpr uintptr_t kVehiclePartBefore = 0xbd6;  // uint16: and where it was in the frame before
// int16(CPad*, CVehicle*, float most): 128 = it is to go on, -128 = back. The input action behind that key keeps where it
// is to be, and pressed it turns 0 into `most` and anything else into 0; for every vehicle with a player at its wheel.
constexpr uintptr_t kFnPartWay = 0x1157570;
constexpr char kSigPartWay[] = "48 89 5C 24 08 57 48 83 EC 30 0F 29 74 24 20 0F 28 F2 48 8B FA 48 85 D2 0F 84 A7 00 00 00";
constexpr uintptr_t kPartAction = 0x572b670;     // the action, and in it
constexpr uintptr_t kPartActionWish = 0x148;     // float
constexpr uintptr_t kFnMoveParts = 0x137b7a0;    // bool CAutomobile::UpdateMovingCollision(this, float to); to < 0: by the keys
constexpr char kSigMoveParts[] = "48 8B C4 55 53 56 57 41 56 48 8D A8 48 FF FF FF 48 81 EC 90 01 00 00";
constexpr uintptr_t kPadRightStickUp = 0x3e;     // int16 of a pad, up = 128
constexpr uintptr_t kFnPlaneInputs = 0x13b6e90;  // void CPlane::ProcessControlInputs(this, uint8 pad)
constexpr char kSigPlaneInputs[] = "48 8B C4 55 53 56 57 41 54 41 55 41 56 41 57 48 8D 68 A1 48 81 EC A8 00 00 00";
constexpr uintptr_t kNozzlesWay = 0x5033f30;     // int32: 1 = the nozzles of every Hydra turn down, -1 = back
// void CAutomobile::HydraulicControl(this), only of a car with hydraulics. Their state is in kVehiclePart: 0 = it rests,
// to 60 = as high as others, from 500 on it stands high. A key of the player's own input device takes it there and back,
// or without a device the action below: bool(this, int) at 0x28 of its table, asked if the float at 0x1d4 is not 0.
constexpr uintptr_t kFnHydraulics = 0x137a5f0;
constexpr char kSigHydraulics[] = "40 55 53 57 41 57 48 8D 6C 24 E8 48 81 EC 18 01 00 00 44 0F 29 8C 24 D0 00 00 00";
constexpr int kHydraulicsHigh = 500;
constexpr uintptr_t kHydraulicsAction = 0x572b668;  // IInputAction*
constexpr uintptr_t kActionStrength = 0x1d4;        // float
// int16(CPad*), -128 = left and up: the stick that tilts it. Every wheel's suspension goes out by what the stick says of it.
constexpr uintptr_t kFnPadTiltLR = 0x1157390;
constexpr char kSigPadTiltLR[] = "48 89 5C 24 08 57 48 83 EC 20 33 FF 48 8B D9 66 39 79 30 0F 85 BE 00 00 00";
constexpr uintptr_t kFnPadTiltUD = 0x1157480;
constexpr char kSigPadTiltUD[] = "48 89 5C 24 08 57 48 83 EC 20 33 FF 48 8B D9 66 39 79 30 0F 85 BC 00 00 00";
// Of a car that drives by itself (kStatusPhysics) four numbers say it instead, 0 to 1. They are kept with the four shapes
// that can change; int8 of a vehicle: which one it has, -1 = none.
constexpr uintptr_t kVehicleShape = 0x6f7;
constexpr uintptr_t kWheelsOut = 0x5320d78;         // float[4], front and rear left, front and rear right
constexpr uintptr_t kWheelsOutSize = 0x28;
constexpr int kStatusPhysics = 3;                // kEntityStatus >> 3: drives by itself, like the traffic
constexpr int kStatusAbandoned = 4;              // nobody's
constexpr int kStatusWrecked = 5;
constexpr int kStatusRemote = 8;                 // a toy, driven from outside
// CHeli's own ProcessControl part (vtable 0x268, 0x13b1db0) stops its engine and slows its rotor unless the status is
// player (0), physics (3) or heli (8) and bit 3 of these flags is clear.
constexpr uintptr_t kHeliFlags = 0xd10;           // uint8
constexpr uintptr_t kHeliRotorSpeed = 0xbb4;      // float, comes up to
constexpr float kHeliRotorFull = 0.22f;           // this in about ten seconds
// void(CHeli*, uint8 pad): its four inputs, floats from -1 to 1 (pilot.h), out of the player's keys.
constexpr uintptr_t kFnHeliInputs = 0x13b15a0;
constexpr char kSigHeliInputs[] = "48 8B C4 56 57 48 81 EC A8 00 00 00 48 89 68 18 48 8B F9 4C 89 70 20";
constexpr uintptr_t kHeliYaw = 0xd14, kHeliPitch = 0xd18, kHeliRoll = 0xd1c, kHeliLift = 0xd20;
constexpr float kHeliFalls = 250.0f;              // with less health it turns round and sinks
// CAutomobile::m_damageManager, see car::Damage
constexpr uintptr_t kDamageTyres = 0x8ad;        // uint8[4]: front left, rear left, front right, rear right
constexpr uintptr_t kDamageDoors = 0x8b1;        // uint8[6]: bonnet, boot, then the doors
constexpr uintptr_t kDamageLights = 0x8b8;       // uint32, a bit each: front left, front right, rear left, rear right
constexpr uintptr_t kDamagePanels = 0x8bc;       // uint32, 4 bits each
constexpr uint32_t kDoorGone = 4, kPanelGone = 3;
constexpr uintptr_t kVehicleAlarm = 0x6a4;       // uint16, ms it still sounds; 0 = none, 0xffff = set, silent
constexpr uintptr_t kVtOpenDoor = 0x108;         // void(this, CPed* whose hand, int node, int door, float ratio, bool sound)
constexpr uintptr_t kVtDoorGone = 0x160;         // bool(this, int door)
constexpr uintptr_t kFnSetWindow = 0x13d4550;    // void(CVehicle*, uint8 node of its door, bool open)
constexpr char kSigSetWindow[] = "48 89 5C 24 10 48 89 74 24 18 55 57 41 56 48 8B EC 48 83 EC 30 48 8B 79";
constexpr uintptr_t kVehicleToughTyres = 0x673;  // uint8, bit 0x80: they do not burst, script command 053F
constexpr uintptr_t kVtVehicleFix = 0x1c8;       // void CVehicle::Fix(this): as new
constexpr uintptr_t kVtBurstTyre = 0x198;        // bool(this, uint8 wheel, bool physical effect)
constexpr uintptr_t kFnRefreshDamage = 0x138d630;  // void(CAutomobile*): shows what the damage manager says
constexpr char kSigRefreshDamage[] = "48 89 5C 24 10 48 89 74 24 18 55 57 41 54 41 56";
constexpr uintptr_t kModelVehicleType = 0x84;    // CVehicleModelInfo, int32: car::Kind of the model
constexpr uintptr_t kModelVehicleParts = 0xa8;   // CVehicleModelInfo, CVehicleStructure*
constexpr uintptr_t kPartsFrontSeat = 0x30, kPartsRearSeat = 0x3c;  // vec3 from the middle of the vehicle, on the right

// CPickups::aPickUps: 620 of them. A script's handle is the number of one, with its reference in the upper half.
constexpr uintptr_t kPickups = 0x521f7f0;
constexpr uintptr_t kPickupSize = 0x24;
constexpr int kPickupCount = 620;
constexpr uintptr_t kPickupObject = 0x4;         // CObject*, only while the player is near
constexpr uintptr_t kPickupReference = 0x1e;     // uint16
constexpr uintptr_t kPickupType = 0x20;          // uint8, 0: a free one
constexpr uintptr_t kPickupPosition = 0x14;      // int16 x, y, z, in 1/8 m: where its object is put every frame
constexpr uintptr_t kPickupFlags = 0x21;         // uint8: 1 gone for now (taken, not back yet), 8 near (updated)
// bool CPickup::PickUpShouldBeInvisible(this): CPickup::Update (0x10a6110) counts no touch while it says so.
constexpr uintptr_t kFnPickupInvisible = 0x10a85a0;
constexpr char kSigPickupInvisible[] = "48 83 EC 28 80 3D 85 1E 68 04 00 0F 85 90 00 00";
// Models CPickup::Update treats apart (uint16, set from the names at the start): bribe (in a car too), camerapickup
// (never by touch), pickupsave, killfrenzy2plyr and 2player (only when the player could start a mission).
constexpr uintptr_t kModelBribe = 0x50316c0, kModelCameraPickup = 0x50316bc;
constexpr uintptr_t kModelsForMissions[] = {0x50316b8, 0x50316d0, 0x50316cc};
constexpr uintptr_t kFnSphereTouchesVehicle = 0x13cb150;  // bool(CVehicle*, float x, float y, float z, float radius): its box does
constexpr char kSigSphereTouchesVehicle[] = "40 53 48 83 EC 50 4C 8B 41 18 48 8D 51 08 0F 29 74 24 40 4D 85 C0 0F 29 7C 24 30 0F 28 F2";

// Memory pools, see limits.cpp
// What shows the levels of the world around the player, every frame: (self, float seconds, const float position[3],
// bool). It takes the zones of an interior out of a list by the interior's number without looking how long it is:
// a TArray, of a TArray of zones for each interior.
constexpr uintptr_t kFnWorldZones = 0xbdbfb0;
constexpr char kSigWorldZones[] = "40 55 41 54 41 55 48 8D AC 24 50 FC FF FF 48 81 EC B0 04 00 00";
constexpr uintptr_t kWorldMapReady = 0x2a8;  // uint8: its lists are made
constexpr uintptr_t kInteriorZones = 0x100;
constexpr uintptr_t kWorldMapSettings = 0x298;  // AWorldSettings*, an object of its world
// ULevelStreaming* UGameplayStatics::GetStreamingLevel(any object of the world, FName as one number), and
// void ULevelStreaming::SetShouldBeVisible(this, bool).
constexpr uintptr_t kFnStreamingLevel = 0x329a7f0;
constexpr char kSigStreamingLevel[] = "48 89 5C 24 08 48 89 54 24 10 55 56 57 41 54 41 55 41 56 41 57 48 8B EC 48 83 EC 60 33 FF 48 8B C2 48 C1 E8 20";
constexpr uintptr_t kFnShowLevel = 0x33720f0;
constexpr char kSigShowLevel[] = "40 53 48 83 EC 20 48 8B D9 0F B6 89 BA 00 00 00 0F B6 C1 C0 E8 03 24 01 3A D0";
// void UWorld::AddToWorld(this, ULevel*, const FTransform*, bool within its share of the frame): a loaded level is put
// into the world, over several frames; it is seen once its visible bit is set.
constexpr uintptr_t kFnAddToWorld = 0x37145b0;
constexpr char kSigAddToWorld[] = "48 89 5C 24 20 55 56 41 54 41 55 41 57 48 81 EC A0 00 00 00 4C 8B E9";
constexpr uintptr_t kLevelFlags = 0x20c;  // uint8
constexpr uint8_t kLevelVisible = 0x20;
constexpr uintptr_t kLevelActors = 0x98;  // TArray<AActor*>
constexpr uintptr_t kFogOfActor = 0x2a8;  // UExponentialHeightFogComponent* of an AGTAHeightFog
constexpr uintptr_t kStreamingLevel = 0x128;  // ULevelStreaming: its ULevel, 0 while it is not loaded
// The parts of the world in the object that streams it: each has quarters, a quarter one map for the view from afar and
// some for the view from near.
constexpr uintptr_t kMapSections = 0xf0;        // TArray of kMapSectionSize each
constexpr uintptr_t kMapSectionSize = 0xb0;
constexpr uintptr_t kSectionQuarters = 0xa0;    // TArray of kMapQuarterSize each
constexpr uintptr_t kMapQuarterSize = 0x1a8;
constexpr uintptr_t kQuarterStreaming = 0x198;  // ULevelStreaming*
constexpr uintptr_t kQuarterParts = 0xb0;       // TArray of kMapPartSize each
constexpr uintptr_t kMapPartSize = 0x110;
constexpr uintptr_t kPartStreaming = 0x108;     // ULevelStreaming*
// A part's box and the smaller ones in it: 6 floats each, least and greatest, centimetres in Unreal's axes, and a valid
// byte. Then what the game wants of it: asked for, and there to be seen.
constexpr uintptr_t kPartBox = 0x58;            // FBox
constexpr uintptr_t kPartBoxes = 0x78;          // TArray<FBox>
constexpr uintptr_t kBoxSize = 0x1c, kBoxValid = 0x18;
constexpr uintptr_t kPartAsked = 0xe0, kPartThere = 0xe1;  // uint8
// The far copies of a part and of a quarter: the path of the mesh (FSoftObjectPath) and the pointer to the component, a
// float behind it: how much of it is to be seen. A copy that is ordered has a component without a mesh.
struct FarCopy { uintptr_t path, slot; };
constexpr FarCopy kPartFar[] = {{0x18, 0x88}, {0x40, 0xb0}};
constexpr FarCopy kQuarterFar[] = {{0x20, 0xf8}, {0x48, 0x120}, {0x70, 0x148}, {0x98, 0x170}};
constexpr uintptr_t kFarSeen = 8;
// The map takes the player's speed every four seconds, from the place of the last time (3 floats). One that is fast gets
// parts later, at this share of the usual distance, and only those ahead.
constexpr uintptr_t kMapMeasuredAt = 0x178, kMapFactor = 0x18c;  // float
constexpr uintptr_t kVtDestroyComponent = 0x3b8;  // UActorComponent: void(this, bool promote children)
// The game's orders for assets, a TArray in the UGameterface: whom they are for (an interface), the paths, a number of
// their own; at +8 how many objects have come, all of them at once. And void(this, int32 id, target): an order's assets
// are loaded. UObject* FSoftObjectPath::ResolveObject(), and its ==.
constexpr uintptr_t kAssetOrders = 0x80, kAssetOrderSize = 0x48;
constexpr uintptr_t kOrderTarget = 0x18, kOrderPaths = 0x20, kOrderId = 0x40, kPathSize = 0x18;
constexpr uintptr_t kMapAsTarget = 0x30;  // the object that streams the map, as whom such an order is for
constexpr uintptr_t kFnAssetsLoaded = 0xaf67c0;
constexpr char kSigAssetsLoaded[] = "41 57 48 83 EC 30 44 8B 89 88 00 00 00 33 C0 4C 8B F9 45 85 C9 0F 8E CC 00 00 00 48 89 5C 24 40 48 8B 99 80 00 00 00 39";
constexpr uintptr_t kFnResolvePath = 0x1c85750;
constexpr char kSigResolvePath[] = "48 81 EC 68 08 00 00 48 8B 05 ?? ?? ?? ?? 48 33 C4 48 89 84 24 50 08 00 00 48 83 39 00 0F 84 C3 00 00 00 80 3D";
constexpr uintptr_t kFnSamePath = 0x1c85320;
constexpr char kSigSamePath[] = "48 8B 02 48 39 01 75 73 8B 41 10 44 8B 42 10 41 3B C0 74 08 41 03 C0 83 F8 01 EB 55 83 F8 01 7E 57 4C 8B 42 08 4C 8D 1D";
// The haste the game's map gets when a part the player is about to see is missing: AWorldSettings::bHighPriorityLoading,
// and for as long s.PriorityAsyncLoadingExtraTime and s.PriorityLevelStreamingActorsUpdateExtraTime, milliseconds of a
// frame. And gta.worldcomp.fadespeed: the copies of the town dissolve in and out for one to four seconds, times this.
constexpr uintptr_t kSettingsHaste = 0x22e;     // uint8
constexpr uint8_t kHasteBit = 0x10;
constexpr uintptr_t kHasteLoadMs = 0x5042270, kHasteActorsMs = 0x504226c;  // float
constexpr uintptr_t kFadeSpeed = 0x5025170;     // float, 1
// IStreamingManager's one object, in it the manager of the textures: its virtual functions, and a TArray of what it
// streams (see streamer.cpp). The console variables r.Streaming.PoolSize, .HiddenPrimitiveScale (IConsoleVariable*) and
// what the engine reads of .PoolSize, .MaxTempMemoryAllowed, .FramesForFullUpdate (int32[2]*).
constexpr uintptr_t kStreamingManager = 0x57ce0d0;
constexpr uintptr_t kTextureManager = 0x30;
constexpr uintptr_t kStreamedTextures = 0x10;
constexpr uintptr_t kVtPauseTextures = 0xe8;
constexpr uintptr_t kVtVariableSet = 0x80;
constexpr uintptr_t kStreamingPool = 0x57065a8, kStreamingHiddenScale = 0x5706650;
constexpr uintptr_t kStreamingPoolRef = 0x57065b0, kStreamingTemporaryRef = 0x57065e0, kStreamingFramesRef = 0x57067a8;
constexpr uintptr_t kSceneScaleRef = 0x56993a8;  // the same of r.ScreenPercentage, float[2]*: the engine takes 1 to 400
// Copies of whole parts of the town for the view from afar, their street lights and their marks on the roads: pointers to
// components, 0 while they are not there.
constexpr uintptr_t kSectionCopies[] = {0x50, 0x78};
constexpr uintptr_t kQuarterCopies[] = {0xf8, 0x120, 0x148, 0x170};
constexpr uintptr_t kPartCopies[] = {0x88, 0xb0, 0xd8};
constexpr uintptr_t kActorComponents = 0x1a0;   // AActor::OwnedComponents, a TSet of pointers
constexpr uintptr_t kComponentElement = 16;     // an element of it
constexpr uintptr_t kComponentRegistered = 0x88;  // uint8, bit 0
constexpr uintptr_t kComponentId = 0x26c;       // UPrimitiveComponent: uint32, its number for the views
// void APlayerController::BuildHiddenComponentList(this, const FVector& eye, TSet<FPrimitiveComponentId>& out): what is
// left out of the picture, asked for each one. And that set's Add(this, int32* slot, const FPrimitiveComponentId*).
constexpr uintptr_t kFnHiddenParts = 0x3524900;
constexpr char kSigHiddenParts[] = "48 89 5C 24 20 55 56 57 41 54 41 55 41 56 41 57 48 81 EC 20 01 00 00 48 8B 05 ?? ?? ?? ?? 48 33 C4 48 89 84 24 18 01 00 00";
constexpr uintptr_t kFnHideInView = 0x1918290;
constexpr char kSigHideInView[] = "48 89 5C 24 08 48 89 74 24 10 48 89 7C 24 18 41 56 48 83 EC 30 48 8B D9 4D 8B F0 8B 49 34 48 8B F2 85 C9 74 2B 48 63 7B";
constexpr uintptr_t kLightOfActor = 0x220;       // ALight, ASkyLight: its component
constexpr uintptr_t kSkyLightUniform = 0x274;    // USkyLightComponent::bUseUniformBufferIrradiance, this game's own
constexpr uintptr_t kVolumeSettings = 0x260;     // APostProcessVolume: FPostProcessSettings, with
constexpr uintptr_t kVolumeWeight = 0x7b8;       // float APostProcessVolume::BlendWeight
constexpr uintptr_t kExposureBias = 0x314;       // floats: AutoExposureBias,
constexpr uintptr_t kExposureMin = 0x340;        // AutoExposureMinBrightness,
constexpr uintptr_t kExposureMax = 0x344;        // AutoExposureMaxBrightness
constexpr uintptr_t kFnUpdateLevelStreaming = 0x3716af0;  // void(UWorld*), before each frame is drawn
constexpr char kSigUpdateLevelStreaming[] = "40 55 48 83 EC 40 48 8B E9 48 8D 0D ?? ?? ?? ?? E8 ?? ?? ?? ?? 80 BD 0B 01 00 00 00";
constexpr uintptr_t kAllocator = 0x5764130;      // FMalloc*
constexpr uintptr_t kFnCreateAllocator = 0x1977070;
constexpr uintptr_t kVtMalloc = 0x10;            // void*(this, size_t, uint32 alignment)
constexpr uintptr_t kVtFree = 0x30;              // void(this, void*)
constexpr uintptr_t kEntryInfoPool = 0x572b5a8;  // CPool*
constexpr uintptr_t kPtrNodeDoublePool = 0x572b548;
constexpr uintptr_t kObjectPool = 0x572b588;
// void* CObject::CreateRwObject(this): gives an object the actor that draws it, once its model is there and it is near.
constexpr uintptr_t kFnObjectActor = 0x1213050;
constexpr char kSigObjectActor[] = "48 89 5C 24 18 55 56 57 41 56 41 57 48 83 EC 20 48 0F BF 51 3A 4C 8D 3D";
constexpr uintptr_t kObjectMadeBy = 0x1b8;  // uint8: 2 and 6 a script, 1 the map
constexpr uintptr_t kObjectFlags = 0x1bc;  // uint32
constexpr uint32_t kObjectIsPickup = 1;
constexpr uintptr_t kObjectStride = 0x248;        // sizeof(CObject)
constexpr uintptr_t kBuildingPool = 0x572b590;    // CPool<CBuilding>*: 14000 of 0x70, made in 0x1171130
constexpr uintptr_t kBuildingSize = 0x70;
constexpr uintptr_t kDummyPool = 0x572b580;       // CPool<CDummy>*: 8500 of 0x78, the map's objects until near
constexpr uintptr_t kDummySize = 0x78;
// void CEntity::DeleteRwObject(this), slot 8 as in SA (slot 1 is CreateRwObject here). For a part of the map it also
// calls the event EntityRemoved of the map's actor of it (AIPLMapActor), which this game draws instead of the entity.
constexpr uintptr_t kVtDeleteRwObject = 0x40;
constexpr uintptr_t kEntityRwObject = 0x20;       // void*: its picture; for an object, the Unreal actor drawing it
constexpr uintptr_t kEntityFlags2 = 0x34;         // uint32
constexpr uint32_t kEntityHasMapActor = 0x4;      // tied to its actor of the map
constexpr uint32_t kEntityFromMap = 0x8;          // an entity of the map, not of a script or the game
constexpr uint32_t kEntityOwnPicture = 0x20;      // a moving object whose picture is the actor itself
constexpr size_t kModelNameSize = 24;            // of kModelName, as in the IDE files

// Unreal 4.26 in this game. GUObjectArray.ObjObjects: chunks of 64K items { UObject*, int32 flags, int32 cluster,
// int32 serial }, see FWeakObjectPtr::Get at 0x1ca8e20. The name pool: FNamePool, its blocks from +0x10; an entry
// is a uint16 header (length << 6 | wide) and the characters, at block (index >> 16), offset (index & 0xffff) * 2.
// FInternationalization::Get(): what the engine knows of languages. The game sets the one of its menu there.
constexpr uintptr_t kFnInternationalization = 0x198bf80;
constexpr char kSigInternationalization[] = "40 53 48 83 EC 20 65 48 8B 04 25 58 00 00 00 BA 68 02 00 00";
constexpr uintptr_t kLanguageNow = 0x28;   // FCulture* in it
constexpr uintptr_t kLanguageName = 0x28;  // FString in that: "en", "pt-BR"

constexpr uintptr_t kUeObjects = 0x5087380;
constexpr uintptr_t kUeObjectCount = 0x5087394;
constexpr uintptr_t kUeObjectItemSize = 0x18;
constexpr uintptr_t kUeItemFlags = 0x8;
constexpr uint32_t kUeItemDying = 0x30000000;       // PendingKill | Unreachable
constexpr uintptr_t kUeItemSerial = 0x10;           // int32
constexpr uintptr_t kUeNamePool = 0x570ddc0 + 0x10;
constexpr uint32_t kUeNameBlocks = 8192;
constexpr uintptr_t kUeObjectFlags = 0x8;           // UObject: EObjectFlags
constexpr uint32_t kUeObjectNotLive = 0x10 | 0x20 | 0x8000 | 0x10000;  // class default, archetype, being destroyed
constexpr uintptr_t kUeClass = 0x10;
constexpr uintptr_t kUeName = 0x18;                 // FName: the pool index, then the number
constexpr uintptr_t kUeOuter = 0x20;
constexpr uintptr_t kUeNext = 0x28;                 // UField
constexpr uintptr_t kUeSuper = 0x40;                // UStruct
constexpr uintptr_t kUeChildren = 0x48;             // UStruct: its functions, through kUeNext
constexpr uintptr_t kUeProperties = 0x50;           // UStruct: FProperty*, the first of its own
constexpr uintptr_t kUePropertyNext = 0x20, kUePropertyName = 0x28, kUePropertyAt = 0x4c;
constexpr uintptr_t kUeFunctionParamsSize = 0xb6;   // uint16 of UFunction
constexpr uintptr_t kUeScript = 0x60;               // UStruct: TArray<uint8>, what a blueprint's function does
constexpr uintptr_t kVtProcessEvent = 0x218;        // void UObject::ProcessEvent(UFunction*, void* params)
constexpr uintptr_t kUeOwner = 0xe0;                // AActor
constexpr uintptr_t kUeRootComponent = 0x130;       // AActor
constexpr uintptr_t kUeComponentToWorld = 0x1c0;    // USceneComponent: FTransform
constexpr uintptr_t kUeTranslation = 0x10;          // of FTransform, after the rotation
constexpr uintptr_t kUeStaticMesh = 0x480;          // UStaticMeshComponent
// UTexture2D* UTexture2D::CreateTransient(int32 width, int32 height, EPixelFormat, FName by value): one level, its memory
// there but not filled; then UpdateResource. ImportBufferAsTexture2D (0x32fe420) does it so.
constexpr uintptr_t kFnCreateTransient = 0x367f540;
constexpr char kSigCreateTransient[] = "4C 8B DC 53 55 41 55 41 56 41 57 48 83 EC 60 45 33 ED 4D 63 F8 49 8B D9 8B EA 44 8B F1 85 C9";
constexpr uintptr_t kVtUpdateResource = 0x2c8;
constexpr uintptr_t kTextureBits = 0x85;            // bNotOfflineProcessed is 0x10
constexpr uintptr_t kTexturePlatformData = 0xf0;    // FTexturePlatformData*: width, height, ..., format at 0xc
constexpr uintptr_t kPlatformLevels = 0x18;         // TIndirectArray<FTexture2DMipMap>
constexpr uintptr_t kUeCustomEntity = 0x2c0;        // AGTACustomEntity: its CBuilding*, 0 = none now
constexpr uintptr_t kUeCustomNoCollision = 0x2c8;   // ... bIgnoreCollision
constexpr uintptr_t kFnSetActorHidden = 0x3011220;  // AActor::SetActorHiddenInGame(bool), slot 0x300
constexpr char kSigSetActorHidden[] = "44 0F B6 41 58 41 0F B6 C0 C0 E8 05 24 01 3A C2 74 13 41 80 E0 DF C0 E2 05";
constexpr uintptr_t kUeMaterialParent = 0xd0;       // UMaterialInstance
// CEntryExit: the doors of the maps with the yellow markers, script command 07FB
constexpr uintptr_t kEntrancePool = 0x572b260;   // CPool*
constexpr uintptr_t kEntranceSize = 0x40;
constexpr uintptr_t kEntranceFlags = 0x30;       // uint16
constexpr uint16_t kEntranceEnabled = 0x4000;
// CTheZones: the map's 10 x 10 squares that have been visited, a byte each, and how many of them. The map hides the
// rest; from 80 on it shows everything.
constexpr uintptr_t kZonesVisited = 0x52410a0;
constexpr uintptr_t kZonesVisitedSize = 100;
constexpr uintptr_t kZonesRevealed = 0x523a698;       // int32
constexpr uintptr_t kFnPoolsInitialise = 0x1171130;
constexpr char kSigPoolsInitialise[] = "40 57 48 83 EC 20 48 8B 0D ?? ?? ?? ?? 48 85 C9";
constexpr uintptr_t kFnVehicleStructurePool = 0x113db10;  // its constructor
constexpr char kSigVehicleStructurePool[] = "40 53 48 83 EC 20 48 8B D9 48 8B 0D ?? ?? ?? ??";
constexpr uintptr_t kVehicleStructureSize = 0x360;
constexpr uintptr_t kMatrixSize = 0x68;
constexpr uintptr_t kMatrixMemory = 0x11494d1;   // the operand of "mov edx, 8 + 1800 * kMatrixSize"
constexpr char kSigMatrixMemory[] = "48 DB 02 00 FF 50 10";
constexpr uintptr_t kMatrixCount = 0x11494de;    // and of "mov ecx, 1800"
constexpr char kSigMatrixCount[] = "08 07 00 00 48 8D 50 08";
// CPhysical::Add(this) 0x115cc60: a thing whose box reaches sector 121 (of 50 m, counted from the middle of the map)
// gets into no list, so nothing there collides. The operands of its four "cmp eax, 240".
constexpr uintptr_t kFnPhysicalAdd = 0x115cc60;
struct SectorLimit {
    const char* name;
    uintptr_t rva;
    const char* signature;
};
constexpr SectorLimit kSectorLimits[] = {
    {"sector limit, left", 0x115cdd3, "F0 00 00 00 0F 87 88 01 00 00"},
    {"sector limit, top", 0x115cde3, "F0 00 00 00 0F 87 78 01 00 00"},
    {"sector limit, right", 0x115cdf2, "F0 00 00 00 0F 87 69 01 00 00"},
    {"sector limit, bottom", 0x115ce00, "F0 00 00 00 0F 87 5B 01 00 00"},
};

// What CGame::Process does for the life in the streets
struct Unwanted {
    const char* name;
    uintptr_t rva;
    const char* signature;
};
constexpr Unwanted kUnwanted[] = {
    {"CCarCtrl::GenerateRandomCars", 0x13ea390, "4C 8B DC 55 49 8D AB 48 FF FF FF 48 81 EC B0 01"},
    {"CTheCarGenerators::Process", 0x13c4770, "48 8B C4 55 53 56 57 41 54 41 57 48 8D 68 A1 48"},
    {"CTrain::DoTrainGenerationAndRemoval", 0x13bae60, "4C 8B DC 55 49 8D 6B B8 48 81 EC 40 01 00 00 48"},
    {"CPlane::DoPlaneGenerationAndRemoval", 0x13aa9f0, "40 55 57 41 54 48 8D 6C 24 C0 48 81 EC 40 01 00"},
    {"CCheat::ApplyCheat", 0x1081050, "48 8B C4 55 53 41 54 41 57 48 8D 6C 24 98 48 81"},  // SA-MP has no cheats
    {"CHud::DrawVitalStats", 0x11f7310, "40 55 41 56 48 8D 6C 24 88 48 81 EC 78 01 00 00"},  // the stats on a held key
    {"CGameLogic::PassTime", 0x108c8f0, "48 89 5C 24 20 57 48 83 EC 30 0F B6 3D"},  // twelve hours for being wasted
    // void(int line, const Prompt*, bool): what a key does right now, bottom right ("Adjust Hydraulics R"). SA-MP names no
    // keys, and those of the vehicles other players drive past would show as well.
    {"the prompts that name keys", 0x11cd8d0, "4C 8B DC 55 53 57 41 57 49 8D AB 38 FF FF FF 48 81 EC A8 01 00 00 48 8B 05"},
    // The player is hungry after 48 hours of the game's clock: from then on each new hour takes 1.6 of its health.
    {"CPlayerInfo::WorkOutEnergyFromHunger", 0x1170500, "40 53 48 83 EC 60 80 3D ?? ?? ?? ?? 00 48 8B D9 0F 85"},
    // void(ped, int next): the gamepad's aim jumps to a ped and stays on it. samp.dll 0.3.7-R1 empties both functions of
    // it (0x60DC50, 0x60E530): everybody aims himself.
    {"CPlayerPed::FindWeaponLockOnTarget", 0x1253e50, "89 54 24 10 55 53 56 57 41 54 41 56 41 57 48 8D 6C 24 F0 48 81 EC 10 01"},
    // void(ped): this game's own idea. A quarter of a second after the aim button went down it takes the nearest ped on
    // the screen (with fists, clubs and all that does not shoot straight), and the player and the camera turn to it.
    {"the target of the mouse", 0x1253b40, "40 53 57 48 81 EC A8 00 00 00 48 0F BE 81 10 0A 00 00 48 8B F9 48 8D 14 80"},
};

// CPopulation::Update makes the passers-by, but first it looks after what is there: parts that came off vehicles go
// after their time, lamp posts near the player become objects that fall over. Only that first part is wanted.
constexpr uintptr_t kFnPopulation = 0x125aad0;
constexpr char kSigPopulation[] = "40 53 48 83 EC 70 0F BF 0D ?? ?? ?? ?? 33 DB 85";
constexpr uintptr_t kFnManagePopulation = 0x125b790;  // void CPopulation::ManagePopulation()
constexpr char kSigManagePopulation[] = "48 8B C4 53 56 57 41 57 48 81 EC 88 00 00 00 0F B6 0D";

// void(widget): makes the picture of a widget of the touch interface, which on a PC names its key.
constexpr uintptr_t kFnShowWidget = 0xc30a80;
constexpr char kSigShowWidget[] = "40 57 48 83 EC 40 48 8B 05 ?? ?? ?? ?? 48 8B F9 48 89 5C 24 50 48 89 74 24 58 33 F6 4C 89 74 24 60";
constexpr uintptr_t kWidgetFlags = 0x6c;
constexpr uintptr_t kWidgetItem = 0x15c;          // FWeakObjectPtr: what draws it, a UI_HUDItem_...
constexpr uint32_t kWidgetNamesKey = 0x10000;

// void(widget), every frame: the hints in the top left corner. The widget has a queue of them, each beginning with its
// text (an FString), and a stage of the one on the screen: 0 nothing, 1 it comes, 2 it is there, 5 it goes.
constexpr uintptr_t kFnHints = 0xc37bc0;
constexpr char kSigHints[] = "48 89 5C 24 10 48 89 6C 24 18 56 57 41 54 41 56 41 57 48 83 EC 50 48 8B F9 0F 29 74 24 40 8B 89 7C 01 00 00";
constexpr uintptr_t kHints = 0x190, kHintSize = 0x108, kHintLength = 0x8, kHintStage = 0x17c;
constexpr int kHintSlots = 10;

// The HUD's widget, every frame: void(this). Among other things it shows the stars of the local player's CWanted.
constexpr uintptr_t kFnUpdateHud = 0x11e8200;
constexpr char kSigUpdateHud[] = "40 53 56 48 83 EC 58 48 8B 05 ?? ?? ?? ?? 48 33 C4 48 89 44 24 40 83 B9 5C 01 00 00 FF";
constexpr uintptr_t kWantedLevel = 0x2c;  // int32 in CWanted, the first thing CPlayerPedData points at

// A part flies off a vehicle: CObject*(CAutomobile*, int32 node, int32 how).
constexpr uintptr_t kFnSpawnPart = 0x137fc20;  // CAutomobile::SpawnFlyingComponent
constexpr char kSigSpawnPart[] = "48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18 57 41 56 41 57 48 81 EC 00 01 00 00 B8 96 00";

// void CAEFrontendAudioEntity::AddAudioEvent(this, int32 event, float louder, float speed): SA's AE_FRONTEND_*. All the
// sounds of its menus are still there.
constexpr uintptr_t kFrontendAudio = 0x50643e8;
constexpr uintptr_t kFnFrontendSound = 0x1007700;
constexpr char kSigFrontendSound[] = "4C 8B DC 55 53 41 54 49 8D AB F8 FE FF FF 48 81 EC F0 01 00 00 41 0F 29 73 D8 45 33 E4";

// The sounds of a vehicle, every frame: void CAEVehicleAudioEntity::Service(this).
constexpr uintptr_t kFnVehicleAudio = 0x101fe90;
constexpr char kSigVehicleAudio[] = "40 53 48 83 EC 30 80 B9 F0 00 00 00 00 48 8B D9 0F 84";
constexpr uintptr_t kVehicleAudioOwner = 0x8;  // CVehicle*
// Its engine's sounds: 12, 0x18 apart, the sound first; for a player at the wheel 7 more it lets fade out. With the
// engine off ProcessPlayerVehicleEngine (0x1020e60) stops them all through StopEngineSound and goes to state 0.
constexpr uintptr_t kAudioEngineSounds = 0x138;
constexpr uintptr_t kAudioEngineSoundStep = 0x18;
constexpr int kAudioEngineSoundCount = 12;
constexpr uintptr_t kAudioFadingSounds = 0x3d0;  // CAESound*[7]
constexpr int kAudioFadingSoundCount = 7;
constexpr uintptr_t kAudioPlayerDriver = 0xf1;   // uint8
constexpr uintptr_t kAudioEngineState = 0xf5;    // int8
constexpr uintptr_t kSoundEntity = 0x8;    // CAESound: whose it is
constexpr uintptr_t kSoundFlags = 0x66;    // uint16
constexpr uint16_t kSoundAsksEntity = 4;   // its entity sets its volume every frame
constexpr uintptr_t kSoundStop = 0x7c;     // uint16, 1 = end it
constexpr uintptr_t kFnStopEngineSound = 0x1023820;  // (entity, int16 slot, bool fade)
constexpr char kSigStopEngineSound[] = "48 89 5C 24 18 55 56 57 48 83 EC 20 48 8B D9 48 0F BF F2 48 8B 0D";
// A helicopter nobody flies (ProcessDummyHeli, 0x10281b0) has its sounds from the bank of the player's own engine, if
// that holds this helicopter's; else the function returns at once and leaves them as they are.
constexpr uintptr_t kAudioKind = 0xbc;           // int8 of the entity
constexpr int kAudioHelicopter = 4;
constexpr uintptr_t kAudioOwnEngine = 0x12a;     // int16 of the entity: the bank its engine has with the player at the wheel
constexpr uintptr_t kAudioBanks = 0x53c1630;     // what is loaded: a pointer to a bank for each place
constexpr uintptr_t kAudioOwnEngineBank = 0x140; // of it: the player's own engine
constexpr uintptr_t kAudioBankId = 0x68;         // int32 of a bank

// create_car puts a car on the road nearby before the car has its parts: a trailer has no suspension lines yet then
// and the game crashes. The cars of missions skip it.
constexpr uintptr_t kFnPlaceOnRoad = 0x1391710;  // CAutomobile::PlaceOnRoadProperly(this)
constexpr char kSigPlaceOnRoad[] = "48 8B C4 48 89 58 10 48 89 70 18 55 57 41 54 41 56 41 57 48 8D A8 48 FF FF FF";

// The city's noises: far gunfire in Los Santos, fog horns, the waterfall.
constexpr uintptr_t kFnAmbientNoise = 0x1009cc0;  // CAEGlobalWeaponAudioEntity::ServiceAmbientGunFire(this)
constexpr char kSigAmbientNoise[] = "40 55 56 41 54 48 8D 6C 24 F0 48 81 EC 10 01 00 00";
constexpr uintptr_t kAmbientNoise = 0x572a468;   // int32: 0 = nothing, 1 = gunfire, 2..4 = a fog horn, 5 = the waterfall
constexpr uintptr_t kWeatherRegion = 0x5303e14;  // int16: 1 = Los Santos

// The clock and the weather (CClock, CWeather), and where the game's loop moves the clock on (0x1147bec to 0x1147d0e).
constexpr uintptr_t kClockHours = 0x521c917;     // uint8
constexpr uintptr_t kClockMinutes = 0x521c923;   // uint8
constexpr uintptr_t kClockLastTick = 0x522bcf8;  // uint32, of kTimeMs
constexpr uintptr_t kClockStep = 0x1147c13;
constexpr char kSigClockStep[] = "41 3B C0 7F 09 45 84 C9 0F 84 DC 00 00 00 44 38 2D";
constexpr uintptr_t kWeatherForced = 0x5301008;  // int16, -1: the game's own
constexpr uintptr_t kWeatherOld = 0x5300ff0;     // int16
constexpr uintptr_t kWeatherNew = 0x5300fec;     // int16
// The lightning of weathers 8 and 16 (CWeather::Update). A burst of it ends by chance, by the milliseconds of the frame in
// whole numbers: (rand() & 255) < 2 * ms / 3.
constexpr uintptr_t kLightningBurst = 0x5277f8a;   // uint8
constexpr uintptr_t kLightningFlash = 0x5277f8b;   // uint8: the light of it is on
constexpr uintptr_t kLightningFrame = 0x5314468;   // uint32: when the burst began, in frames
constexpr uintptr_t kLightningLength = 0x531aa48;  // uint32: how many frames the last burst had, 20 at most
constexpr uintptr_t kThunderAt = 0x53144f0;        // uint32, ms
// Colours by weather. CTimeCycle::CalcColoursForPoint(const CVector*, CColourSet*), CColourSet(this, int time, int weather),
// the engine's own sky by the numbers of the last and the next weather it keeps, and UGameterface's virtual time of day in
// hours, which both ask.
constexpr uintptr_t kFnColoursFor = 0x1183ef0;
constexpr char kSigColoursFor[] = "48 89 4C 24 08 55 57 48 8D AC 24 98 EB FF FF B8 68 15 00 00";
constexpr uintptr_t kFnColourSet = 0x1182b40;
constexpr char kSigColourSet[] = "48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18 57 41 56 41 57 48 83 EC 30 48 8B D9 49 63 F8";
constexpr uintptr_t kFnSkyUpdate = 0xbb87d0;
constexpr char kSigSkyUpdate[] = "40 53 48 81 EC A0 00 00 00 0F 29 74 24 70 48 8B D9 48 8B 0D";
constexpr uintptr_t kSkyWeatherOld = 0x44c, kSkyWeatherNew = 0x450;  // int32
constexpr uintptr_t kFnTimeOfDay = 0x1297630;
constexpr char kSigTimeOfDay[] = "0F B6 05 EC 52 F8 03 66 0F 6E D0 0F B6 05 D5 52 F8 03 0F 5B D2 66 0F 6E C0 F3 0F 59 15";
// The sky's colours now, from SA's timecyc.dat by hour and weather (CTimeCycle::m_CurrentColours, 0x5068020): uint16 red,
// green and blue of the top, then of the horizon. And a place of the game's code that reads them.
constexpr uintptr_t kSkyColours = 0x5068044;
constexpr uintptr_t kSkyColoursRead = 0x118373d;
constexpr char kSigSkyColoursRead[] = "0F B7 05 0A 49 EE 03 41 B8 FF 00 00 00 0F B7 0D FB 48 EE 03 41 3B C0";
// Writes money and clock on the screen: void(widget, int money, int hour, int minute, const FLinearColor* of the money).
constexpr uintptr_t kFnHudPlayerInfo = 0xc3afe0;
constexpr char kSigHudPlayerInfo[] = "48 89 5C 24 10 48 89 6C 24 18 57 41 56 41 57 48 81 EC 90 00 00 00 45 8B F1 45 8B F8";
constexpr uintptr_t kHudClockFormat = 0x422ebc8;  // L"%.2d:%.2d", of the clock alone
constexpr char kSigHudClockFormat[] = "25 00 2E 00 32 00 64 00 3A 00 25 00 2E 00 32 00 64 00 00 00";

// Names of models (CBaseModelInfo): what a streamed model is looked up by.
constexpr uintptr_t kModelKey = 0x8;             // uint32, kFnUppercaseKey of the name
constexpr uintptr_t kModelName = 0xc;            // char[]
constexpr uintptr_t kModelRefs = 0x22;           // int16
constexpr uintptr_t kFnUppercaseKey = 0x1150f20;  // uint32 CKeyGen::GetUppercaseKey(const char*)
constexpr char kSigUppercaseKey[] = "48 89 5C 24 20 55 56 57 48 8B EC 48 83 EC 40 0F B6 01";

// The models of peds (CPedModelInfo). LoadPedObject makes one from a line of peds.ide in the next free place of a store;
// peds.ide fills 276 of the 278.
constexpr uintptr_t kFnLoadPed = 0x1134d80;     // int LoadPedObject(const char* line)
constexpr char kSigLoadPed[] = "48 89 5C 24 10 48 89 74 24 18 48 89 7C 24 20 55 41 56 41 57 48 8D AC 24 40 FF FF FF";
constexpr uintptr_t kPedModelCount = 0x560cbf0;  // int32
constexpr uintptr_t kPedModels = 0x560cbf8;      // the store
constexpr int kPedModelMost = 278;
constexpr size_t kPedModelSize = 0x98;

// What is streamed, one entry per model id: { its entry in the model table, int16 next, previous, uint8 flags, state }.
constexpr uintptr_t kStreamed = 0x5297f90;
constexpr size_t kStreamedSize = 0x10;
constexpr size_t kStreamedState = 0xd;  // 0 = not there

// CStreaming::RequestModel (0x1288560) takes a model's Unreal asset from GTASA_ModelData, entry [id]. An empty entry of
// 300..319 or 290..299 is replaced by the one with the model's name; any other is "missing". With the patch the name
// counts for 1..319: lea eax, [r15 - 1]; cmp eax, 318; ja <missing>; nops up to the search by the name.
constexpr uintptr_t kBodyByName = 0x1288913;
constexpr char kSigBodyByName[] = "41 8D 87 D4 FE FF FF 83 F8 13 76 10 41 8D 87 DE FE FF FF 83 F8 09 0F 87 C6 01 00 00";
constexpr uint8_t kBodyByNameUpTo319[28] = {0x41, 0x8D, 0x47, 0xFF, 0x3D, 0x3E, 0x01, 0x00, 0x00, 0x0F,
                                            0x87, 0xD3, 0x01, 0x00, 0x00, 0x90, 0x90, 0x90, 0x90, 0x90,
                                            0x90, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90};

// Camera
constexpr uintptr_t kCamera = 0x53e23d0;             // TheCamera
constexpr uintptr_t kCurrentArea = 0x572b450;        // int32 CGame::currArea: the interior drawn, command 04BB
constexpr uintptr_t kCameraActiveCam = 0x53e242b;    // uint8
constexpr uintptr_t kCameraOrientation = 0x53e2530;  // float: heading of the view, the walk keys are relative to it
constexpr uintptr_t kCams = 0x53e2558;               // CCam[3]
constexpr uintptr_t kCamMode = 0x53e2580;            // int16, per cam
constexpr uintptr_t kCamFront = 0x53e2668;           // vec3, per cam
constexpr uintptr_t kCamPlace = 0x53e2674;           // vec3, per cam
constexpr uintptr_t kCamUp = 0x53e268c;              // vec3, per cam
constexpr uintptr_t kCameraAimsAt = 0x53e2ac0;       // vec3: where the player's gun points
constexpr uintptr_t kCamSize = 0x1b8;
constexpr uintptr_t kCameraWeaponMode = 0x53e2a9c;   // int16 mode, max zoom, min zoom + float: first person weapons
constexpr int16_t kCamModeFollowPed = 4;

// Of a cam (CCam) that follows somebody. Angles in radians.
constexpr uintptr_t kCamAlpha = 0x0;         // float, up; its speed after it
constexpr uintptr_t kCamAlphaSpeed = 0x4;
constexpr uintptr_t kCamFov = 0x8;           // float, degrees
constexpr uintptr_t kCamBeta = 0x10;         // float, around
constexpr uintptr_t kCamBetaSpeed = 0x14;
constexpr uintptr_t kCamBetaMost = 0x18;     // float
constexpr uintptr_t kCamFollows = 0x21;      // uint8
constexpr uintptr_t kCamLooks = 0x23;        // uint8[3]: back, to the left, to the right
constexpr uintptr_t kCamReset = 0x26;        // uint8: it starts anew
constexpr uintptr_t kCamLooked = 0x3c;       // int32: the same, 3 = ahead
constexpr int32_t kCamLooksAhead = 3;
constexpr uintptr_t kCamLooksAt = 0xc8;      // vec3
constexpr uintptr_t kCamView = 0x110;        // vec3, the way it looks
constexpr uintptr_t kCamSource = 0x11c;      // vec3
constexpr uintptr_t kCamTrail = 0x158;       // vec3[2]: where it was drawn along
constexpr uintptr_t kCamTrailBefore = 0x170; // vec3
constexpr uintptr_t kCamResetAt = 0x188;     // uint32
constexpr uintptr_t kCamResetCount = 0x198;  // int32
constexpr uintptr_t kCamTarget = 0x1a0;      // CEntity*

// Of TheCamera
constexpr uintptr_t kCameraBehind = 0x53e23f2;        // uint8: look from straight behind, and in front in the next byte
constexpr uintptr_t kCameraInFront = 0x53e23f3;
constexpr uintptr_t kCameraLeavesGarage = 0x53e23fd;  // uint8
constexpr uintptr_t kPedZoomScripted = 0x53e240d;     // uint8, the value below
constexpr uintptr_t kCarZoomScripted = 0x53e240e;
constexpr uintptr_t kCameraComesClose = 0x53e2427;    // uint8: a zone of the map wants it near
constexpr uintptr_t kCarZoom = 0x53e2488;             // float, metres, on its way
constexpr uintptr_t kCarZoomOfScript = 0x53e248c;
constexpr uintptr_t kPedZoomStep = 0x53e2490;         // int32: 1 near, 2 middle, 3 far
constexpr uintptr_t kCarZoomStep = 0x53e24a0;         // int32, 0 = the view from inside
constexpr uintptr_t kPedZoom = 0x53e24b8;
constexpr uintptr_t kPedZoomOfScript = 0x53e24bc;
constexpr uintptr_t kLookDirection = 0x5031504;       // int32: behind, left, right, ahead
constexpr int32_t kLookAhead = 3;
constexpr uintptr_t kLastCamMode = 0x503159c;         // int32
constexpr int32_t kCamModeBehindCar = 0x12;

// CCam::Process_FollowPed_SA and Process_FollowCar_SA:
// void(CCam*, const CVector& target, float orientation, float speed, float wanted, bool keep the angles at a reset)
constexpr uintptr_t kFnFollowPed = 0x1108480;
constexpr char kSigFollowPed[] = "F3 0F 11 5C 24 20 F3 0F 11 54 24 18 4C 8B DC 49 89 53 10 55 53 57";
// CCam::Process_AimWeapon, the view over the shoulder: void(CCam*, const CVector& target, float, float, float)
constexpr uintptr_t kFnAimView = 0x1107110;
constexpr char kSigAimView[] = "4C 8B DC 55 53 57 41 54 49 8D AB 38 FF FF FF 48 81 EC A8 01 00 00";
constexpr uintptr_t kFnFollowCar = 0x110acb0;
constexpr char kSigFollowCar[] = "4C 8B DC 55 56 57 49 8D AB 88 F7 FF FF 48 81 EC 60 09 00 00";

// On foot the numbers are the old game's: 15 floats for outside, 15 for interiors. This game's own ideas are in the
// code: half a metre nearer, 10 cm higher, level instead of slightly down, 20 cm aside over the shoulder.
constexpr uintptr_t kPedCamera = 0x5031450;
constexpr int kPedCameraRow = 15;
constexpr int kPedCameraPitch = 2;
constexpr int kPedCameraTurnMost = 9;                 // how fast it is drawn along behind a player who walks
constexpr int kPedCameraSwing = 10, kPedCameraSwingMost = 11;  // and swings behind them by itself
constexpr uintptr_t kPedCameraDirect = 0x572b3a9;     // uint8, cleared at once: the mouse tilts it without a delay
struct CodePatch {
    uintptr_t rva;
    const char* signature;
    uint8_t bytes[9];
    size_t size;
};
constexpr CodePatch kPedCameraIdeas[] = {
    {0x11088cd, "F3 44 0F 58 1D F2 18 AC 03", {0x66, 0x0F, 0x1F, 0x84, 0x00, 0x00, 0x00, 0x00, 0x00}, 9},  // addss: nop
    {0x11088d6, "F3 0F 58 0D 62 18 AC 03", {0x0F, 0x1F, 0x84, 0x00, 0x00, 0x00, 0x00, 0x00}, 8},
    {0x1108a19, "F3 44 0F 58 2D 2E F9 AB 03", {0x66, 0x0F, 0x1F, 0x84, 0x00, 0x00, 0x00, 0x00, 0x00}, 9},
    {0x110883c, "F3 0F 59 35 70 FC AB 03", {0x0F, 0x57, 0xF6, 0x0F, 0x1F, 0x44, 0x00, 0x00}, 8},  // mulss: xorps, nop
    {0x110884e, "F3 44 0F 59 15 5D FC AB 03", {0x45, 0x0F, 0x57, 0xD2, 0x0F, 0x1F, 0x44, 0x00, 0x00}, 9},
    {0x1108f30, "F3 0F 59 35 7C F5 AB 03", {0x0F, 0x57, 0xF6, 0x0F, 0x1F, 0x44, 0x00, 0x00}, 8},
    {0x1108f38, "F3 44 0F 59 0D 73 F5 AB 03", {0x45, 0x0F, 0x57, 0xC9, 0x0F, 0x1F, 0x44, 0x00, 0x00}, 9},
};
// With "Classic lighting" off in the settings a flash of lightning made the light of the sky a dim grey: the street grew
// darker with every one (issue #10, 2026-12-26). With it on the light is twice as bright; so it is in both now. je: nop.
constexpr CodePatch kFlashIsBright = {0xbc03ff, "74 36 F3 0F 10 05 E7 8B 00 04 F3 0F 10 74 24 20", {0x66, 0x90}, 2};
// CCam::Process does not watch the player on foot but a point drawn along after them. How far that stays behind hangs on
// the length of the frame (3 cm for a runner at 60 frames a second, 19 at 245), and from 250 on it is not drawn along at
// all: with a frame rate that goes up and down about there the whole view jumped to and fro by a hand's breadth (issue #8,
// 2026-12-26; the original, made for 25 frames a second, has the same lines). Now it is drawn along at every frame rate,
// with its speed counted per step also in steps shorter than one, which leaves nothing to stay behind.
constexpr CodePatch kWatchedPoint[] = {
    {0x1104d2d, "44 0F 2F 05 7F 37 AC 03 0F 82", {0x44, 0x0F, 0x2F, 0x05, 0x07, 0x31, 0xAC, 0x03}, 8},  // step < 0.2: < 0.001
    {0x1104e72, "F3 41 0F 5F C7 F3 44 0F 58 25", {0x0F, 0x1F, 0x44, 0x00, 0x00}, 5},  // max(step, 1): the step itself
};
// The game furnishes the houses one can enter, and puts a weapon or some money on the floor of each (0x11fde90; a bat, a
// pistol, a shotgun, a knife). When their furniture goes, 50 m and more away, every pickup in 50 m around it goes too, the
// server's among them. SA-MP turns both off (0x593D7C and 0x5952A6 in the original); the furniture still goes here.
constexpr CodePatch kHousePickups[] = {
    {0x11fa961, "77 08 48 8B CE E8 25 35 00 00 4C 8D 9C 24 C0 00 00 00", {0xEB, 0x08}, 2},  // ja: jmp, none are made
    {0x11ff374, "74 57 0F BF 03 66 0F 6E C0 0F 5B C0 F3 0F 59 C6 41 0F 2F C4", {0xEB, 0x57}, 2},  // je: jmp, none go
};
// For 0.2 seconds after a change of weapon this game takes neither a shot nor the next turn of the wheel; the original
// knows no such time (0x60D850 and CTaskSimplePlayerOnFoot::ProcessPlayerWeapon there). jbe: nop.
constexpr CodePatch kNoPauseAfterChange[] = {
    {0x13608f9, "0F 86 0C F8 FF FF 8B CF", {0x66, 0x0F, 0x1F, 0x44, 0x00, 0x00}, 6},  // the shot
    {0x125144f, "0F 86 D1 04 00 00 48 8D 4C 24", {0x66, 0x0F, 0x1F, 0x44, 0x00, 0x00}, 6},  // the wheel
};
constexpr uintptr_t kFnWeaponOrder = 0x11f3410;      // TArray<int>* (TArray<int>* out): the slots of the weapon wheel, in turn
constexpr char kSigWeaponOrder[] = "48 89 5C 24 18 48 89 7C 24 20 41 56 48 83 EC 20 0F B6 05 CF 88 03 04";
constexpr uintptr_t kNextWeaponAsked = 0x1251462;    // where that returns to in CPlayerPed::ProcessWeaponSwitch
// CWidgetPlayerInfo, the picture of the weapon: jbe over each of the arrows while it has no time left -> always.
constexpr CodePatch kWeaponArrows[] = {
    {0x11e8c1c, "0F 86 4F 01 00 00 41 0F B6 86 EB 00 00 00", {0x90, 0xE9}, 2},
    {0x11e8df4, "0F 86 47 01 00 00 41 0F B6 86 EB 00 00 00", {0x90, 0xE9}, 2},
};
// Where the colours of a vehicle go to its paint: "and eax, 7Fh", with FF for 7F all eight bits pass.
constexpr CodePatch kColourMasks[] = {
    {0x13dcb33, "41 83 E0 7F E8 F4 F7 7E FF", {0x41, 0x83, 0xE0, 0xFF}, 4},
    {0x13dcb4b, "41 83 E0 7F BA 01 00 00 00", {0x41, 0x83, 0xE0, 0xFF}, 4},
    {0x13dcb68, "41 83 E0 7F BA 02 00 00 00", {0x41, 0x83, 0xE0, 0xFF}, 4},
    {0x13dcb85, "41 83 E0 7F BA 03 00 00 00", {0x41, 0x83, 0xE0, 0xFF}, 4},
    {0x13d557c, "83 E0 7F 48 89 7C 24", {0x83, 0xE0, 0xFF}, 3},
    {0x13d5591, "83 E0 7F 89 44 24 24", {0x83, 0xE0, 0xFF}, 3},
    {0x13d559f, "83 E0 7F 89 44 24 28", {0x83, 0xE0, 0xFF}, 3},
    {0x13d55ad, "83 E0 7F 89 44 24 2C", {0x83, 0xE0, 0xFF}, 3},
    {0x13d635a, "83 E0 7F 89 44 24 78", {0x83, 0xE0, 0xFF}, 3},
    {0x13d6368, "83 E0 7F 89 44 24 7C", {0x83, 0xE0, 0xFF}, 3},
    {0x13d6376, "83 E0 7F 89 84 24 80", {0x83, 0xE0, 0xFF}, 3},
    {0x13d638a, "83 E0 7F 89 84 24 84", {0x83, 0xE0, 0xFF}, 3},
    {0x13ddd4c, "83 E0 7F 4C 89 64 24", {0x83, 0xE0, 0xFF}, 3},
    {0x13ddd62, "83 E0 7F 89 44 24 34", {0x83, 0xE0, 0xFF}, 3},
    {0x13ddd70, "83 E0 7F 89 44 24 38", {0x83, 0xE0, 0xFF}, 3},
    {0x13ddd81, "83 E0 7F 89 44 24 3C", {0x83, 0xE0, 0xFF}, 3},
};

// CAEAudioEnvironment::GetDistanceAttenuation(float metres, bool always): what a sound loses on the way, in dB. Without
// `always` it is 0 here, Unreal does that for the sounds that have a place in the world. These have none: xor edx, edx ->
// mov dl, 1.
constexpr uintptr_t kFnFallOff = 0xffe890;
constexpr char kSigFallOff[] = "48 83 EC 38 0F 29 74 24 20 0F 28 F0 84 D2 75 21 48 8B 0D";
constexpr CodePatch kFallOffAsked[] = {
    {0x100659b, "33 D2 F3 0F 10 4D 48", {0xB2, 0x01}, 2},              // an explosion, its distance / 12
    {0x1030474, "33 D2 F3 0F 5C 35", {0xB2, 0x01}, 2},                 // a shot next to the camera
    {0x10304a4, "33 D2 F3 0F 5C C8 0F 28 C3", {0xB2, 0x01}, 2},        // ... and a little further
    {0xffdc78, "33 D2 F3 0F 10 44 24 20", {0xB2, 0x01}, 2},            // the ambience of a zone, its distance / 5
    {0xffdcd7, "33 D2 F3 0F 10 44 24 20", {0xB2, 0x01}, 2},
};

// Two bodies that touch. The speed they have in common, (m1 v1 + m2 v2) / (m1 + m2), counts the second one's times the
// length of the frame (and half of that for the model 521): mulss with it -> nop. The friction of two vehicles is divided
// by the length too, before its limit.
constexpr CodePatch kTouchSteps[] = {
    // CPhysical::ApplyCollision(other, point, float* damage, float* its damage), 0x11642c0
    {0x1164ad0, "F3 41 0F 59 F6 F3 0F 58 CD", {0x0F, 0x1F, 0x44, 0x00, 0x00}, 5},     // two people
    {0x116510d, "F3 41 0F 59 F6 0F 28 CB", {0x0F, 0x1F, 0x44, 0x00, 0x00}, 5},        // one of them
    {0x11654e9, "F3 41 0F 59 DE F3 0F 59 87", {0x0F, 0x1F, 0x44, 0x00, 0x00}, 5},     // ... the other way round
    {0x1165b1d, "F3 0F 59 65 C4 F3 0F 11 4D C8", {0x0F, 0x1F, 0x44, 0x00, 0x00}, 5},  // none
    // CPhysical::ApplySoftCollision(...), 0x1161480
    {0x1161aea, "F3 41 0F 59 F4 41 0F 28 CA", {0x0F, 0x1F, 0x44, 0x00, 0x00}, 5},  // two people
    // CPhysical::ApplyFriction(other, float most, point), 0x1166960
    {0x1166b81, "F3 41 0F 59 CC 45 0F 57 C0", {0x0F, 0x1F, 0x44, 0x00, 0x00}, 5},  // two people
    {0x1166f93, "F3 41 0F 59 D4 45 0F 57 E4", {0x0F, 0x1F, 0x44, 0x00, 0x00}, 5},  // one of them
    {0x1167398, "F3 41 0F 59 F4 45 0F 57 E4", {0x0F, 0x1F, 0x44, 0x00, 0x00}, 5},  // ... the other way round
    {0x116794a, "F3 41 0F 5E E4 F3 41 0F 59 D0", {0x0F, 0x1F, 0x44, 0x00, 0x00}, 5},  // none: divss
};

// Draw::SetFOV: void(float degrees, bool cutscene). This game adds a little for a wide screen.
constexpr uintptr_t kFnSetFov = 0x126fd30;
constexpr char kSigSetFov[] = "F3 0F 10 0D 34 C0 4B 04 84 D2 75 2C 38 15 EE A6 4B 04 74 10";
constexpr uintptr_t kFov = 0x50321fc;          // float
constexpr uintptr_t kAspect = 0x572bd6c;       // float
constexpr uintptr_t kNearPlane = 0x5037144;    // float: Unreal's GNearClippingPlane, cm

// The last steps of the camera behind a vehicle: walls, and what is told to the frame.
constexpr uintptr_t kFnCamCollisionKind = 0x1124f70;  // void(int)
constexpr char kSigCamCollisionKind[] = "0F B6 05 01 C3 F0 03 3B C8 74 2F";
constexpr uintptr_t kFnCamCollisionCar = 0x11260c0;   // void(CCamera*, CVehicle*)
constexpr char kSigCamCollisionCar[] = "F3 0F 10 82 80 00 00 00 F3 0F 10 52 7C F3 0F 10 8A 84 00 00 00";
constexpr uintptr_t kFnCamCollision = 0x1124fb0;      // void(CCamera*, CVector& source, const CVector& target)
constexpr char kSigCamCollision[] = "48 8B C4 4C 89 40 18 48 89 50 10 55 53 56 57 41 55 41 56 41 57 48 8D 6C 24 B0";
constexpr uintptr_t kFnCamOverGround = 0x111c3d0;     // void(CCamera*, bool): for aircraft
constexpr char kSigCamOverGround[] = "4C 8B DC 55 49 8D 6B A1 48 81 EC 00 01 00 00";
constexpr uintptr_t kFnCamNeighbours = 0x1047be0;     // bool(CVector& source): of what moves around it
constexpr char kSigCamNeighbours[] = "4C 89 44 24 18 48 89 54 24 10 41 57 48 81 EC B0 00 00 00";
constexpr uintptr_t kFnCamVectors = 0x1105800;        // void(CCam*)
constexpr char kSigCamVectors[] = "48 8B C4 48 81 EC B8 00 00 00 0F 29 70 E8 0F 57 C0 0F 29 78 D8 48 8B D1";
constexpr uintptr_t kCamCollisionSkips = 0x523a8d8;   // CEntity*
constexpr uintptr_t kCamCollisionSkipped = 0x53e2ecc; // int32: how many more
constexpr uintptr_t kCamCollisionNew = 0x50315a4;     // float, 1 when the kind of the collision has changed
// CCollision::BuildCacheOfCameraCollision, bool(const CColSphere* from, const CColSphere* to): gathers what stands between
// the player and the camera. It looks through the map's sectors, of which there are none beyond kMapEnds.
constexpr uintptr_t kFnCamGathers = 0x1047430;
constexpr char kSigCamGathers[] = "48 8B C4 53 55 56 57 41 54 41 55 41 57 48 81 EC 20 01 00 00 0F 29 70 B8";
constexpr float kMapEnds = 3000;
// CCollision::SphereCastVsEntity, bool(from, to, CEntity*): the same with one entity; minds how much there is room for.
constexpr uintptr_t kFnCamGathersEntity = 0x1048960;
constexpr char kSigCamGathersEntity[] = "48 8B C4 55 53 56 57 41 55 41 56 41 57 48 8D A8 C8 FE FF FF 48 81 EC 00 02 00 00";

constexpr uintptr_t kFnEntityBox = 0x1132900;         // const CColModel*(CEntity*): the box, min and max, comes first
constexpr char kSigEntityBox[] = "40 53 48 83 EC 30 0F B6 41 6A 48 8B D9 24 07 3C 02 75 20";
constexpr uintptr_t kColModelMiddle = 0x18;           // vec3, then float: the ball around it all
constexpr uintptr_t kColModelRadius = 0x24;
constexpr uintptr_t kFnVehicleLook = 0x13c7c40;       // int(CVehicle*): 1 car, 2 bike, 3 helicopter, 4 boat, 5 plane
constexpr char kSigVehicleLook[] = "48 8B 81 B0 05 00 00 8B 88 CC 00 00 00 81 E1 00 00 00 0F 74";

// The paint of vehicles. Its actor lists the materials that take each of the four colours of a vehicle.
// void(AGTAVehicle*, int which, int colour, float clean): gives them one, clean < 0 leaves the shine as it is.
constexpr uintptr_t kFnPaintVehicle = 0xbcc330;
constexpr char kSigPaintVehicle[] = "48 89 5C 24 20 55 56 57 41 56 41 57 48 8D 6C 24 C9 48 81 EC F0 00 00 00 48 8B 01 41 8B F8 0F 29 B4 24";
constexpr uintptr_t kFnPaintOfMaterial = 0xbcba30;    // int(AGTAVehicle*, UMaterialInterface*): which of them, -1 none
constexpr char kSigPaintOfMaterial[] = "4C 8B DC 55 56 57 41 54 48 8B EC 48 83 EC 68 48 8B 05 ?? ?? ?? ?? 48 33 C4 48 89 45 E8 48 8B F2 48 8B F9 41 BC FF FF FF";
constexpr uintptr_t kFnPaintjobMaterial = 0xbcb380;   // UMaterialInterface*(AGTAVehicle*): of the paintjob it has, 0 none
constexpr char kSigPaintjobMaterial[] = "40 53 48 83 EC 20 48 8B D9 E8 ?? ?? ?? ?? 48 8B 93 A0 02 00 00 48 8B 8A 78 04 00 00 48 8B D0 48 83 C1 68";
constexpr uintptr_t kActorPaintjob = 0x320;           // int32, -1 none
constexpr uintptr_t kActorColours = 0x45c;            // uint8[4]: those it has now
constexpr uintptr_t kWorldLevel = 0x30;               // UWorld: the ULevel of the whole time
constexpr uintptr_t kLevelSettings = 0x270;           // ULevel: its AGTAWorldSettings
constexpr uintptr_t kSettingsColours = 0x490;         // UGTAVehicleColorDB*
constexpr uintptr_t kColourList = 0x30;               // TArray<GTAColorEntry>

// Views of the world
constexpr uintptr_t kFnCalcScreenCoords = 0x1284c60;  // see world.cpp
constexpr char kSigCalcScreenCoords[] = "48 8B C4 48 89 58 08 48 89 68 10 48 89 70 18";
constexpr uintptr_t kFnProcessLineOfSight = 0x118adf0;
constexpr char kSigProcessLineOfSight[] = "48 8B C4 4C 89 48 20 4C 89 40 18 55 53 56 57 41 54 41 55 41 57 48 8D 68 C1";
constexpr uintptr_t kIgnoredEntity = 0x523a8d8;       // CEntity* CWorld::pIgnoreEntity: such a line passes through it
constexpr uintptr_t kColPointSize = 0x44;             // CColPoint: what a line has met, the place first
constexpr uintptr_t kFnLineOfSightClear = 0x1189b50;
constexpr char kSigLineOfSightClear[] = "48 8B C4 44 88 48 20 44 88 40 18 55 53 56 57";

// The grass of this game (AGTAGrassProxy, one per part of the map): lawns are stored as quads, in patches; those near
// the camera get their tufts on worker threads.
constexpr uintptr_t kFnGrassUpdate = 0xb5dfe0;   // void(what the proxy runs with, const FBox& camera, float, bool now)
constexpr char kSigGrassUpdate[] = "48 8B C4 F3 0F 11 50 18 48 89 48 08 55 56 57 41 54 41 55 48 8D A8 08 FF FF FF";
// bool(const quad*, const patch*, FVector& point, FVector4& weights): whether the lawn's quad is under the point; it
// gets its height. Asked for every single tuft; its callers count on rdx, r8 and r9 staying as they are.
constexpr uintptr_t kFnGrassGround = 0xb551a0;
constexpr char kSigGrassGround[] = "48 8B C4 53 48 81 EC C0 00 00 00 48 8B 5A 58 4C 8B D9 F3 0F 10 42 54";
constexpr uintptr_t kGrassEnable = 0x537b8e0;    // int32**: gta.grass.enable; with 0 an update drops what has grown
constexpr uintptr_t kGrassPatches = 0x98;        // of what a proxy runs with: TArray of kGrassPatchSize
constexpr uintptr_t kGrassGrown = 0xa8;          // TArray of patch*: those with tufts
constexpr uintptr_t kGrassBuilding = 0xb8;       // its task, still at work while int32 +0x10 is not 0
constexpr uintptr_t kGrassPatchSize = 0x60;      // FBox first
constexpr uintptr_t kGrassPatchFree = 0x4c;      // int32 the game leaves at 0

// Input
constexpr uintptr_t kKeyStates = 0x5709a40;      // int32 per key: 1 = up, 3 = held, 0 and 2 = the edges
constexpr uintptr_t kKeyStatesSize = 0x354;
constexpr uintptr_t kInputDevices = 0x5726100;   // IInputDevice*[2], asked for the UE input actions
constexpr uintptr_t kInputDevice = 0x5726120;    // int32: which one the player uses
constexpr uintptr_t kVtDeviceKind = 0x30;        // int(): 0 touch, 1 gamepad, 2 mouse and keyboard
constexpr uintptr_t kMouseButtons = 0x5709d48;   // int32[3], left, right and middle: states like those of the keys
// Every question for an input action of the keyboard ends in one of these two.
constexpr uintptr_t kFnKeyboardState = 0xc09990;  // int(device, int action, float* value): 1 = up, 2 and 3 = down
constexpr char kSigKeyboardState[] = "48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18 48 89 7C 24 20 41 56 41 57 48 8B 41 18 45 33 F6 48";
constexpr uintptr_t kFnKeyboardLetGo = 0xc09ae0;  // bool(device, int action): in this frame
constexpr char kSigKeyboardLetGo[] = "4C 8B 49 18 45 33 C0 48 63 C2 48 03 C0 45 8B 54 C1 08 45 85 D2";
constexpr uintptr_t kVtKeyboard = 0x4226b20;     // the class of the mouse and the keyboard
constexpr uintptr_t kKeyboardBindings = 0x18;    // TArray, an action each, of TArray: the keys it has
constexpr int kInputActions = 0x85;
constexpr uintptr_t kBindingSize = 0x14;         // int32 key, 127 = the mouse
constexpr uintptr_t kBindingAction = 0x4;        // int32
constexpr uintptr_t kBindingButton = 0xc;        // int32: 0 left, 1 right, 2 middle, 3 and 4 the wheel, 5 none
constexpr uintptr_t kMouseMoved = 0x53e8830;     // float[2], of this frame
constexpr uintptr_t kWheels[] = {0x5725688, 0x5725690};  // the wheels of the weapons and the radio, null = none yet
constexpr uintptr_t kWheelShown = 0x178;         // float
constexpr float kWheelOpen = 0.225f;
constexpr uintptr_t kFnActionHeld = 0xbe5710;    // bool(int action, float* value)
constexpr char kSigActionHeld[] = "48 8B 05 39 00 B4 04 44 8B C9 48 85 C0 74 09 83 B8 50 03 00 00 14 7C 24";
constexpr uintptr_t kFnActionLetGo = 0xbe5750;   // bool(int action): in this frame
constexpr char kSigActionLetGo[] = "48 8B 05 F9 FF B3 04 8B D1 48 85 C0 74 09 83 B8 50 03 00 00 14 7C 1E";

// Timer
constexpr uintptr_t kTimeStep = 0x523a2d8;       // float: frame time in 1/50 s
// Floats, constants of the code: gravity, 0.008 per 1/50 s, and what the compiler has made of it and another number.
constexpr uintptr_t kGravity = 0x4bc7ffc;
constexpr uintptr_t kGravityOfJump = 0x4bc7eec;    // 0.35 of it: the lift while the key is still down
constexpr uintptr_t kGravityOfThrust = 0x4bc7ecc;  // 0.3: the jet pack to the side, a swimmer
constexpr uintptr_t kGravityOfWater = 0x4bc7f1c;   // 0.4: boats and what flies
constexpr uintptr_t kGravityOfFlight = 0x4bc7fd4;  // 0.9: aircraft at their greatest height
constexpr uintptr_t kTimeScale = 0x523a2dc;      // float: the speed of the game, 1 = normal
// CTimer::Update runs the game at a tenth of its speed while the wheel of the weapons or of the radio is open:
// mulss xmm7, 0.1
constexpr uintptr_t kWheelSlowMotion = 0x1186a2a;
constexpr char kSigWheelSlowMotion[] = "F3 0F 59 3D 1E 19 A4 03";
constexpr uint8_t kNop8[8] = {0x0F, 0x1F, 0x84, 0x00, 0x00, 0x00, 0x00, 0x00};
constexpr uintptr_t kTimeMs = 0x523a458;         // uint32, at most 300 a frame
constexpr uintptr_t kTimeMsWhole = 0x523a998;    // uint32, all of them
constexpr uintptr_t kTimeStepWhole = 0x523a518;  // float: kTimeStep before it is kept below 3
constexpr uintptr_t kFrameCounter = 0x523a39c;   // uint32
constexpr uintptr_t kFnTimerUpdate = 0x1186920;  // CTimer::Update()
constexpr char kSigTimerUpdate[] = "48 83 EC 58 48 8B 0D 9D B2 0B 04 48 85 C9 0F 84 83 02 00 00 8B 05 1E 41";

// Player control. All of them work for "the" player, so remote.cpp steers them per ped.
constexpr uintptr_t kFnPlayerProcessControl = 0x124eaf0;  // CPlayerPed::ProcessControl(this), vtable 0x50
constexpr char kSigPlayerProcessControl[] = "48 8B C4 48 89 58 20 55 56 57 41 54 41 55";
// Functions that take every player ped for one of the game's two players and use its CPlayerInfo without a check
// (address 0x187 when it is not in Players): remote.cpp puts other players' peds there for the call.
constexpr uintptr_t kFnRemoveWeaponEnteringVehicle = 0x12230a0;  // CPed::RemoveWeaponWhenEnteringVehicle(ped, int)
constexpr char kSigRemoveWeaponEnteringVehicle[] = "4C 8B C1 33 C9 41 83 B8 E0 07 00 00 01 77";
constexpr uintptr_t kFnDriveByAbortable = 0x12eef90;  // CTaskSimpleGangDriveBy::MakeAbortable(task, ped, int, event)
constexpr char kSigDriveByAbortable[] = "48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18 57 48 83 EC 20 41 8D 40 FF";
constexpr uintptr_t kFnDriveByAim = 0x12efe00;  // CTaskSimpleGangDriveBy: the player's aim (task, ped)
constexpr char kSigDriveByAim[] = "40 57 48 83 EC 50 0F B6 05 ?? ?? ?? ?? 48 8B FA";
constexpr uintptr_t kFnDriveByProcess = 0x12ef0f0;  // bool CTaskSimpleGangDriveBy::ProcessPed(task, ped): over
constexpr char kSigDriveByProcess[] = "48 89 5C 24 18 57 48 81 EC 80 00 00 00 48 0F BE 82 10 0A 00 00 48 8B FA 48 8B D9";
// The crouch blend of a player ped's bones (anim, TArray of bones, float), from CPlayerPed::ProcessControl. It reads
// a broken bone list of some player peds and crashes; switching it off is a known fix.
constexpr uintptr_t kFnCrouchBones = 0x1258df0;
constexpr char kSigCrouchBones[] = "48 8B C4 53 57 41 56 48 81 EC A0 00 00 00 48 8B 1A 48 8B F9";
// The game's file manager: CFileMgr::OpenFile reads a whole file of Content/OriginalData (in the paks) into memory.
constexpr uintptr_t kFnFileOpen = 0xadb500;   // file* CFileMgr::OpenFile(const char* path, const char* mode)
constexpr char kSigFileOpen[] = "48 89 5C 24 10 48 89 74 24 18 48 89 7C 24 20 55 41 54";
constexpr uintptr_t kFnFileClose = 0xadc3f0;  // CFileMgr::CloseFile(file*)
constexpr char kSigFileClose[] = "40 53 48 83 EC 20 48 8B D9 48 8B 09 48 85 C9";
constexpr uintptr_t kFileData = 0x8;          // uint8*: the file
constexpr uintptr_t kFileSize = 0x10;         // int32
// FFileHelper::LoadFileToArray(TArray<uint8>& out, const wchar_t* path, uint32 flags): any file of the paks, e.g.
// L"../../../Gameface/Content/Common/Fonts/PRICEDOWN.ufont". What it allocates goes back to FMemory::Free.
constexpr uintptr_t kFnLoadFileToArray = 0x1a315a0;
constexpr char kSigLoadFileToArray[] = "48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 20 41 8B D8 48 8B FA 48 8B F1 E8";
constexpr uintptr_t kFnMemoryFree = 0x19388c0;
constexpr char kSigMemoryFree[] = "48 85 C9 74 2E 53 48 83 EC 20 48 8B D9 48 8B 0D";
// The game's own settings: [[kGameEngine] + 0x280] + 0x28, what 0xb02cd0 returns, made when they are first asked for.
constexpr uintptr_t kFnGameSettings = 0xb02cd0;
constexpr char kSigGameSettings[] = "4C 8B DC 53 55 57 48 83 EC 60 48 8B 05 ?? ?? ?? ?? 0F B6 DA 41 0F B6 E8 0F B6 D1 48 8B B8 80 02 00 00 48 85 FF 0F 84 ?? ?? ?? ?? 48 8B 4F 28";
constexpr uintptr_t kGameEngine = 0x57d7f70;
constexpr uintptr_t kEngineSettings = 0x280, kSettingsMade = 0x28;
constexpr uintptr_t kMusicVolume = 0x24c;  // float 0..10, behind the one of the sounds (GameterSettings.Audio)
// CAEWeatherAudioEntity::UpdateParameters(sound, int16 played), SA 0x505a00: what is heard of the wind, the rain and a city.
constexpr uintptr_t kFnWeatherSound = 0x10323a0;
constexpr char kSigWeatherSound[] = "4C 8B DC 55 56 57 49 8D AB 18 FF FF FF 48 81 EC D0 01 00 00 41 0F 29 7B C8 45 0F 29 43 B8";
// CAEAmbienceTrackManager's track of a mission, -1: none. An unknown one is not played (0x1001ae8).
constexpr uintptr_t kAmbienceTrack = 0x5063c8c;
// The radio of the vehicles: CAERadioTrackManager and its state, 0..2 while a station comes or plays.
constexpr uintptr_t kRadio = 0x5063d60, kRadioState = 0x5063dc8;
constexpr uintptr_t kFnRadioStop = 0x10141b0;  // void(radio, tVehicleAudioSettings*, bool while_paused)
constexpr char kSigRadioStop[] = "48 89 5C 24 10 56 48 83 EC 20 44 0F B6 1D ?? ?? ?? ?? 33 F6 83 3D ?? ?? ?? ?? 02 48 8B DA 44 0F B6 15";
constexpr uintptr_t kFnMemoryNew = 0xe94810;  // void* operator new(size_t): FMemory::Malloc
constexpr char kSigMemoryNew[] = "40 53 48 83 EC 20 48 8B D9 48 8B 0D ?? ?? ?? ?? 48 85 C9 75 0C E8";
// SA's font metrics from DATA\FONTS.DAT (CFont::LoadFontValues 0x1271880): two fonts, 208 widths each, then the
// replacement for '_' and the width of fixed-width text.
constexpr uintptr_t kFontMetrics = 0x5277de0;
constexpr uintptr_t kFontMetricsSize = 0xd2;
constexpr uintptr_t kFnPedTeleport = 0x1224f30;     // CPed::Teleport(this, const CVector&), clears the tasks
constexpr uintptr_t kFnSitInCar = 0x12252c0;        // void CPed::SetPedPositionInCar(this): to its seat, every frame
constexpr char kSigSitInCar[] = "4C 8B DC 49 89 5B 18 55 49 8D AB 08 FF FF FF 48 81 EC F0 01 00 00 41 0F 29 73 E8";
constexpr uintptr_t kFnPadWalkLR = 0x11579b0;       // int16 CPad::GetPedWalkLeftRight(this, bool slow, int layer)
constexpr uintptr_t kFnPadWalkUD = 0x1157ad0;       // int16 CPad::GetPedWalkUpDown(this, bool slow, int layer)
constexpr char kSigPadWalk[] = "48 89 5C 24 10 57 48 83 EC 20 33 FF 0F B6";
constexpr uintptr_t kFnPadFire = 0x115bf80;         // int CPad::GetWeapon(this, CPed*, bool)
constexpr uintptr_t kFnPadFireDown = 0x115c2d0;     // bool CPad::WeaponJustDown(this, CPed*, bool)
constexpr char kSigPadFire[] = "48 89 5C 24 08 48 89 6C 24 10 48 89 74 24";
constexpr uintptr_t kFnPadCarFire = 0x1158ee0;      // int16 CPad::GetCarGunFired(this)
constexpr char kSigPadCarFire[] = "40 53 48 83 EC 20 66 83 79 30 00 48 8B D9 74 08 33 C0 48 83 C4 20";
constexpr uintptr_t kFnPadGun = 0x1158a60;          // int16 CPad::...(this, bool, bool aircraft, bool): 2 = the gun of an aircraft fires
constexpr char kSigPadGun[] = "48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18 57 41 54 41 55 41 56 41 57 48 83 EC 20 0F B6 05";
constexpr uintptr_t kFnPadRocket = 0x1159070;       // bool CPad::...(this): the rockets of an aircraft
constexpr char kSigPadRocket[] = "48 83 EC 28 66 83 79 30 00 75 66";
// The weapons that are part of a vehicle, see mounted.h.
// CEntity* CVehicle::GetPlaneWeaponFiringStatus(this, bool& gun, int32& rocket): what the keys fire. rocket: 1 one, 2 one
// that follows what it answers with.
constexpr uintptr_t kFnAircraftFires = 0x13d90a0;
constexpr char kSigAircraftFires[] = "48 89 5C 24 20 56 57 41 55 41 56 41 57 48 83 EC 60 45 33 FF 4C 8D 2D";
// CEntity* CVehicle::ScanAndMarkTargetForHeatSeekingMissile(this, CEntity* last)
constexpr uintptr_t kFnMarkTarget = 0x13da750;
constexpr char kSigMarkTarget[] = "48 89 6C 24 18 56 41 56 41 57 48 83 EC 70 4C 8B 41 18 4C 8D 79 08 48 89 54 24 28";
constexpr uintptr_t kCrosshair = 0x5685090;         // where it draws that for the player
constexpr size_t kCrosshairSize = 0x2c;
constexpr uintptr_t kPlaneFlares = 0x7b0;           // uint8, of a vehicle: it drops some when it is asked next
constexpr uintptr_t kPlaneMarksSince = 0xd74;       // uint32, ms of the game, 0: it does not
constexpr uintptr_t kPlaneMarks = 0xd78;            // CEntity*
constexpr uintptr_t kFnTankControl = 0x138f080;     // void CAutomobile::TankControl(this)
constexpr char kSigTankControl[] = "48 8B C4 48 89 58 20 55 56 57 48 8D A8 F8 FE FF FF 48 81 EC F0 01 00 00 0F 29 70 D8 0F 29 78 C8";
constexpr uintptr_t kFnWaterControl = 0x1290c30;    // void CAutomobile::FireTruckControl(this, CFire*)
constexpr char kSigWaterControl[] = "4C 8B DC 55 53 56 41 54 41 55 48 8D 6C 24 90 48 81 EC 70 01 00 00 41 0F 29 73 C8 45 0F 29 43 A8";
// Where they go on after they have asked a pad whether the driver fires, and the control of a Predator.
constexpr uintptr_t kTankAsks = 0x138f663, kWaterAsks = 0x12910a0, kPredatorAsks = 0x13a9191;
constexpr uintptr_t kPlayerInFocus = 0x522bcf6;     // uint8: which of the two in kPlayers
constexpr uintptr_t kPlayerInfoBigGun = 0x120;      // uint32, ms of the game: when that player's tank has fired last
constexpr uintptr_t kCarNitro = 0x6f6;              // int8: the bottles that are left
constexpr uintptr_t kCarNitroLeft = 0xc0c;          // float, of a car: 1 full, below 0 it burns, else it fills up again
constexpr uintptr_t kFnPadSprint = 0x115a610;       // bool CPad::GetSprint(this, int, bool)
constexpr char kSigPadSprint[] = "48 89 6C 24 10 48 89 74 24 18 48 89 7C 24";
// float CPlayerPed::ControlButtonSprint(ped, int what, bool no_key): see legs::pace. On a bicycle the key is the gas.
constexpr uintptr_t kFnSprintButton = 0x1258170;
constexpr char kSigSprintButton[] = "48 8B C4 48 89 58 10 48 89 70 18 48 89 78 20 41 54 41 56 41 57 48 83 EC 50 48 8B 99 F0 05";
constexpr int kSprintBicycle = 1, kSprintKinds = 4;  // 0 on foot, 2 and 3 in the water and under it
constexpr uintptr_t kSprintBonus = 0x503218c;        // float for each: how much faster twice the effort makes
constexpr uintptr_t kSprintBonusStep = 0x20;
// void CPlayerPed::SetRealMoveAnim(ped)
constexpr uintptr_t kFnRealMoveAnim = 0x1250100;
constexpr char kSigRealMoveAnim[] = "40 57 48 81 EC 10 01 00 00 8B 81 E0 07 00 00 48 8B F9 85 C0 75 0E";
constexpr int kAnimSprint = 2;
// CBmx::ProcessControl takes a key that is held for a sprint: of a gamepad (movzx r14d, al), of the keyboard (cmovne).
constexpr uintptr_t kPedalsByPad = 0x13a5488;
constexpr char kSigPedalsByPad[] = "44 0F B6 F0 EB 2E 8B 8D E0 07 00 00 85 C9";
constexpr uintptr_t kPedalsByKeys = 0x13a54b8;
constexpr char kSigPedalsByKeys[] = "44 0F 45 F3 48 8B 87 A8 06 00 00 48 8B 48 20";
constexpr uintptr_t kBicyclePedals = 0xbac;          // float: from 5 on they give an extra push
// void IKChainManager_c::LookAt(manager, const char* purpose, CPed*, CEntity* at, int32 ms, int32 bone, const CVector*
// where, bool torso, float speed, int32 blend_ms, int32 priority, bool forced): the ped's head turns there. Not when it is
// dead, unseen or more than 20 m from the camera (0x1265b50).
constexpr uintptr_t kFnLookAt = 0x1265c20;
constexpr char kSigLookAt[] = "40 53 57 41 56 48 83 EC 40 80 BC 24 B8 00 00 00 00 4D 8B F1 49 8B F8 0F 85";
// The hop of a bicycle: void CBmx::ProcessBunnyHop(bmx), which asks bool CPad::(pad) whether the key is held.
constexpr uintptr_t kFnBunnyHop = 0x13a6870;
constexpr char kSigBunnyHop[] = "48 89 5C 24 20 55 57 41 56 48 83 EC 30 33 ED 48 8B F9 48 8B 89 A8 06 00 00";
constexpr uintptr_t kFnPadHop = 0x115a3c0;
constexpr char kSigPadHop[] = "66 83 79 30 00 75 43 80 B9 62 01 00 00 00 75 3A";
constexpr uintptr_t kPadNoHop = 0x162;               // bool
constexpr uintptr_t kFnHopLeaps = 0x13a6c10;         // the end of its animation: void(association, bmx)
constexpr char kSigHopLeaps[] = "48 83 EC 58 0F 57 E4 4C 8B CA 0F 2F A2 A8 0A 00 00";
constexpr int kAnimHop = 208;
constexpr uintptr_t kFnPadTarget = 0x115c500;       // bool CPad::GetTarget(this)
constexpr char kSigPadTarget[] = "48 89 74 24 18 41 56 48 83 EC 20 66 83 79";
constexpr uintptr_t kFnPadMelee = 0x1159950;        // int8 CPad::GetMeleeAttack(this, bool): 0, 1 or 2 (aimed)
constexpr char kSigPadMelee[] = "48 89 5C 24 08 48 89 74 24 10 48 89 7C 24";
constexpr uintptr_t kFnPadBlock = 0x1159bf0;        // bool CPad::GetBlock(this)
constexpr char kSigPadBlock[] = "40 53 48 83 EC 20 66 83 79 30 00 0F 85 B3";
constexpr uintptr_t kFnPadEnterDown = 0x1159710;    // bool CPad::ExitVehicleJustDown(this, bool, CVehicle*, bool, vec3*)
constexpr char kSigPadEnterDown[] = "48 89 5C 24 08 57 48 83 EC 40 66 83 79 30 00 45 0F B6 D1 0F 85";
constexpr uintptr_t kFnPadJumpDown = 0x115a540;     // bool CPad::JumpJustDown(this)
constexpr char kSigPadJumpDown[] = "48 83 EC 28 66 83 79 30 00 0F 85";
constexpr uintptr_t kFnPadDuckDown = 0x115a1e0;     // bool CPad::DuckJustDown(this, CPed*)
constexpr char kSigPadDuckDown[] = "48 83 EC 28 66 83 79 30 00 0F 85";
// CTaskSimplePlayerOnFoot: void(task, CPlayerPed*). With two players in CWorld::Players they keep them together.
constexpr uintptr_t kFnControlDucked = 0x1362c00;
constexpr char kSigControlDucked[] = "4C 8B DC 49 89 5B 20 56 48 81 EC A0 00 00";
constexpr uintptr_t kFnControlFighter = 0x13621b0;
constexpr char kSigControlFighter[] = "40 53 55 41 56 48 81 EC C0 00 00 00 48 8B";
constexpr uintptr_t kFnControlGun = 0x1362870;
constexpr char kSigControlGun[] = "48 89 5C 24 18 48 89 4C 24 08 57 48 81 EC";
// CTaskSimpleUseGun::ControlGunMove(this, const CVector2D* want) and the end of SetMoveAnim(this, CPed*).
constexpr uintptr_t kFnControlGunMove = 0x12e5a80;
constexpr uintptr_t kFnSetGunMoveAnim = 0x12e62f0;
constexpr uintptr_t kGunMoveStep = 0x12e5a8d;  // movss xmm2, [the length of the frame], then * 0.07
constexpr char kSigGunMoveStep[] = "F3 0F 10 15 43 48 F5 03 F3 0F 5C D9 F3 0F 59 15 07 28 8E 03";
constexpr size_t kGunMoveStepSize = 8;
constexpr uintptr_t kGunStepsAnew = 0x12e6594;  // jae: past setting the four walks back to their start
constexpr char kSigGunStepsAnew[] = "73 40 4D 85 F6 74 0B 0F 57 C9 49 8B CE E8";
constexpr uintptr_t kTwo = 0x4bc8ff0;  // a constant of the game: 2.0f
constexpr char kSigTwo[] = "00 00 00 40";

// Vehicle control: ProcessControl(CVehicle*) of every class, vtable 0x50. Inside it the driver's controls are
// read from Pads[driver's ped type], so the other players' vehicles use the second pad.
struct VehicleControl {
    const char* name;
    uintptr_t rva;
    const char* signature;
};
constexpr VehicleControl kVehicleControls[] = {
    {"CAutomobile::ProcessControl", 0x1381370, "48 8B C4 55 53 56 57 41 55 48 8D A8 D8 F6 FF FF"},
    {"CMonsterTruck::ProcessControl", 0x13be5f0, "40 53 48 83 EC 20 48 8B D9 E8 72 2D FC FF 8B 43"},
    {"CTrailer::ProcessControl", 0x13b5710, "40 53 48 83 EC 30 F3 0F 10 15 7A 33 81 03 33 C0"},
    {"CBmx::ProcessControl", 0x13a4d00, "40 53 48 83 EC 40 48 8B D9 E8 82 32 FF FF 8B 43"},
    {"CBike::ProcessControl", 0x1397f90, "40 55 56 57 41 54 41 55 48 8D AC 24 00 FE FF FF"},
    {"CBoat::ProcessControl", 0x13a8d90, "48 8B C4 55 53 56 41 54 41 56 48 8D 68 A8 48 81"},
    {"CHeli::ProcessControl", 0x13b01d0, "4C 8B DC 55 57 41 55 49 8D AB 08 FF FF FF 48 81"},
    {"CPlane::ProcessControl", 0x13b6ae0, "48 89 74 24 18 48 89 7C 24 20 55 48 8D 6C 24 90"},
    {"CQuadBike::ProcessControl", 0x13bcd00, "48 8B C4 53 48 81 EC D0 00 00 00 80 79 6A 08 48"},
};
// int16 (CPad*): -128..128 for the steering, 0..255 for the pedals
constexpr uintptr_t kFnPadSteerLR = 0x1156e00;
constexpr char kSigPadSteerLR[] = "40 57 48 83 EC 20 66 83 79 30 00 0F 85 AC 03";
constexpr uintptr_t kFnPadSteerUD = 0x11571d0;
constexpr char kSigPadSteerUD[] = "48 89 5C 24 10 57 48 83 EC 20 33 DB 48 8B F9 66";
constexpr uintptr_t kFnPadAccelerate = 0x1159cc0;
constexpr uintptr_t kFnPadBrake = 0x11593e0;
constexpr char kSigPadPedal[] = "48 89 5C 24 18 55 56 57 48 83 EC 20 33 F6 48 8B";
constexpr uintptr_t kFnPadHandbrake = 0x11590f0;
constexpr char kSigPadHandbrake[] = "48 89 5C 24 10 48 89 6C 24 18 48 89 7C 24 20 41";
constexpr uintptr_t kFnPadSpecialBrake = 0x11596c0;  // bool(CPad*, int)
constexpr char kSigPadSpecialBrake[] = "48 83 EC 28 66 83 79 30 00 75 32 80 B9 5D 01 00";
constexpr uintptr_t kFnPadHorn = 0x1158740;          // bool(CPad*): held
constexpr uintptr_t kFnPadHornDown = 0x11588b0;      // bool(CPad*): it went down in this frame
constexpr char kSigPadHorn[] = "48 89 5C 24 08 57 48 83 EC 20 66 83 79 30 00 0F";
constexpr uintptr_t kFnPadLookLeft = 0x1157bf0;      // bool(CPad*)
constexpr uintptr_t kFnPadLookRight = 0x1157dc0;     // bool(CPad*)
// Siren and horn of every vehicle with a player at the wheel, always by the keys of the first pad.
constexpr uintptr_t kFnSirenAndHorn = 0x13da9e0;     // void(CVehicle*, bool)
constexpr char kSigSirenAndHorn[] = "48 89 5C 24 10 48 89 74 24 18 57 48 83 EC 30";

// What CPlayerPed::ProcessControl leaves behind for the local player: the point the UE side follows, timers.
constexpr uintptr_t kGtFocus[] = {0x110, 0x674, 0x690};  // offsets in UGameterface...
constexpr uintptr_t kGtFocusSize[] = {4, 0x14, 8};       // ...and how many bytes each
constexpr uintptr_t kPlayerTimers[] = {0x572c0d4, 0x572bd54, 0x572bfe0, 0x572bfe8};  // 8 bytes each

// CPlayerPed::ProcessAnimGroups (SA 0x6098f0, DE from 0x1251be0 in chunks), every frame: the player ped gets CJ's walk
// (fat or muscular after the stats) or the walk of what it holds: rocket launcher, bat, chainsaw, two-handed gun,
// jetpack. Only the second player of the two-player mode walks its model's way (a test of the ped type at +0x7e0).
// The first jump goes past the rocket launcher test (to the jetpack), the second from behind the jetpack test to the
// second player's way, with the flags of "test rax, rax" (zero) that "jne" there reads: every player ped walks its
// skin's way then, weapons or not, as in SA-MP without UsePlayerPedAnims.
// The radar's squares and triangles (SA: CRadar::ShowRadarTraceWithHeight, a square of size + 1 in the blip's colour,
// its alpha too). The DE draws them size * 0.05 + 0.95 times as big, so a vehicle's 1 (0161) and a ped's or a place's 3
// (0187, 018A) look alike, and always opaque ([rsp + 0x53] = 0xff). SA-MP's empty vehicles are small and faint
// (0x89A4C440). The colour is RGBA in r11d there.
constexpr uintptr_t kRadarTraceAlpha = 0x11c2945;
constexpr char kSigRadarTraceAlpha[] = "C6 44 24 53 FF";          // mov byte ptr [rsp + 0x53], 0xff
constexpr char kRadarTraceAlphaOwn[] = "\x44\x88\x5C\x24\x53";  // mov byte ptr [rsp + 0x53], r11b
constexpr uintptr_t kRadarTraceSize = 0x11c2973;
// mulss xmm11, [0.05 at 0x4bc8210]; addss xmm11, [0.95 at 0x4bc8a28]
constexpr char kSigRadarTraceSize[] = "F3 44 0F 59 1D 94 58 A0 03 F3 44 0F 58 1D A3 60 A0 03";
// mulss xmm11, [1/3 at 0x3f6ccc0]; a 9-byte nop: size / 3, a ped's 3 stays 1, a vehicle's 1 is a third, as SA-MP's
// tiny squares (SA: a square of size + 1 around one of size)
constexpr char kRadarTraceSizeOwn[] = "\xF3\x44\x0F\x59\x1D\x44\xA3\xDA\x02\x66\x0F\x1F\x84\x00\x00\x00\x00\x00";
// AGTARadar::AddSprite (the radar's actor in rcx): a blip's square or triangle, an icon. rdx its name, r8 the place, r9
// the colour (FColor, BGRA), the 6th argument the size (above: 0x11c2acf). The round radar keeps 50 of them, which its
// widget has pictures for; then the one farthest from the middle of the disc goes, and that middle lies ahead of the
// player. The map of the menu keeps them all.
constexpr uintptr_t kFnRadarSprite = 0xb84ad0;
constexpr uintptr_t kRadarIsMap = 0x5e0;  // uint8 of the actor: it draws the map of the menu now
// CRadar::DrawBlips goes over the blips for the priorities 1, 2 and 3, and SA's DisplayThisBlip says yes to an ordinary
// one each time: SA only drew it over itself. Here every time is another of the 50: a blip on an entity went in three
// times, one on a place twice. Now each once: an entity's jumps go to the test for priority 3 that the spotlights
// have, a place's test is "priority == 2, or 3 for a shop" (lea eax, [rdx + 2]; cmp al, sil; a 6-byte nop).
constexpr uintptr_t kFnDrawBlips = 0x11c1eb0;  // void(bool, bool)
struct RadarOnce {
    const char* name;
    uintptr_t rva;
    const char* signature;
    const char* own;
    size_t size;
};
constexpr RadarOnce kRadarOnce[] = {
    {"radar: entities once", 0x11c2280, "74 35 48 8B 05", "\x74\x2F", 2},
    {"radar: entities once, not in a room", 0x11c2290, "75 25 48 0F BE 03", "\x75\x1F", 2},
    {"radar: entities once, by their picture", 0x11c24a0, "B7 22 1C 01 C9 22 1C 01", "\xB1\x22\x1C\x01", 4},
    {"radar: places once", 0x11c21e5, "40 80 FE 03 41 8B C6 0F 94 C0 3B D0 0F 85 D2 00 00 00",
     "\x8D\x42\x02\x40\x3A\xC6\x66\x0F\x1F\x44\x00\x00", 12},
};
// CRadar::DrawMap (0x11c1790): with CGame::currArea or the player's area not 0 the radar goes to its state 1, which
// takes the pieces of its map away, and with them the whole radar (UUI_Radar's IsActive is "has pieces", 0xb81430). SA
// only leaves the map out in an interior (0x586d1a), the radar and its blips stay. Both jumps to state 1 nopped: the
// radar stays, with the map under the interior.
constexpr uintptr_t kFnDrawMap = 0x11c1790;  // void()
constexpr char kSigDrawMap[] = "48 89 5C 24 10 48 89 74 24 18 4C 89 74 24 20 55 48 8D 6C 24 A9 48 81 EC 90 00 00 00";
// The artificial horizon in the round radar: void(radar actor, texture, float roll, float pitch), asked for at
// 0x11c5b75 for planes and helicopters alike, after the bar of the altitude beside the radar. SA has the bar for both,
// for everybody aboard, and the horizon for planes only (CHud::DrawRadar: IsSubPlane).
constexpr uintptr_t kFnRadarHorizon = 0xb862b0;
constexpr char kSigRadarHorizon[] = "F3 0F 11 5C 24 20 4C 8B DC 55 53 56 41 54 41 55 41 56 41 57 48 8D 6C 24 90 48 81 EC 70 01 00 00";
constexpr uintptr_t kFnClearHorizon = 0xc889c0;  // void(what the horizon is drawn with)
constexpr char kSigClearHorizon[] = "48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18 57 48 83 EC 20 8B B9 98 04 00 00 48 8B E9";
constexpr uintptr_t kRadarHorizon = 0x328;       // of the actor: what the horizon is drawn with
constexpr uintptr_t kRadarInteriorArea = 0x11c1a87;  // jne 0x11c1ad1, after cmp CGame::currArea, 0
constexpr char kSigRadarInteriorArea[] = "75 48";
constexpr uintptr_t kRadarInteriorPed = 0x11c1a9c;  // jne 0x11c1ad1, after cmp [player ped + 0x57], 0
constexpr char kSigRadarInteriorPed[] = "75 33";
// The HUD (0x11b6d87) asks this before it draws the radar at all: outside yes; in an interior only on some missions
// ("heist2" and others), in a vehicle, or with a blip of an entity inside. SA-MP shows the radar in interiors:
// "mov al, 1; ret".
constexpr uintptr_t kFnRadarInInterior = 0x11c56e0;
constexpr char kSigRadarInInterior[] = "48 89 5C 24 10 48 89 74 24 18 57 48 83 EC 20";
constexpr char kSigRadarSprite[] = "40 57 41 54 41 57 48 81 EC C0 00 00 00";
constexpr uintptr_t kGameRadar = 0x128;    // of UGameterface: the radar's actor (AGTARadar)
constexpr uintptr_t kRadarMarks = 0x3e8;   // of the actor: TArray of the round radar's marks, 0x58 bytes each
constexpr uintptr_t kRadarMarkSize = 0x58;
constexpr uintptr_t kRadarMarkWeight = 0x4c;    // float: 1 / (distance from the middle in radii)^2, the least one goes
constexpr uintptr_t kRadarMarkDistance = 0x54;  // float: from the player, in cm; the nearest is drawn last, on top
constexpr int kRadarMostMarks = 50;
// CRadar::DrawCoordBlip (0x11c25f0) hands a mark of "short range" over as one that is not to be seen beyond the disc.
// SA asks that of pictures only: its coloured squares wait at the edge whatever they are (0x586d60), and SA-MP makes
// every one of its own with 04CE, "short range": and dl, 1 -> and dl, 0, where a square is drawn.
constexpr uintptr_t kRadarSquareShort = 0x11c2a3a;
constexpr char kSigRadarSquareShort[] = "80 E2 01 48 8B 88 28 01 00 00";
constexpr char kRadarSquareShortOwn[] = "\x80\xE2\x00";
// The gangs' territories: the overlay puts an area of 0x20 bytes (gangzones.h) for each into a TArray of the radar's
// actor, for the radar (false) and for the map of the menu (true). It does nothing more while the gang wars are off,
// as they are without the story. The actor makes a mesh of them (procedural, a square each) when the list is not the
// one of the frame before, and empties the list.
constexpr uintptr_t kFnTurfOverlay = 0x11c5190;  // void(bool in_menu)
constexpr char kSigTurfOverlay[] = "48 81 EC 18 01 00 00 84 C9 74 18 48 8B 05";
constexpr uintptr_t kFnRadarAreas = 0xb82680;  // bool(AGTARadar*)
constexpr char kSigRadarAreas[] = "40 55 56 41 54 48 8D AC 24 60 FF FF FF 48 81 EC A0 01 00 00 8B 81 08 05 00 00";
constexpr uintptr_t kFnGrowAreas = 0xada910;  // void(TArray*): room for the count it has, elements of 0x20 bytes
constexpr char kSigGrowAreas[] = "48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 20 83 79 0C 00 48 8B D9 48 63 79 08 BA 04 00 00 00";
constexpr uintptr_t kRadarAreas = 0x4f0;         // the TArray
constexpr uintptr_t kRadarAreaPart = 0x310;      // GangComponent, the mesh
constexpr uintptr_t kRadarAreaPaint = 0x368;     // GangMI: MI_GangTerritory, ColorMult 1 1 1 0.6
constexpr uintptr_t kRadarAreaPatterns = 0x370;  // two TArrays of materials for the colour-blind, by gang; [0] = none's
constexpr uintptr_t kRadarAreaLift = 0x2bc;      // float, 0.0025: how much higher each lies than the one before
constexpr uintptr_t kRadarPathPart = 0x320;      // PathComponent, the mesh of the route's line

// The blips (SA: CRadar::ms_RadarTrace), 0x30 bytes each. A script's handle: the counter << 16 | the index.
constexpr uintptr_t kBlips = 0x542a7b0;
constexpr uintptr_t kBlipSize = 0x30;
constexpr int kBlipCount = 250;
constexpr uintptr_t kBlipPlace = 0x08;    // three floats
constexpr uintptr_t kBlipCounter = 0x14;  // uint16
constexpr uintptr_t kBlipFlags = 0x29;
constexpr uint8_t kBlipInUse = 2, kBlipShortRange = 4;
constexpr uintptr_t kBlipKind = 0x2a;       // two bits how it is shown, four bits what it is on
constexpr uint8_t kBlipOwnMark = 0x40;      // ... and this one for the mark the player put on the map

// The way along the roads, a line on the radar and on the map of the menu, at the end of CRadar::DrawBlips. Without a
// mission it goes to the player's own mark only, never to a blip of short range, in a road vehicle outside; it goes
// away 25 m from the mark. The line stays while it begins at the mark and we are less than 10 m off it, else it is
// searched anew, at once: the nodes of the roads on the way are asked for only while the direction is not known (0).
constexpr uintptr_t kFnRoute = 0x11c5d00;  // void()
constexpr char kSigRoute[] = "48 8B C4 55 53 48 8D 68 C8 48 81 EC 28 01 00 00 48 8B 1D";
constexpr uintptr_t kRouteOnFoot = 0x11c63b5;  // je 0x11c63bc, "in no vehicle: no line" -> je 0x11c63df, on with it
constexpr char kSigRouteOnFoot[] = "74 05 45 84 C9 74 23 48 8D 8B E8 05 00 00";
constexpr char kRouteOnFootOwn[] = "\x74\x28";
constexpr uintptr_t kFnClearRoute = 0xb87d40;  // void(AGTARadar*)
constexpr char kSigClearRoute[] = "40 53 48 83 EC 20 48 8B D9 48 81 C1 E8 05 00 00";
constexpr uintptr_t kRadarRoute = 0x5e8;       // of the radar's actor: TArray of points in cm, the mark first
constexpr uintptr_t kRadarRouteOff = 0x5f8;    // float: how far off the line we are, in cm
constexpr uintptr_t kRouteReach = 0x5030d98;   // float, metres: how far the nodes are wanted; 350 without a line
constexpr uintptr_t kRouteDirection = 0x58013a8;  // three floats, to the mark
constexpr uintptr_t kRouteWide = 0x572b29c;       // uint8: twice that far
// The player's mark is put, or put elsewhere: int handle(?, const Vec3* place). Near another blip it takes its place.
constexpr uintptr_t kFnPutMark = 0x11c41e0;
constexpr char kSigPutMark[] = "48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 40 48 8B FA 48 8D 05";
constexpr uintptr_t kFnGroundZ = 0x11918f0;  // CWorld::FindGroundZForCoord: float(float x, float y)
constexpr char kSigGroundZ[] = "4C 8B DC 53 48 81 EC E0 00 00 00 41 0F 29 73 E8";

constexpr uintptr_t kAnimGroupsRocket = 0x1251c18;
constexpr char kSigAnimGroupsRocket[] = "48 85 C0 74 37";  // test rax, rax; je +0x37
constexpr char kAnimGroupsRocketJump[] = "\xEB\x3A\x90";    // jmp 0x1251c54 (the jetpack test); nop
constexpr uintptr_t kAnimGroupsWeapons = 0x1251c6f;
constexpr char kSigAnimGroupsWeapons[] = "8D 47 FB 83 F8 02";  // lea eax, [rdi - 5]; cmp eax, 2
constexpr char kAnimGroupsWeaponsJump[] = "\xEB\x5D\x90";   // jmp 0x1251cce (mov r9d, 0x36; jne; the model's group)

constexpr uintptr_t kFnGetAnimationBlock = 0xff0fa0;  // CAnimManager::GetAnimationBlock(name), null = none

constexpr uintptr_t kFnShopLoad = 0x1101c20;
constexpr char kSigShopLoad[] = "40 53 56 48 83 EC 58 48 8B 05 ?? ?? ?? ?? 48 33 C4 48 89 44 24 48 4C 8D 15 ?? ?? ?? ?? 4C 8B D9";
constexpr uintptr_t kFnShopUnload = 0x1102200;
constexpr char kSigShopUnload[] = "48 83 EC 28 48 63 0D ?? ?? ?? ?? 48 8D 05 ?? ?? ?? ?? C6 05 ?? ?? ?? ?? 00 48 8B 0C C8 E8";
constexpr uintptr_t kShopLoadedName = 0x572b430;

// LaunchWebURL(const FString& address, FString* error): starts the browser that Windows has for such addresses.
constexpr uintptr_t kFnOpenPage = 0x1a93780;
constexpr char kSigOpenPage[] = "4C 8B DC 49 89 53 10 49 89 4B 08 55 53 49 8D 6B A1 48 81 EC C8 00 00 00 49 89 7B E0 B8 00 02 00 00";

}  // namespace sampde::off
