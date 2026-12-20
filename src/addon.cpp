#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include "controller.hpp"
#include "catalog.hpp"

namespace pd {
Controller c{};
catalog::Catalog list{};
void KEROSENE_CALL inspectAll(void*) {
    if (c.mode!=Idle) return c.tell("请先结束自动驾驶");
    if (list.running) return c.tell("正在逐项读取，无需再次点击");
    list.begin(c.now);
}
using Fn = void (KEROSENE_CALL*)(void*);
void KEROSENE_CALL trial(void*) { c.start(true,true); }
void KEROSENE_CALL start(void*) { c.start(); }
void KEROSENE_CALL normal(void*) { c.start(false); }
void KEROSENE_CALL change(void*) { c.change(); }
void KEROSENE_CALL stop(void*) { c.stop("手动结束"); }
void KEROSENE_CALL tick(void*,double dt) {
    c.tick(dt);
    if (c.mode==Idle && list.running) list.advance(c.now);
}
void KEROSENE_CALL effectsOff(void*,const KeroEventV1*) { list.running=false; pairedtrace::reset(); c.paired=false; c.stop(nullptr); }
void KEROSENE_CALL custom(void*,int v) { c.custom=(v!=0); c.edit(); }
void KEROSENE_CALL slowSpeed(void*,int v) { c.kmh[0]=std::clamp(v,10,360); c.edit(); }
void KEROSENE_CALL fastSpeed(void*,int v) { c.kmh[1]=std::clamp(v,10,360); c.edit(); }
void KEROSENE_CALL observe(void*,int v) { pairedtrace::reset(); c.watching=(v!=0); c.paired=false; c.lastObserveError=nullptr;
    if (c.mode==Idle) c.due=c.now;
    log("PD6 observing enabled=%d",int(c.watching)); }
void KEROSENE_CALL status(void*,char* out,U size) {
    if (!out || !size) return;
    if (c.mode==Idle) snprintf(out,size,"%s",c.paired?"搭档驾驶中 · 只读":c.custom?"待命 · 自定义":"待命 · 原版");
    else if (c.mode==Coasting) snprintf(out,size,"松油门交接");
    else if (c.mode==Releasing) snprintf(out,size,"正在交还驾驶权");
    else if (c.mode==Checking) snprintf(out,size,"正在核对任务");
    else snprintf(out,size,"%s %s %s%s %.0f km/h",c.player,kindName(c.kind),c.isCycle()?"骑行适配":c.boatTask() && c.motion.reversing?"倒船中 · ":c.testStep?"试驾":c.overridden?"自定":c.boatTask()?"543 ":c.classRoute() && c.fast?"模式2适配":"原版",c.fast?"加速":"普通",c.issued.speed*3.6f);
}
void KEROSENE_CALL inspect(void*) {
    Scene s{};
    if (auto reason=s.read(true)) return c.tell(reason);
    log("PD5 controlled=%s atWheel=%d passengers=%d seat=%d deck=%d",s.name(),int(s.atWheel()),s.passengers,s.atWheel()?-1:s.passengerSlot,int(s.deck));
    if (!s.driver.valid()) return c.tell("驾驶位无人");
    const auto snap=driveview::sample(s.driver,s.car);
    driveview::report("inspect",s,snap,c.now);
    char msg[220]{};
    char pos[88]{};
    snprintf(pos,sizeof pos,"%s · %s · %s · 乘客 %d",s.name(),kindName(classKind(snap.category,classify(s.model,s.driver))),s.atWheel()?"主驾":s.deck?"甲板":s.passengerSlot==0?"副驾":s.passengerSlot>0?"后排":"乘客",s.passengers);
    if (snap.code) snprintf(msg,sizeof msg,"%s · %s · 读取码 %d",pos,snap.code==10?"无自动驾驶任务":"无法读取",snap.code);
    else if (snap.type()!=taskType && snap.type()!=vesselType) snprintf(msg,sizeof msg,"%s · 任务类型 %u",pos,snap.type());
    else snprintf(msg,sizeof msg,"%s · 任务 %u · 风格 %08X · 目标 %.0f km/h",pos,snap.type(),snap.style,std::bit_cast<float>(snap.speedBits)*3.6f);
    c.tell(msg);
}
struct Key { const char* id; const char* label; U vk; Fn action; };
Key keys[] = {
    {"trial","自动试驾",VK_NUMPAD7,trial},
    {"start","加速出发",VK_NUMPAD1,start},
    {"change","切换普通和加速",VK_NUMPAD9,change},
    {"stop","结束驾驶",VK_NUMPAD3,stop}
};
void KEROSENE_CALL hotkey(void* user,KeroHotkey,U event) {
    if (event==KEROSENE_HOTKEY_DOWN) static_cast<Key*>(user)->action(nullptr);
}
bool setup() {
    for (const auto& binding: id::required) if (!nativeExists(binding.value)) {
        log("PD5 required native unavailable %s",binding.name); return false;
    }
    auto page=api->menu_create(ctx(),"搭档驾驶");
    if (!page || api->register_tick(ctx(),tick,nullptr)!=KEROSENE_OK ||
        api->subscribe(ctx(),KEROSENE_EVENT_EFFECTS_OFF,effectsOff,nullptr)<=0) return false;
    auto row=[page](const char* name,const char* help,Fn f){
        return api->add_action(ctx(),page,name,help,f,nullptr)!=0;
    };
    if (!api->add_info(ctx(),page,"状态","仅限故事自由活动。当前角色坐主驾即可，自动识别载具。公路 482，船只 543。自行车限速试用，飞行与轨道未实测。",status,nullptr) ||
        !row("加速出发","行驶中可用，按住 R3 再按方向右启动。再按一次或碰驾驶控制接管。",start) ||
        !row("普通出发","使用实测的普通风格。先停用其他自动驾驶。",normal) ||
        !row("切换普通和加速","行车中切换。也可用方向右 + 方块（Xbox 为 X）。",change) ||
        !row("结束驾驶","交还驾驶权，车辆可能仍有惯性，请自行制动。",stop) ||
        !api->add_toggle(ctx(),page,"自定义巡航时速","适用于各类载具。自行车自动限制目标，其他载具关闭后恢复原版。",0,custom,nullptr) ||
        !api->add_int(ctx(),page,"加速档时速","自定义开启时生效。车辆实际速度由游戏决定。",288,10,360,1,"%d km/h",fastSpeed,nullptr) ||
        !api->add_int(ctx(),page,"普通档时速","自定义开启时生效。车辆实际速度由游戏决定。",126,10,360,1,"%d km/h",slowSpeed,nullptr) ||
        !row("自动试驾","按车型试用两档，最后保持加速。自行车采用限速起步。",trial) ||
        !row("一次检查全部车型","只读查询本机 327 个车型的类别组与座位原始值。分帧完成，无需逐辆上车。",inspectAll) ||
        !row("检查当前座位与任务","读取车辆任务类型、风格和巡航速度。不会派发任务。",inspect) ||
        !api->add_toggle(ctx(),page,"自动观察搭档","搭档驾驶时只读记录，支持后排及站在同一条船的甲板上。",0,observe,nullptr)) return false;
    for (auto& key:keys) {
        KeroHotkeyDescV1 d{}; d.size=sizeof d; d.id=key.id; d.name=key.label;
        d.mods=KEROSENE_MOD_CTRL; d.key=key.vk;
        if (key.action==start) d.pad=KEROSENE_PAD_RIGHT | KEROSENE_PAD_R3;
        d.flags=KEROSENE_HOTKEY_KEEP_FROM_GAME; d.callback=hotkey; d.user=&key;
        const auto h=api->register_hotkey(ctx(),&d);
        if (h) api->add_hotkey_row(ctx(),page,h);
        else log("PD5 cannot register %s; use the menu",key.id);
    }
    log("PD5 initialized. 0.12.0 ready. Driving starts only by request.");
    return true;
}
} // namespace pd

