#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include "controller.hpp"

namespace pd {
Controller c{};
using Fn = void (KEROSENE_CALL*)(void*);
void KEROSENE_CALL start(void*) { c.start(); }
void KEROSENE_CALL normal(void*) { c.start(false); }
void KEROSENE_CALL change(void*) { c.change(); }
void KEROSENE_CALL stop(void*) { c.stop("手动结束"); }
void KEROSENE_CALL tick(void*,double dt) { c.tick(dt); }
void KEROSENE_CALL effectsOff(void*,const KeroEventV1*) { c.stop(nullptr); }
void KEROSENE_CALL custom(void*,int v) { c.custom=(v!=0); c.edit(); }
void KEROSENE_CALL slowSpeed(void*,int v) { c.kmh[0]=std::clamp(v,10,360); c.edit(); }
void KEROSENE_CALL fastSpeed(void*,int v) { c.kmh[1]=std::clamp(v,10,360); c.edit(); }
void KEROSENE_CALL autoYield(void*,int v) {
    if (!v) c.traffic.reset(c.now);
    c.traffic.enabled=v!=0;
}
void KEROSENE_CALL crossingYield(void*,int v) {
    if (c.traffic.crossStop && !v) c.traffic.release(c.now,true);
    c.traffic.crossStop=v!=0;
}

void KEROSENE_CALL status(void*,char* out,U size) {
    if (!out || !size) return;
    if (c.mode==Idle) snprintf(out,size,"%s",c.custom?"待命 · 自定义":"待命 · 原版");
    else if (c.mode==Coasting) snprintf(out,size,"松油门交接");
    else if (c.mode==Parking) snprintf(out,size,"到站停车 · 可随时接管");
    else if (c.mode==Releasing) snprintf(out,size,"正在交还驾驶权");
    else if (c.mode==Recovering) snprintf(out,size,"核对中断 · 随时接管");
    else if (c.mode==Checking) snprintf(out,size,"正在接入驾驶");
    else {
        const char* profile=c.approach?"进站减速 · ":c.isCycle()?"骑行适配":c.boatTask() && c.motion.reversing?"倒船中 · ":
            c.overridden?"自定":c.classRoute()?"适配":"原版";
        snprintf(out,size,"%s · %s · %s · %s%s %.1f km/h",c.player,kindName(c.kind),c.channel?"任务导航":"手动路点",profile,
                 c.fast?"加速":"普通",c.issued.speed*3.6f);
    }
}

// Kerosene owns capture, persistence, conflict checks and combo timing. No
// second polling path: changing or clearing a shortcut takes effect immediately.
struct Key { const char* id; const char* label; U vk,mods,pad; Fn action; };
Key keys[] = {
    {"start","加速启动 / 接管",'L',0,KEROSENE_PAD_RB|KEROSENE_PAD_DOWN,start},
    {"normal","普通启动 / 接管",0,0,0,normal},
    {"change","切换普通和加速",VK_NUMPAD9,KEROSENE_MOD_CTRL,KEROSENE_PAD_RIGHT|KEROSENE_PAD_X,change},
    {"stop","结束驾驶",VK_NUMPAD3,KEROSENE_MOD_CTRL,0,stop}
};
void KEROSENE_CALL hotkey(void* user,KeroHotkey,U event) {
    if (user && event==KEROSENE_HOTKEY_DOWN) static_cast<Key*>(user)->action(nullptr);
}
// The Kerosene release number is independent of the addon ABI. The table
// grows at its end within ABI 1.x. Check its size before reading any fields.
bool compatibleHost(const KeroseneApiV1* t) {
    return t && KEROSENE_API_HAS(t,pad_state) &&
        t->abi_major==1 && t->abi_minor>=3 && t->game_build==build &&
        t->register_tick && t->menu_create && t->add_action && t->add_toggle &&
        t->add_int && t->add_link && t->add_info && t->notify && t->subscribe &&
        t->get_state && t->item_set_saved && t->model_key && t->register_hotkey &&
        t->add_hotkey_row && t->key_state && t->pad_state;
}
// Check the loaded bridge once per addon load. A present export may be
// unavailable on this game. Only 1 means usable (0 disabled, -1 absent).
bool compatibleBridge() {
    if (!supportedHookApi(getHookVersion())) return false;
    for (const char* name:{"getHookVersion","getGameVersion","gameStoryKnown",
         "nativeInit","nativePush64","nativeCall","nativeExists","getFlowState",
         "getGameImage","gameFn","memRead"})
        if (getHookFeature(name)!=1) return false;
    return getGameVersion()==build && gameStoryKnown();
}
bool setup() {
    const auto page=api->menu_create(ctx(),"搭档驾驶");
    const auto shortcuts=api->menu_create(ctx(),"自定义按键");
    if (!page || !shortcuts || api->register_tick(ctx(),tick,nullptr)!=KEROSENE_OK ||
        api->subscribe(ctx(),KEROSENE_EVENT_EFFECTS_OFF,effectsOff,nullptr)<=0) return false;
    auto row=[page](const char* name,const char* help,Fn f){
        return api->add_action(ctx(),page,name,help,f,nullptr)!=0;
    };
    auto remember=[](KeroItem h){
        return h && api->item_set_saved(ctx(),h,1)==KEROSENE_OK;
    };
    if (!api->add_info(ctx(),page,"状态","故事任务中也可使用。手动路点优先，否则跟随任务导航。保留原版进场动作，靠近终点后停车。",status,nullptr) ||
        !row("加速出发","使用搭档加速档。行驶中可启动，踩着油门时请在 5 秒内松开。自动停车时也能接管。",start) ||
        !row("普通出发","使用普通档出发。手动标点优先，取消标点可切回任务导航。",normal) ||
        !row("切换普通和加速","行驶中切换。自行车两档都按车速渐进提速。",change) ||
        !row("结束驾驶","刹车、给油或转向也可接管。船只会核对手动操舵任务。接管后仍有惯性，请自行制动。",stop) ||
        !api->add_link(ctx(),page,"自定义按键","选一项后按键盘键或同时按两个手柄键。单按 R1 仍可开火。请避开油门、刹车和转向。",shortcuts) ||
        !remember(api->add_toggle(ctx(),page,"自定义巡航时速","两档设置对所有载具生效，换船前请留意。关闭后恢复对应目标。",0,custom,nullptr)) ||
        !remember(api->add_int(ctx(),page,"加速档时速","启用自定义后生效。自行车上限 21.6 km/h。实际速度由游戏决定。",288,10,360,1,"%d km/h",fastSpeed,nullptr)) ||
        !remember(api->add_int(ctx(),page,"普通档时速","启用自定义后生效。自行车上限 21.6 km/h。实际速度由游戏决定。",126,10,360,1,"%d km/h",slowSpeed,nullptr))) return false;
    if (c.traffic.available &&
        !remember(api->add_toggle(ctx(),page,"智驾自动让行","同向前车按原速靠边，停车时等它自行起步。对向车减速靠右。实际车速由游戏控制。",1,autoYield,nullptr))) return false;
    if (c.traffic.canCross &&
        !remember(api->add_toggle(ctx(),page,"横向来车让行","实验选项。开启智驾自动让行后，请即将横穿路线的车辆短暂停车。默认关闭。",0,crossingYield,nullptr))) return false;
    for (auto& key:keys) {
        KeroHotkeyDescV1 d{}; d.size=sizeof d; d.id=key.id; d.name=key.label;
        d.key=key.vk; d.mods=key.mods; d.pad=key.pad;
        d.flags=KEROSENE_HOTKEY_KEEP_FROM_GAME|KEROSENE_HOTKEY_IN_VEHICLE;
        d.callback=hotkey; d.user=&key;
        const auto h=api->register_hotkey(ctx(),&d);
        if (!h || !api->add_hotkey_row(ctx(),shortcuts,h)) return false;
    }
    return true;
}
} // namespace pd

