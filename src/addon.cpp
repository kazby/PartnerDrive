#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include "controller.hpp"

namespace pd {
Controller c{};
using Fn = void (KEROSENE_CALL*)(void*);
void KEROSENE_CALL arm(void*) { c.arm(); }
void KEROSENE_CALL confirm(void*) { c.confirm(); }
void KEROSENE_CALL observe(void*) { c.observe(); }
void KEROSENE_CALL prepare(void*) { c.prepare(); }
void KEROSENE_CALL mark(void*) { c.mark(); }
void KEROSENE_CALL start(void*) { c.start(); }
void KEROSENE_CALL change(void*) { c.change(); }
void KEROSENE_CALL stop(void*) { c.stop("已停止"); }
void KEROSENE_CALL save(void*) { c.disk(true); }
void KEROSENE_CALL load(void*) { c.disk(false); }
void KEROSENE_CALL tick(void*,double dt) { c.tick(dt); }
void KEROSENE_CALL effectsOff(void*,const KeroEventV1*) { c.stop(nullptr); }
void KEROSENE_CALL status(void*,char* out,U size) {
    if (!out || !size) return;
    const char* text = "待采样";
    if (c.mode==Auto) text=c.autoValid?"自动采样":"自动观察";
    else if (c.mode==Observing) text="仅观察";
    else if (c.mode==Waiting) text="等待副驾";
    else if (c.mode==Ready) text=c.phase%2?"请标记减速":"请标记加速";
    else if (c.mode==Window) text=c.phase%2?"请下达减速":"请下达加速";
    else if (c.mode==Starting) text="等待 GPS";
    else if (c.mode==Driving) text=c.fast?"单人加速":"单人普通";
    else if (c.pendingProof) text="等待确认顺序";
    else if (c.have) text="已载入样本";
    snprintf(out,size,"%s",text);
}
void KEROSENE_CALL inspect(void*) {
    Scene s{};
    const char* reason=s.read(true);
    // Seat preflight does not need the flow heap walk. Check it at activation.
    const bool story=gameStoryKnown();
    const bool road=roadCar(s.model);
    log("PD1 inspect storyBuild=%d road=%d meDriver=%d mePassenger=%d otherDriver=%d otherPassenger=%d n=%d mission=%u model=%016llX waypoint=%d",
        int(story),int(road),int(s.me.valid() && s.me==s.driver),int(s.me.valid() && s.me==s.front),
        int(s.other.valid() && s.other==s.driver),int(s.other.valid() && s.other==s.front),
        s.passengers,s.mission,s.model,invoke<BOOL>(id::IS_WAYPOINT_ACTIVE));
    if (s.pair()) log("PD1 solePassenger physical_index=%d",s.passengerSlot);
    if (reason) return c.tell(reason);
    if (s.driver.valid() && (s.solo() || s.pair())) c.reader.report(s,c.now,c.padMarks,true);
    char msg[160]{};
    snprintf(msg,sizeof msg,"%s · %s · %s · 任务 %u",invoke<BOOL>(id::IS_WAYPOINT_ACTIVE)?"有路点":"无路点",road?"公路车":"车型待确认",
             s.pair()?(s.me==s.front?(s.passengerSlot==0?"双人副驾":"双人后排"):"双人主驾"):(s.solo()?"单人驾驶位":"座位待确认"),s.mission);
    c.tell(msg);
}
void KEROSENE_CALL details(void*) {
    if (*c.status) api->notify(ctx(),c.status);
    if (c.have) {
        char detail[184]{};
        snprintf(detail,sizeof detail,"车型 %016llX · 普通 %08X / 加速 %08X",
                 c.saved.car,c.saved.edge[1].style(),c.saved.edge[0].style());
        api->notify(ctx(),detail);
    }
}
struct Key { const char* id; const char* label; U vk; Fn action; };
Key keys[] = {
    {"mark","标记原版指令",VK_NUMPAD7,mark},
    {"start","单人搭档驾驶",VK_NUMPAD1,start},
    {"change","切换普通和加速",VK_NUMPAD9,change},
    {"stop","停止驾驶或采样",VK_NUMPAD3,stop}
};
void KEROSENE_CALL hotkey(void* user,KeroHotkey,U event) {
    if (event==KEROSENE_HOTKEY_DOWN) static_cast<Key*>(user)->action(nullptr);
}
bool setup() {
    for (const auto& binding: id::required) if (!nativeExists(binding.value)) {
        log("PD1 required native unavailable %s",binding.name); return false;
    }
    auto page=api->menu_create(ctx(),"搭档驾驶实验");
    if (!page || api->register_tick(ctx(),tick,nullptr)!=KEROSENE_OK ||
        api->subscribe(ctx(),KEROSENE_EVENT_EFFECTS_OFF,effectsOff,nullptr)<=0) return false;
    auto row=[page](const char* name,const char* help,Fn f){
        return api->add_action(ctx(),page,name,help,f,nullptr)!=0;
    };
    if (!api->add_info(ctx(),page,"状态","离线自由活动。只接受真实搭档的两轮配对记录。",status,nullptr) ||
        !row("检查当前座位与任务","只读取当前主角、车辆、座位和任务号。不会开始驾驶或采样。",inspect) ||
        !row("停止驾驶或采样","仅在仍持有同车、同司机的驾驶任务时交还控制。",stop) ||
        !row("单人加速出发","同车型，主角独坐驾驶位，设好路点并先停用其他自动驾驶。",start) ||
        !row("切换普通和加速","将已核对的原版减速或加速指令应用于本次驾驶。",change) ||
        !row("自动采样","搭档普通驾驶，你坐副驾或后排。用原版加减加减，间隔 4 秒。",arm) ||
        !row("确认加减加减顺序","只在刚才确实选择了原版加速、减速、加速、减速时确认。不会发车。",confirm) ||
        !row("仅观察原版调用","副驾指令或单人对照。不限任务类型，记录 45 秒，不会解锁驾驶。",observe) ||
        !row("准备原版采样","两位主角坐前排。先准备，再从司机切到副驾。保持普通档。",prepare) ||
        !row("标记下一条指令","先标记，再按提示使用原版加速、减速。重复两轮。",mark) ||
        !row("保存本车样本","只新建 .\\PartnerDriveData 中的车型文件，不覆盖。",save) ||
        !row("读取本车样本","坐进同款车后手动读取，读取不会启动车辆。",load) ||
        !row("上次提示和样本信息","显示最近一次提示和两档实测标志。",details)) return false;
    for (auto& key:keys) {
        KeroHotkeyDescV1 d{}; d.size=sizeof d; d.id=key.id; d.name=key.label;
        d.mods=KEROSENE_MOD_CTRL; d.key=key.vk;
        d.flags=KEROSENE_HOTKEY_KEEP_FROM_GAME; d.callback=hotkey; d.user=&key;
        const auto h=api->register_hotkey(ctx(),&d);
        if (h) api->add_hotkey_row(ctx(),page,h);
        else log("PD1 cannot register %s; use the menu",key.id);
    }
    log("PD1 initialized. Waiting up to 120s for paired passenger including rear seats. No auto-start of driving.");
    return true;
}
} // namespace pd