KEROSENE_ADDON_MANIFEST("local.partnerdrive", "搭档驾驶", "0.12.0", 3);
extern "C" {
KEROSENE_EXPORT int32_t KEROSENE_CALL kerosene_addon_info(KeroseneAddonInfoV1* out) {
    if (!out) return KEROSENE_BAD_ARG;
    out->abi_major=1; out->abi_minor=3; out->flags=0;
    snprintf(out->id,sizeof out->id,"local.partnerdrive");
    snprintf(out->name,sizeof out->name,"搭档驾驶");
    snprintf(out->version,sizeof out->version,"0.12.0");
    return KEROSENE_OK;
}
KEROSENE_EXPORT int32_t KEROSENE_CALL kerosene_addon_init(const KeroseneApiV1* table) {
    using namespace pd;
    if (!table || table->abi_major!=1 || table->abi_minor<3 || !KEROSENE_API_HAS(table,pad_state) ||
        table->kerosene_major!=0 || table->kerosene_minor!=14 || table->kerosene_patch!=0 ||
        table->game_build!=build || getGameVersion()!=build || getHookVersion()!=hook || !gameStoryKnown())
        return KEROSENE_UNSUPPORTED_ABI;
    api=table; c=Controller{}; list=catalog::Catalog{}; driveview::symbols={};
    c.fireQuery=nativeExists(id::IS_PED_SHOOTING); c.driveByQuery=nativeExists(id::IS_PED_DOING_DRIVEBY);
    if (!setup()) { api=nullptr; return KEROSENE_ERROR; }
    return KEROSENE_OK;
}
KEROSENE_EXPORT void KEROSENE_CALL kerosene_addon_shutdown() {
    if (pd::api) pd::c.stop(nullptr);
    pd::pairedtrace::reset();
    pd::api=nullptr;
}
}