KEROSENE_ADDON_MANIFEST("local.partnerdrive", "搭档驾驶", "1.3.0-yield.8", 3);
extern "C" {
KEROSENE_EXPORT int32_t KEROSENE_CALL kerosene_addon_info(KeroseneAddonInfoV1* out) {
    if (!out) return KEROSENE_BAD_ARG;
    out->abi_major=1; out->abi_minor=3; out->flags=0;
    snprintf(out->id,sizeof out->id,"local.partnerdrive");
    snprintf(out->name,sizeof out->name,"搭档驾驶");
    snprintf(out->version,sizeof out->version,"1.3.0-yield.8");
    return KEROSENE_OK;
}
KEROSENE_EXPORT int32_t KEROSENE_CALL kerosene_addon_init(const KeroseneApiV1* table) {
    using namespace pd;
    if (!compatibleHost(table) || !compatibleBridge())
        return KEROSENE_UNSUPPORTED_ABI;
    for (const auto& binding:id::required)
        if (!nativeExists(binding.value)) return KEROSENE_ERROR;
    api=table; c=Controller{}; driveview::symbols={};
    c.fireQuery=nativeExists(id::IS_PED_SHOOTING);
    c.traffic.init();
    if (!setup()) { api=nullptr; return KEROSENE_ERROR; }
    return KEROSENE_OK;
}
KEROSENE_EXPORT void KEROSENE_CALL kerosene_addon_shutdown() {
    if (pd::api) pd::c.stop(nullptr);
    pd::api=nullptr;
}
}