KEROSENE_ADDON_MANIFEST("local.partnerdrive", "搭档驾驶实验", "0.3.0", 3);
extern "C" {
KEROSENE_EXPORT int32_t KEROSENE_CALL kerosene_addon_info(KeroseneAddonInfoV1* out) {
    if (!out) return KEROSENE_BAD_ARG;
    out->abi_major=1; out->abi_minor=3; out->flags=0;
    snprintf(out->id,sizeof out->id,"local.partnerdrive");
    snprintf(out->name,sizeof out->name,"搭档驾驶实验");
    snprintf(out->version,sizeof out->version,"0.3.0");
    return KEROSENE_OK;
}
KEROSENE_EXPORT int32_t KEROSENE_CALL kerosene_addon_init(const KeroseneApiV1* table) {
    using namespace pd;
    if (!table || table->abi_major!=1 || table->abi_minor<3 || !KEROSENE_API_HAS(table,pad_state) ||
        table->kerosene_major!=0 || table->kerosene_minor!=14 || table->kerosene_patch!=0 ||
        table->game_build!=build || getGameVersion()!=build || getHookVersion()!=hook || !gameStoryKnown())
        return KEROSENE_UNSUPPORTED_ABI;
    api=table; c=Controller{}; observer.close(); observer.clock=0;
    if (!setup()) { api=nullptr; return KEROSENE_ERROR; }
    return KEROSENE_OK;
}
KEROSENE_EXPORT void KEROSENE_CALL kerosene_addon_shutdown() {
    if (pd::api) pd::c.stop(nullptr);
    pd::observer.close(); pd::api=nullptr;
}
}
