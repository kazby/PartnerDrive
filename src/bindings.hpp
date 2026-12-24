// Subset of the GTA VI NativeDB by ScriptHook VI, CC BY 4.0.
// Derived via ViceHook SDK bundled with ACDevkit/Kerosene v0.14.0-alpha.
// Selected ids only. No writable native address or native id comes from a recording.
// https://github.com/modpapi/scripthook-vi | https://creativecommons.org/licenses/by/4.0/
#pragma once
#include <cstdint>
namespace id {
inline constexpr uint64_t PLAYER_PED_ID = 0x6471F11FF69D8A77ULL;
inline constexpr uint64_t DOES_ENTITY_EXIST = 0xD1F0E9882BD42914ULL;
inline constexpr uint64_t IS_ENTITY_DEAD = 0x18AFB44582A4E077ULL;
inline constexpr uint64_t IS_PED_DEAD_OR_DYING = 0x7736AFC7CCE82124ULL;
inline constexpr uint64_t GET_VEHICLE_PED_IS_USING = 0xE5D157829F6B52FEULL;
inline constexpr uint64_t GET_PED_IN_VEHICLE_SEAT = 0x8F49AC9944BF22DDULL;
inline constexpr uint64_t GET_VEHICLE_NUMBER_OF_PASSENGERS = 0x8832864DA60C0E9AULL;
inline constexpr uint64_t GET_ENTITY_MODEL = 0x6DEF2C9A2589560CULL;
inline constexpr uint64_t VI_GET_PERSISTENT_CHARACTER = 0xCFF4391AEED220A9ULL;
inline constexpr uint64_t _GET_PERSCHAR_PED_INDEX = 0x9351E011CE38F58EULL;
inline constexpr uint64_t IS_WAYPOINT_ACTIVE = 0x3954A11BDFD4E440ULL;
inline constexpr uint64_t _GET_WAYPOINT_COORDS = 0x3C0878C4D64CF2F8ULL;
inline constexpr uint64_t GET_ENTITY_COORDS = 0x6C660BB25792A0F9ULL;
inline constexpr uint64_t GET_ACTIVE_VEHICLE_MISSION_TYPE = 0x1A12B354ACB51459ULL;
inline constexpr uint64_t GET_PLAYER_INDEX = 0x26A8372BB81C7A4FULL;
inline constexpr uint64_t GET_PLAYER_WANTED_LEVEL = 0xF6740262543ACD06ULL;
inline constexpr uint64_t GET_ENTITY_FORWARD_VECTOR = 0xA44F6468DBED263FULL;
inline constexpr uint64_t GET_ENTITY_SPEED = 0x5ACC207E04945AEFULL;
// Provisional names below, mapped on build 1794606036, not official SDK names.
inline constexpr uint64_t VESSEL_543 = 0xB885A724498124A9ULL;
inline constexpr uint64_t VEHICLE_482 = 0xB79C24D385DE0363ULL;
inline constexpr uint64_t HAS_482 = 0xBCC93DCE29E0A883ULL;
inline constexpr uint64_t STATE_482 = 0xC6FC12853E50A12CULL;
inline constexpr uint64_t CLEAR_VEHICLE = 0x7283AAD6EBE439B3ULL;
inline constexpr uint64_t CLEAR_PED_TASKS = 0xE9500D321E10C3EDULL;
inline constexpr uint64_t IS_PED_SHOOTING = 0x32F80E5ECB9E97D7ULL;
inline constexpr uint64_t IS_THIS_MODEL_A_BOAT = 0xA48BC4EA86630383ULL;
inline constexpr uint64_t IS_PED_ON_ANY_BIKE = 0x94C74948338D2A83ULL;
inline constexpr uint64_t START_ENGINE = 0x3465D18749B305EBULL;
// The ViceHook SDK exposes this build's one-vehicle BOOL query without a name.
inline constexpr uint64_t ENGINE_RUNNING = 0xD33613CFE552CF8AULL;
// Vehicle model predicates for the current vehicle. MODEL_* labels are local.
inline constexpr uint64_t IS_THIS_MODEL_A_TRAIN = 0x3E120E8B03F73707ULL;
inline constexpr uint64_t MODEL_CLASS0 = 0x53852E42645E00E9ULL;
inline constexpr uint64_t MODEL_CLASS1 = 0x535078529427C5E3ULL;
inline constexpr uint64_t MODEL_CLASS2 = 0xEAFCEB0E8164EABFULL;
inline constexpr uint64_t MODEL_CLASS5 = 0x6241EB3F464A92E9ULL;
inline constexpr uint64_t MODEL_TWO_WHEEL = 0xDEDA33888CCE42E0ULL;
inline constexpr uint64_t MODEL_CYCLE = 0xD7CA5AE9D45F5198ULL;
inline constexpr uint64_t IS_PLAYER_SWITCH_IN_PROGRESS = 0xAD6886E212DF34E0ULL;
inline constexpr uint64_t IS_SCREEN_FADED_OUT = 0x20D007B80AB8D37FULL;
inline constexpr uint64_t GET_GPS_BLIP_ROUTE_FOUND = 0x41605FF979625534ULL;
inline constexpr uint64_t GET_GPS_BLIP_ROUTE_LENGTH = 0x0A37557A444BA3C3ULL;
inline constexpr uint64_t SET_VEHICLE_FORWARD_SPEED = 0x60ED09180606D50BULL;
inline constexpr uint64_t IS_ENTITY_IN_AIR = 0xB68DFF497791C813ULL;
inline constexpr uint64_t SET_DRIVE_TASK_CRUISE_SPEED = 0x82CE26F7A3647B42ULL;
// Optional. Checked against Kerosene v0.14.2-alpha and ViceHook v0.28.1.
inline constexpr uint64_t GET_PED_NEARBY_VEHICLES = 0x05DEF27D30079634ULL;
inline constexpr uint64_t GET_ENTITY_POPULATION_TYPE = 0x492847A4521D779DULL;
inline constexpr uint64_t IS_ENTITY_A_VEHICLE = 0xA03313B33C26950BULL;
inline constexpr uint64_t IS_ENTITY_A_PED = 0xD225B15A307E896EULL;
inline constexpr uint64_t IS_PED_A_PLAYER = 0x73934974EDACB3CBULL;
inline constexpr uint64_t TASK_VEHICLE_DRIVE_STRAIGHT_TO_POINT = 0x69A0F5D6F7600D04ULL;
inline constexpr uint64_t TASK_VEHICLE_DRIVE_WANDER = 0x62CC82FFB7FEBD6AULL;
inline constexpr uint64_t TASK_VEHICLE_TEMP_ACTION = 0x4CC61ED63BD62311ULL;
struct Binding { uint64_t value; const char* name; };
inline constexpr Binding required[] = {
    {IS_PLAYER_SWITCH_IN_PROGRESS,"IS_PLAYER_SWITCH_IN_PROGRESS"},
    {IS_SCREEN_FADED_OUT,"IS_SCREEN_FADED_OUT"},
    {PLAYER_PED_ID, "PLAYER_PED_ID"},
    {DOES_ENTITY_EXIST, "DOES_ENTITY_EXIST"},
    {IS_ENTITY_DEAD, "IS_ENTITY_DEAD"},
    {IS_PED_DEAD_OR_DYING, "IS_PED_DEAD_OR_DYING"},
    {GET_VEHICLE_PED_IS_USING, "GET_VEHICLE_PED_IS_USING"},
    {GET_PED_IN_VEHICLE_SEAT, "GET_PED_IN_VEHICLE_SEAT"},
    {GET_VEHICLE_NUMBER_OF_PASSENGERS, "GET_VEHICLE_NUMBER_OF_PASSENGERS"},
    {GET_ENTITY_MODEL, "GET_ENTITY_MODEL"},
    {VI_GET_PERSISTENT_CHARACTER, "VI_GET_PERSISTENT_CHARACTER"},
    {_GET_PERSCHAR_PED_INDEX, "_GET_PERSCHAR_PED_INDEX"},
    {IS_WAYPOINT_ACTIVE, "IS_WAYPOINT_ACTIVE"},
    {_GET_WAYPOINT_COORDS, "_GET_WAYPOINT_COORDS"},
    {GET_ENTITY_COORDS, "GET_ENTITY_COORDS"},
    {GET_ACTIVE_VEHICLE_MISSION_TYPE, "GET_ACTIVE_VEHICLE_MISSION_TYPE"},
    {GET_PLAYER_INDEX, "GET_PLAYER_INDEX"},
    {GET_PLAYER_WANTED_LEVEL, "GET_PLAYER_WANTED_LEVEL"},
    {GET_ENTITY_SPEED, "GET_ENTITY_SPEED"},
    {VEHICLE_482,"VEHICLE_482"}, {CLEAR_VEHICLE,"CLEAR_VEHICLE"},
    {HAS_482, "HAS_482"}, {STATE_482, "STATE_482"},
};
} // namespace id

// Model-name exceptions only avoid asking the game to start propulsion on a
// float, kayak or other non-powered craft. Names never authorize a task.
namespace cars {
inline constexpr const char* otherWater[] = {"inflatableflamingo", "inflatabletowring", "kayak", "flatdeck", "marquis"};
}
