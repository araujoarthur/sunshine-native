#include <vise.h>
#include <cassert>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <string>
#include "../src/json.h"
extern "C" {
vise_status_t vise_plugin_init(const vise_host_api_v1*,vise_plugin_info_v1*);
void vise_plugin_shutdown(const vise_host_api_v1*);
void click();
void phoneState(int);
void key(int);
const char* screen();
int visible();
}
static vise_tick_fn step;
static vise_event_fn callbacks[3];
static void* listeners[3];
static int subscribed, requests, announcements;
static std::string last;
static wire::Json msg() { return wire::Json::read(last.data(),last.size()); }
static void tick(double dt=.016) { step(nullptr,dt); }
static void press(int vk) { key(vk); tick(); key(0); tick(); }
static void shown(const char* s) {
    if (!strstr(screen(),s)) fprintf(stderr,"Expected %s in\n%s\n",s,screen());
    assert(strstr(screen(),s));
}
static void deliver(int which, const std::string& s) {
    callbacks[which](listeners[which],{}, {s.data(),s.size()});
}
static std::string fixture(int i) {
    std::ifstream input("event-"+std::to_string(i)+".json");
    assert(input.good());
    std::string s;
    std::getline(input,s);
    if (i%2 || i==10) {
        auto at=s.find("\"id\":");
        assert(at!=std::string::npos);
        s.replace(at+5,1,std::to_string(msg().get("id").num()));
    }
    return s;
}
static void reply(int n) {
    if (n==8) {
        // A split message exercises the same assembly as a large fleet.
        auto f=fixture(n);
        auto j=wire::Json::read(f.data(),f.size()).get("v");
        wire::Text<48> batch{};
        assert(j.get("at").append(batch));
        auto chunk=f.substr(f.find("\"text\":")+7);
        auto first=chunk.find('"')+1;
        std::string prefix="{\"name\":\"ssr.cars\",\"v\":{\"at\":\""+std::string(batch.s)+"\",\"of\":2,\"i\":";
        deliver(1,prefix+"1,\"text\":[\"[\"]}}");
        assert(chunk[first]=='[');
        chunk.erase(first,1);
        deliver(1,prefix+"2,\"text\":"+chunk);
    } else if (n<10) deliver(1,fixture(n));
    auto response=fixture(n==10?10:n+1);
    if (n==8) response.replace(response.find("\"cars_of\":1")+10,1,"2");
    deliver(0,response);
    tick();
}
int main() {
    constexpr int X=0xc3, O=0xc4, Down=0xcc;
    vise_host_api_v1 h{};
    h.size=sizeof h; h.abi_major=VISE_ABI_MAJOR; h.abi_minor=VISE_ABI_MINOR;
    h.log=[](void*,vise_log_level_t,vise_str_view_t){};
    h.register_tick=[](void*,vise_tick_fn fn,void*,vise_handle_t* handle){ step=fn; handle->id=4; return VISE_OK; };
    h.unregister_tick=[](void*,vise_handle_t handle){assert(handle.id==4);step=nullptr;return VISE_OK;};
    h.subscribe_event=[](void*,vise_str_view_t name,vise_event_fn fn,void* ctx,vise_handle_t* handle) {
        const char* order[]={"rgvi_phone.reply","rgvi_phone.to_page","rgvi_phone.to_host"};
        assert(subscribed<3 && std::string(name.data,name.len)==order[subscribed]);
        callbacks[subscribed]=fn; listeners[subscribed]=ctx;
        handle->id=++subscribed; return VISE_OK;
    };
    h.unsubscribe_event=[](void*,vise_handle_t handle){assert(int(handle.id)==subscribed); --subscribed; return VISE_OK;};
    h.emit_event=[](void*,vise_str_view_t name,vise_str_view_t json,uint32_t) {
        if (std::string(name.data,name.len)=="rgvi_phone.host") { ++announcements; return VISE_OK; }
        assert(std::string(name.data,name.len)=="rgvi_phone.call");
        ++requests; last.assign(json.data,json.len);
        assert(msg().get("app").is("sunshine") && msg().get("args").kind()=='[');
        return VISE_OK;
    };
    vise_plugin_info_v1 info{};
    info.size=sizeof info;
    assert(vise_plugin_init(&h,&info)==VISE_OK);
    tick(); assert(announcements==1);
    deliver(2,R"({"t":"hello"})"); tick(); assert(announcements==2);
    phoneState(2); tick(); assert(visible()==1);
    key(X); click(); tick(); assert(visible()==2 && msg().get("fn").is("ssr.status"));
    deliver(0,R"({"id":1,"ok":false,"v":"stale"})");
    reply(0);
    key(0); tick(); shown("Form your LLC"); shown("$25,000");
    press(X); shown("X Confirm"); press(O); assert(requests==1);
    press(X); key(X); tick(); tick(); tick(); key(0); tick();
    assert(requests==2 && msg().get("fn").is("ssr.form_llc"));
    reply(2);
    press(X); shown("Vice Noveltease"); press(X); shown("Buy property");
    press(X); shown("$40,000"); press(X);
    assert(msg().get("fn").is("ssr.buy_lot") && last.find("[\"noveltease\"]")!=std::string::npos);
    reply(4); shown("Set waypoint");
    press(O); press(O); tick(1.6);
    assert(msg().get("fn").is("ssr.status")); reply(6);
    press(Down); press(X); shown("$38,750"); press(X);
    assert(msg().get("fn").is("ssr.register")); reply(8);
    press(X); assert(requests==5);
    press(Down); press(X); shown("Tempesta"); press(X); shown("Deliver or repair");
    press(Down); press(X); press(X);
    assert(msg().get("fn").is("ssr.deliver") && last.find("[1]")!=std::string::npos);
    reply(10); tick();
    assert(requests==6);
    phoneState(1); tick(); assert(!visible());
    phoneState(2); click(); tick();
    auto wrong=fixture(1);
    auto at=wrong.find("0.30.0"); assert(at!=std::string::npos); wrong.replace(at,6,"0.25.1");
    deliver(0,wrong); tick(); shown("Requires Real Garages VI");
    press(X); assert(requests==7);
    press(O); click(); tick(); tick(5.2); shown("No reply");
    press(X); assert(requests==8);
    press(O); click(); tick(); deliver(0,fixture(1)); tick(); shown("Incomplete status");
    press(O); click(); tick(); reply(0); press(X); press(X);
    int once=requests; tick(6); press(X); shown("No receipt"); assert(requests==once);
    phoneState(0); tick(); assert(!visible());
    vise_plugin_shutdown(&h); assert(!subscribed && !step);
    puts("PASS standalone ASI, controller, 0.30.0 phone events, purchase and registration, multipart vehicles, refusal, stale replies, version and timeout guards");
}
