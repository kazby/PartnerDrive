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
inline constexpr uint64_t CLEAR_PED_TASKS = 0xE9500D321E10C3EDULL;
inline constexpr uint64_t GET_ENTITY_SPEED = 0x5ACC207E04945AEFULL;
inline constexpr uint64_t TASK_VEHICLE_DRIVE_WANDER = 0x62CC82FFB7FEBD6AULL;
inline constexpr uint64_t SET_DRIVE_TASK_DRIVING_STYLE = 0x827750982531E41CULL;
inline constexpr uint64_t SET_DRIVE_TASK_CRUISE_SPEED = 0x82CE26F7A3647B42ULL;
inline constexpr uint64_t SET_DRIVE_TASK_MAX_CRUISE_SPEED = 0x460F48B9BFB5A556ULL;
inline constexpr uint64_t SET_DRIVER_ABILITY = 0xFBD03A3C4E6A0057ULL;
inline constexpr uint64_t SET_DRIVER_AGGRESSIVENESS = 0x35EFB1C358CE09F7ULL;
inline constexpr uint64_t SET_DRIVER_RACING_MODIFIER = 0xF15B4D68212A50A5ULL;
inline constexpr uint64_t TASK_VEHICLE_DRIVE_TO_COORD = 0x9A6288581D5D55D0ULL;
inline constexpr uint64_t TASK_VEHICLE_DRIVE_TO_DESTINATION = 0xEBCABA7C80DBE5F2ULL;
inline constexpr uint64_t TASK_VEHICLE_DRIVE_STRAIGHT_TO_POINT = 0x69A0F5D6F7600D04ULL;
inline constexpr uint64_t TASK_VEHICLE_MISSION = 0x10C943219A6BD81FULL;
inline constexpr uint64_t TASK_VEHICLE_MISSION_COORS_TARGET = 0x88CE073C0F50DF55ULL;
inline constexpr uint64_t TASK_VEHICLE_MISSION_PED_TARGET = 0x0EA29A856BABAD72ULL;
inline constexpr uint64_t TASK_VEHICLE_CHASE = 0xFC9C4CACC3F7571CULL;
inline constexpr uint64_t TASK_VEHICLE_ESCORT = 0xA0CFDBFFF0591B48ULL;
inline constexpr uint64_t TASK_VEHICLE_FOLLOW = 0xF9D91C4903ABA560ULL;
inline constexpr uint64_t TASK_VEHICLE_TEMP_ACTION = 0x4CC61ED63BD62311ULL;
inline constexpr uint64_t _TASK_VEHICLE_DRIVE_TO_COORD_2 = 0x04EFA25D0FEF70FEULL;
inline constexpr uint64_t _TASK_VEHICLE_DRIVE_TO_DESTINATION_2 = 0x2C331D45C6EF8C46ULL;
inline constexpr uint64_t _TASK_VEHICLE_DRIVE_TO_POINT_2 = 0xE17418369ADB5767ULL;
inline constexpr uint64_t CLEAR_PED_TASKS_IMMEDIATELY = 0x834CDF67555CB075ULL;
struct Binding { uint64_t value; const char* name; };
inline constexpr Binding required[] = {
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
    {CLEAR_PED_TASKS, "CLEAR_PED_TASKS"},
    {GET_ENTITY_SPEED, "GET_ENTITY_SPEED"},
};
// First four are the only recordable instructions. Others detect contamination.
inline constexpr Binding observed[] = {
    {TASK_VEHICLE_DRIVE_WANDER, "TASK_VEHICLE_DRIVE_WANDER"},
    {SET_DRIVE_TASK_DRIVING_STYLE, "SET_DRIVE_TASK_DRIVING_STYLE"},
    {SET_DRIVE_TASK_CRUISE_SPEED, "SET_DRIVE_TASK_CRUISE_SPEED"},
    {SET_DRIVE_TASK_MAX_CRUISE_SPEED, "SET_DRIVE_TASK_MAX_CRUISE_SPEED"},
    {SET_DRIVER_ABILITY, "SET_DRIVER_ABILITY"},
    {SET_DRIVER_AGGRESSIVENESS, "SET_DRIVER_AGGRESSIVENESS"},
    {SET_DRIVER_RACING_MODIFIER, "SET_DRIVER_RACING_MODIFIER"},
    {TASK_VEHICLE_DRIVE_TO_COORD, "TASK_VEHICLE_DRIVE_TO_COORD"},
    {TASK_VEHICLE_DRIVE_TO_DESTINATION, "TASK_VEHICLE_DRIVE_TO_DESTINATION"},
    {TASK_VEHICLE_DRIVE_STRAIGHT_TO_POINT, "TASK_VEHICLE_DRIVE_STRAIGHT_TO_POINT"},
    {TASK_VEHICLE_MISSION, "TASK_VEHICLE_MISSION"},
    {TASK_VEHICLE_MISSION_COORS_TARGET, "TASK_VEHICLE_MISSION_COORS_TARGET"},
    {TASK_VEHICLE_MISSION_PED_TARGET, "TASK_VEHICLE_MISSION_PED_TARGET"},
    {TASK_VEHICLE_CHASE, "TASK_VEHICLE_CHASE"},
    {TASK_VEHICLE_ESCORT, "TASK_VEHICLE_ESCORT"},
    {TASK_VEHICLE_FOLLOW, "TASK_VEHICLE_FOLLOW"},
    {TASK_VEHICLE_TEMP_ACTION, "TASK_VEHICLE_TEMP_ACTION"},
    {_TASK_VEHICLE_DRIVE_TO_COORD_2, "_TASK_VEHICLE_DRIVE_TO_COORD_2"},
    {_TASK_VEHICLE_DRIVE_TO_DESTINATION_2, "_TASK_VEHICLE_DRIVE_TO_DESTINATION_2"},
    {_TASK_VEHICLE_DRIVE_TO_POINT_2, "_TASK_VEHICLE_DRIVE_TO_POINT_2"},
    {CLEAR_PED_TASKS, "CLEAR_PED_TASKS"},
    {CLEAR_PED_TASKS_IMMEDIATELY, "CLEAR_PED_TASKS_IMMEDIATELY"},
};
} // namespace id

