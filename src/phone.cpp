#include <vise.h>
#include "menu.h"

extern "C" {
using Selection = void (*)(const char*, const char*, void*);
int phoneAppAdd(uint32_t, uint64_t);
int phoneAppRemove(uint32_t);
uint32_t phoneFocusedApp();
int phoneScreenOpen();
int phoneScreenShow(int);
int eventSubscribe(void*, const char*, Selection, void*);
int eventUnsubscribe(int);
int layerBegin(int);
void layerEnd();
void layerFree(int);
void drawRect(float, float, float, float, uint32_t);
void drawText(const char*, float, float, float, uint32_t, int);
int keyIsDown(int);
int holdGamePad(void*, const char*, uint32_t);
}

namespace sunshine {
constexpr uint32_t appId(const char* s) {
    uint32_t id=2166136261u;
    while (*s) id=(id^uint8_t(*s++))*16777619u;
    return id;
}
constexpr uint32_t tile=appId("rgvi_sunshine");
constexpr uint64_t stockIcon=0x7F76BAFA77B67264ull;
constexpr uint32_t ink=0xF7FAFCFF, accent=0xFFC164FF, pale=0xB0D5DEFF;
const vise_host_api_v1* api;
vise_handle_t tickHandle, events[3];
int subscription, nameLayer, pageLayer, shown, previous;
bool registered, selected, active, announce, dirty, closing;
double retry, timeout, refresh;
int sequence=12000, pending, target;
Act operationSent;

template<size_t N> constexpr vise_str_view_t str(const char (&s)[N]) { return {s,N-1}; }
template<size_t N> void log(const char (&s)[N]) { api->log(api->ctx,VISE_LOG_INFO,str(s)); }

void fail(const char* what) {
    locked=true; ready=false; pending=0; asking=false; dirty=true;
    notice.set(what);
}
void request(Act action, int k=0) {
    if (pending || locked || !operation(action)) return;
    resetBatch();
    if (++sequence>990000) sequence=12001;
    pending=sequence; target=k; operationSent=action; timeout=5;
    Text<256> msg{};
    msg.append("{\"id\":"); msg.number(pending);
    msg.append(",\"app\":\"sunshine\",\"fn\":\"ssr."); msg.append(operation(action));
    msg.append("\",\"args\":["); args(msg,action,k); msg.append("]}");
    if (api->emit_event(api->ctx,str("rgvi_phone.call"),{msg.s,msg.n},VISE_EVENT_EMIT_EXCLUDE_SELF)!=VISE_OK)
        fail("Cannot send this request. Close Sunshine and check VISE.");
}
void onSelect(const char*,const char* text,void*) {
    if (!text || !registered || active) return;
    size_t n=0;
    while (n<256 && text[n]) ++n;
    auto j=Json::read(text,n);
    // The loader may print a tile ID as an unsigned 32-bit number.
    Text<16> id{}; id.number(tile);
    auto f=j.get("focused");
    if (j.get("home").yes() && f.p && size_t(f.end-f.p)==id.n) {
        for (size_t i=0;i<id.n;++i) if (id.s[i]!=f.p[i]) return;
        selected=true;
    }
}
void VISE_CALL event(void* user,vise_str_view_t,vise_str_view_t payload) {
    if (payload.len>VISE_EVENT_MAX_PAYLOAD_BYTES) return;
    auto j=Json::read(payload.data,payload.len);
    if (user==&events[2]) {
        if (j.get("t").is("hello")) announce=true;
        return;
    }
    if (!active || !pending) return;
    Json v=j.get("v");
    if (user==&events[1]) {
        if (j.get("name").is("ssr.cars") && !chunk(v)) resetBatch();
        return;
    }
    if (j.get("id").num()!=pending) return;
    pending=0; dirty=true; refresh=1.5;
    if (!j.get("ok").yes()) {
        if (v.kind()=='"') { v.show(notice); noticeTime=5; }
        else note("The request was refused.");
        if (!ready) locked=true;
        return;
    }
    if (operationSent==Act::Moves) {
        if (parseMoves(v)) enter(Page::Moves,target);
        else note("Unable to read available spaces.");
        return;
    }
    if (!v.get("version").is("0.30.0")) { fail("Requires Real Garages VI 0.30.0."); return; }
    if (!v.get("open").yes()) {
        v.get("why").show(notice); ready=false;
        return;
    }
    if (!parseStatus(v)) { fail("Incomplete status. Check your records before trying again."); return; }
    ready=true;
    if (operationSent==Act::Status) return;
    note("Done");
    if (operationSent==Act::Forget || operationSent==Act::Move) back();
    if (operationSent==Act::Route || operationSent==Act::Locate || operationSent==Act::Deliver) closing=true;
}
void text(const char* s,float x,float y,float size,uint32_t colour,int align=0) {
    if (*s) drawText(s,x,y,size,colour,align);
}
bool show(int layer) {
    if (shown==layer) return true;
    if (!phoneScreenShow(layer)) return false;
    shown=layer; return true;
}
bool render() {
    layout();
    const int layer=layerBegin(pageLayer);
    if (layer<=0) return false;
    pageLayer=layer;
    drawRect(0,0,1,1,0x0B1C29FF);
    drawRect(0,0,1,.178f,0x113546FF);
    drawRect(.058f,.064f,.038f,.019f,accent);
    text("SUNSHINE",.117f,.062f,.022f,accent);
    text("REGISTRY",.94f,.065f,.0175f,pale,2);
    auto shortLine=[](const char* s,int n, float x,float y,float size,uint32_t colour) {
        char buf[40]; int i=0;
        while (i<n && s[i]) { buf[i]=s[i]; ++i; }
        if (s[i]) buf[i-1]=buf[i-2]=buf[i-3]='.';
        buf[i]=0; text(buf,x,y,size,colour);
    };
    shortLine(heading.s,23,.057f,.107f,.027f,ink);
    int index=page().cursor, start=index<6 ? 0 : index-5;
    for (int i=start; i<count && i<start+6; ++i) {
        float y=.189f+.09f*(i-start);
        bool chosen=i==index;
        drawRect(.034f,y,.932f,.085f,chosen?0x136765FF:0x122E40FF);
        if (chosen) drawRect(.034f,y,.013f,.085f,accent);
        shortLine(rows[i].title.s,27,.072f,y+(rows[i].detail.n?.011f:.026f),.0225f,ink);
        shortLine(rows[i].detail.s,32,.074f,y+.049f,.0165f,chosen?accent:pale);
    }
    const char* p=help.s;
    for (int i=0;i<4 && *p;++i) {
        Text<33> line{};
        while (*p && line.n<32) line.put(*p++);
        if (*p && *p!=' ') {
            size_t cut=line.n; while (cut && line.s[cut-1]!=' ') --cut;
            if (cut) { p-=line.n-cut; line.s[cut]=0; }
        }
        while (*p==' ') ++p;
        text(line.s,.057f,.743f+i*.029f,.019f,accent);
    }
    drawRect(.058f,.871f,.884f,.002f,0x315266FF);
    text(asking?"X Confirm   O Cancel":"X Select   O Back",.058f,.896f,.020f,ink);
    Text<24> pos{}; pos.number(index+1); pos.put('/'); pos.number(count);
    text(pos.s,.94f,.899f,.0165f,pale,2);
    layerEnd(); return show(layer);
}
void release() {
    active=selected=asking=ready=locked=closing=false;
    pending=0;
    resetBatch();
    if (shown) show(0);
}
enum { Cross=1,Circle=2,Up=4,Down=8 };
int pad() {
    return (keyIsDown(0xc3)?Cross:0)|(keyIsDown(0xc4)?Circle:0)|
           (keyIsDown(0xcb)?Up:0)|(keyIsDown(0xcc)?Down:0);
}
void input(int pressed) {
    if (pressed&Circle) {
        if (asking) asking=false;
        else if (!depth || pending || locked) closing=true;
        else back();
        noticeTime=0; dirty=true; return;
    }
    if (!ready || pending || !pressed || dirty) return;
    int& cursor=page().cursor;
    if (!asking && (pressed&(Up|Down))) {
        cursor=(cursor+count+((pressed&Up)?-1:1))%count;
        noticeTime=0; dirty=true;
    } else if (pressed&Cross) {
        noticeTime=0; dirty=true;
        const Row& r=asking?confirmation:rows[cursor];
        if (r.action==Act::Nav) enter(r.page,r.index);
        else if (!asking && (r.price>=0 || r.action==Act::Forget)) { confirmation=r; asking=true; }
        else {
            asking=false;
            request(r.action,r.index);
        }
    }
}
void VISE_CALL tick(void*,double dt) {
    if (!registered) {
        retry-=dt;
        if (retry>0) return;
        retry=4;
        if (subscription<=0) subscription=eventSubscribe(nullptr,"phone_select",onSelect,nullptr);
        if (subscription<=0 || !phoneAppAdd(tile,stockIcon)) return;
        registered=announce=true;
        log("[Sunshine] Native phone registered");
    }
    if (announce) {
        announce=false;
        api->emit_event(api->ctx,str("rgvi_phone.host"),
            str("{\"t\":\"apps\",\"list\":[{\"id\":\"sunshine\",\"label\":\"Sunshine\"}]}"),VISE_EVENT_EMIT_EXCLUDE_SELF);
    }
    if (!phoneScreenOpen() || phoneFocusedApp()!=tile) { release(); return; }
    if (!nameLayer) {
        int layer=layerBegin(0); if (layer<=0) return;
        nameLayer=layer;
        drawRect(.30f,.847f,.40f,.057f,0x102937F8);
        text("Sunshine",.5f,.862f,.025f,ink,1);
        layerEnd();
    }
    if (!active && selected) {
        active=dirty=true; selected=false;
        depth=0; history[0]={Page::Home,0,0};
        previous=pad(); notice.clear(); noticeTime=0;
        request(Act::Status);
    }
    if (active) {
        int held=pad();
        holdGamePad(nullptr,"Sunshine",0x3003);
        input(held & ~previous); previous=held;
        if (pending && (timeout-=dt)<=0)
            fail(operationSent==Act::Status ? "No reply. Check the original scripts and VISE." :
                "No receipt. Check your balance and records before retrying.");
        if (noticeTime>0 && (noticeTime-=dt)<=0) dirty=true;
        if (!pending && !asking && !locked && !closing && (refresh-=dt)<=0 &&
            (page().page==Page::Home || page().page==Page::Balance)) request(Act::Status);
        if (dirty && !closing) { dirty=false; if (!render()) closing=true; }
        if (closing) release();
    }
    if (!active) show(nameLayer);
}
}
using namespace sunshine;
VISE_PLUGIN_ENTRY(const vise_host_api_v1* host,vise_plugin_info_v1* info) {
    if (!host || !info || info->size<sizeof(*info) || host->abi_major!=VISE_ABI_MAJOR ||
        host->size<offsetof(vise_host_api_v1,emit_event)+sizeof(host->emit_event) ||
        !host->register_tick || !host->unregister_tick || !host->subscribe_event ||
        !host->unsubscribe_event || !host->emit_event || !host->log) return VISE_ERR_ABI_MISMATCH;
    api=host;
    *info={sizeof(*info),VISE_ABI_MAJOR,3,str("Sunshine Native"),str("0.3.0"),str("Real Garages VI 0.30.0")};
    const vise_str_view_t names[]={str("rgvi_phone.reply"),str("rgvi_phone.to_page"),str("rgvi_phone.to_host")};
    int n=0;
    for (auto name:names) {
        auto result=api->subscribe_event(api->ctx,name,event,&events[n],&events[n]);
        if (result!=VISE_OK) {
            while (n) api->unsubscribe_event(api->ctx,events[--n]);
            return result;
        }
        ++n;
    }
    auto result=api->register_tick(api->ctx,tick,nullptr,&tickHandle);
    if (result!=VISE_OK) while (n) api->unsubscribe_event(api->ctx,events[--n]);
    return result;
}
VISE_PLUGIN_SHUTDOWN(const vise_host_api_v1* host) {
    release();
    if (registered) phoneAppRemove(tile);
    if (subscription>0) eventUnsubscribe(subscription);
    if (pageLayer) layerFree(pageLayer);
    if (nameLayer) layerFree(nameLayer);
    host->unregister_tick(host->ctx,tickHandle);
    for (int i=2;i>=0;--i) host->unsubscribe_event(host->ctx,events[i]);
    subscription=nameLayer=pageLayer=shown=0;
    registered=announce=false;
    retry=0;
}
extern "C" int DllMain(void*,unsigned,void*) { return 1; }
