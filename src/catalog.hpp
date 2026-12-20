// Game 1.0.2.1. Names deduplicated from Kerosene v0.14.0-alpha, data/vehicles.txt (MIT).
// Checks use the public SDK only. No model loading, no vehicle lookup by pool or spawn.
// Unnamed boolean predicates are mapped from the selected build's model lookup
// and comparisons. A set of classes is reported as a set, never as an exact class.
#pragma once
#include "host.hpp"
namespace pd::catalog {
inline constexpr const char* models[]={
    "emerus", "furia", "tempesta", "thrax", "vitello", "zorrusso",
    "coquette4", "banshee", "carbonizzare", "comet7", "cometretro", "coquette",
    "elegy", "growler", "italirsx", "jugular", "neon", "cheetah2",
    "coquette2", "devanity", "impaler6", "infernus2", "lasso", "mambagt",
    "manana", "parkland", "sentinelclassic2", "stanier55", "sungrazer", "woodland",
    "wymankitcar", "buccaneer", "chino", "deviant", "dominator", "dominator9",
    "dominatorclassic", "gauntlet4", "gauntlet5", "phoenix", "ruiner", "stallion",
    "transgressor", "tulip", "tulip2", "vamos", "akane", "animus",
    "arcturus", "asterope2", "blista2", "bogan", "buffalo", "buffalo6",
    "chavosxs", "cypher", "dominator7", "drafter", "emperor", "feroci",
    "fr36", "futo", "greta", "grouse", "hermes", "hustler",
    "impaler5", "intruder", "jubilee", "lowline", "meritlx", "paragon",
    "penumbra", "penumbraff", "pmp700", "primo", "raiden", "schafter3",
    "schafters", "schutzen", "slamvan", "stanier", "stanierg2", "sugoi",
    "sultan", "tailgater2", "vectre", "vigero3", "vstr", "willard",
    "windsor2", "zion2", "aleutian", "allander", "astron", "baller2",
    "baller8", "bison", "bison1800", "bison3800", "bison900", "bobcatxl",
    "caracara4x4", "cavalcade3", "contender", "crawler", "declasse500", "dorado",
    "dubsta", "ganado", "granger", "granger3600lx", "gresleyxt", "hellion",
    "kamacho", "landstalker2", "montagne", "montagnepu", "montagnexl", "picador",
    "rancher", "rebel", "reblagts", "reclaimer", "reclaimerclassic", "riata",
    "riataclassic", "sandking_4dr", "sandkingxt", "toros", "walton", "xls",
    "yosemite", "yosemite1500", "bandito", "bfinjection4", "bison4", "blast",
    "blazer4", "dominatorbuggy", "marshall", "mesa", "outlaw", "swamp",
    "verus", "wastelander", "alvinov1", "aphid", "avarus", "bmx",
    "carbonrs", "cliffhanger", "cruiser", "crusher", "double", "eboost",
    "enduro", "erode", "esskey", "fcr", "lectro", "lombike",
    "manchez", "mobilityscooter", "nightblade2", "nimbe", "pulsebike", "ragno",
    "sanchez", "scorcher", "sfb1000", "sovereign107", "tribike", "wheelchair",
    "zombieb", "ambulance", "ambulance2", "apc", "brigade", "cargobob",
    "coastguard", "crake", "firetruk2", "lazer", "patriot3", "polmav",
    "rhino", "ridgway", "riot", "stockade", "valkyrie", "buzzard",
    "maverick", "seasparrow", "supervolito", "swift", "volatus", "216cstreamer",
    "dodo", "duster", "duster2", "dzy200", "dzy80", "jet",
    "jet2", "mallard", "mammatus", "nimbus", "shamal", "airgator",
    "azure", "blade500", "bombora", "calder", "clarion", "cretacean",
    "dibnah", "dinghy", "flatdeck", "fortune", "hemming", "inflatableflamingo",
    "inflatabletowring", "kayak", "lurepredator", "marquis", "nepa", "pontoon",
    "rhode", "seacab", "seaenchantress", "seashark", "sedna", "shasa",
    "skivvy", "speeder700gt", "squalo", "tao", "torlan", "yakuruna",
    "airtug", "baletrailer", "benson", "biff", "bulldozer", "caddy",
    "caddy2", "crane", "digger", "dump", "forklift", "furrowtc2350",
    "golfcarthotrod", "graintrailer", "guardiantx2", "hauler", "iota", "mb210",
    "muckspreader", "mule", "packer", "phantom3", "ripley", "rubble",
    "sprayer", "spreader", "telehandler", "tiptruck", "towtruck", "tractor2",
    "airbus", "boxville", "burrito", "bus2", "bus2_dmg", "bus2_frag",
    "coach", "journey", "minivan", "moocher", "rentalbus", "rumpo",
    "shifter", "shuttle", "speedo", "spritz", "taco", "trotter",
    "vivanite", "voyager", "youga2", "yougaxl", "airmule", "freight",
    "freightcar", "freightgrain", "freighttrailer", "metromule", "metrotrain2", "quadtrailer",
    "tankercar", "traileradvert", "trailerbaggage1", "trailerbaggage2", "trailerboats1", "trailerboats2",
    "trailerboats3", "trailerboats4", "trailerboats5", "trailerbox", "trailercar", "trailerfood",
    "trailerfuel", "trailergenerator", "trailergooseneck", "trailerjetfuel", "trailerlivestock", "trailermotorbike",
    "trailers", "trailersmall", "trailersmoker", "trailertip", "traileruld1", "traileruld2",
    "trailerwyman", "train", "traincar2",
};
constexpr U total=sizeof(models)/sizeof(*models);
static_assert(total==327);
struct Probe { Q id; U bit; };
constexpr Probe probes[]={
    {id::MODEL_CLASS0,1u}, {id::MODEL_CLASS1,2u}, {id::MODEL_CLASS2,4u},
    {id::MODEL_CLASS5,8u}, {id::MODEL_TWO_WHEEL,16u}, {id::MODEL_CYCLE,32u},
    {id::IS_THIS_MODEL_A_BOAT,64u}, {id::IS_THIS_MODEL_A_TRAIN,128u}
};
inline const char* group(U hit) {
    switch(hit) {
    case 1: return "0";
    case 2: return "1";
    case 4: return "2";
    case 8: return "5";
    case 16: return "7";
    case 48: return "8";
    case 64: return "9-11";
    case 128: return "12-13";
    default: return "?";
    }
}
struct Catalog {
    bool running{};
    char block[16*22+1]{};
    U next{},validVehicles{},missing{},known{},wantedSince{};
    void begin(U now) {
        *this={}; running=true; wantedSince=now;
        for(auto q:probes) if (!nativeExists(q.id)) missing|=q.bit;
        if (!nativeExists(id::MODEL_VALID) || !nativeExists(id::MODEL_VEHICLE)) {
            running=false; api->notify(ctx(),"无法查询车型"); return;
        }
        log("PD9 catalog begin count=%u missing=%02X build=%u",total,missing,build);
        api->notify(ctx(),"只读核对 327 个车型 · 无需换车");
    }
    void advance(U now) {
        if (!running) return;
        if (now-wantedSince>120000u) {
            log("PD9 catalog timeout next=%u",next); running=false; return;
        }
        const bool seats=nativeExists(id::MODEL_SEATS);
        // Keep work below the UI frame budget. No repeated work when the list ends.
        const U end=std::min(total,next+4u);
        while(next<end) {
            const auto name=models[next]; const auto key=api->model_key(ctx(),name);
            const bool valid=key && invoke<BOOL>(id::MODEL_VALID,key);
            const bool veh=valid && invoke<BOOL>(id::MODEL_VEHICLE,key);
            U hit{}; int places=-1;
            if (veh) {
                ++validVehicles;
                if (seats) places=invoke<int>(id::MODEL_SEATS,key);
                for (auto q:probes) if (!(missing&q.bit) && invoke<BOOL>(q.id,key)) hit|=q.bit;
            }
            const char* g=(missing && (hit==16 || hit==32))?"?":group(hit);
            if (*g!='?') ++known;
            // Kerosene defaults to 40 log lines / 10 s and clips text at 400.
            // Each 22 hex digits: model key(16), valid|vehicle(1), group mask(2),
            // raw seat query(3, FFF means unavailable). Output has no entity ids.
            const auto offset=next%16;
            const U rawPlaces=(places<0 || places>=4095)?4095u:U(places);
            snprintf(block+22*offset,sizeof(block)-22*offset,"%016llX%1X%02X%03X",
                key,U(valid)+2u*U(veh),hit,rawPlaces);
            ++next;
            if (offset==15 || next==total)
                log("PD9 block first=%u n=%u data=%s",next-offset-1,offset+1,block);
        }
        if (next==total) {
            running=false;
            log("PD9 catalog end count=%u valid=%u classified=%u",total,validVehicles,known);
            char buf[160]{};
            snprintf(buf,sizeof buf,"已核对 %u 个车型 · 有效 %u · 可判别类别组 %u",total,validVehicles,known);
            api->notify(ctx(),buf);
        }
    }
};
} // namespace pd::catalog