// Passenger cars from Kerosene data/vehicles.txt (MIT). Filter out mixed categories.
namespace cars {
inline constexpr const char* names[] = {
    "emerus", "furia", "tempesta", "thrax", "vitello", "zorrusso", "banshee",
    "carbonizzare", "comet7", "cometretro", "coquette", "coquette4", "elegy", "growler",
    "italirsx", "jugular", "neon", "cheetah2", "coquette2", "devanity", "impaler6",
    "infernus2", "lasso", "mambagt", "manana", "parkland", "sentinelclassic2", "stanier55",
    "sungrazer", "woodland", "wymankitcar", "buccaneer", "chino", "deviant", "dominator",
    "dominator9", "dominatorclassic", "gauntlet4", "gauntlet5", "phoenix", "ruiner", "stallion",
    "transgressor", "tulip", "tulip2", "vamos", "akane", "animus", "arcturus",
    "asterope2", "blista2", "bogan", "buffalo", "buffalo6", "chavosxs", "cypher",
    "dominator7", "drafter", "emperor", "feroci", "fr36", "futo", "greta",
    "grouse", "hermes", "hustler", "impaler5", "intruder", "jubilee", "lowline",
    "meritlx", "paragon", "penumbra", "penumbraff", "pmp700", "primo", "raiden",
    "schafter3", "schafters", "schutzen", "slamvan", "stanier", "stanierg2", "sugoi",
    "sultan", "tailgater2", "vectre", "vigero3", "vstr", "willard", "windsor2",
    "zion2", "aleutian", "allander", "astron", "baller2", "baller8", "bison",
    "bison1800", "bison3800", "bison900", "bobcatxl", "caracara4x4", "cavalcade3", "contender",
    "crawler", "declasse500", "dorado", "dubsta", "ganado", "granger", "granger3600lx",
    "gresleyxt", "hellion", "kamacho", "landstalker2", "montagne", "montagnepu", "montagnexl",
    "picador", "rancher", "rebel", "reblagts", "reclaimer", "reclaimerclassic", "riata",
    "riataclassic", "sandking_4dr", "sandkingxt", "toros", "walton", "xls", "yosemite",
    "yosemite1500", "airbus", "boxville", "burrito", "bus2", "bus2_dmg", "bus2_frag",
    "coach", "journey", "minivan", "moocher", "rentalbus", "rumpo", "shifter",
    "shuttle", "speedo", "spritz", "taco", "trotter", "vivanite", "voyager",
    "youga2", "yougaxl",
};
inline constexpr uint64_t special[] = {0x96F79E5E3405B7E9ULL, 0xC5DFEB180225A12AULL};
}
