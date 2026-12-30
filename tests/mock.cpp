// The mock is built next to the test executable only. Never ship this DLL.
#include <cassert>
#include <cstdio>
#include <cstdint>
#include <cstring>
static uint32_t id;
static int layerID, shown, recording, pressed;
static bool open, focus;
static char text[4096];
using Fn = void (*)(const char*, const char*, void*);
static Fn selectTile;
extern "C" {
int phoneAppAdd(uint32_t tile,uint64_t icon) { assert(tile && icon); id=tile; return 1; }
int phoneAppRemove(uint32_t tile) { assert(tile==id); id=0; return 1; }
uint32_t phoneFocusedApp() { return focus?id:0; }
int phoneScreenOpen() { return open; }
int phoneScreenShow(int layer) { assert(layer>=0 && layer<=layerID); shown=layer; return 1; }
int eventSubscribe(void*,const char* name,Fn handler,void*) {
    assert(!strcmp(name,"phone_select")); selectTile=handler; return 1;
}
int eventUnsubscribe(int n) { assert(n==1); selectTile=nullptr; return 1; }
int layerBegin(int layer) {
    text[0]=0;
    assert(!recording);
    return recording=layer?layer:++layerID;
}
void layerEnd() { assert(recording); recording=0; }
void layerFree(int layer) { assert(layer==layerID && !shown); --layerID; }
void drawRect(float x,float y,float w,float h,uint32_t c) {
    assert(recording && c && x>=0 && y>=0 && x+w<=1 && y+h<=1);
}
void drawText(const char* s,float x,float y,float size,uint32_t,int) {
    assert(recording && s && *s && x>=0 && y>=0 && x<1 && y+size<1);
    assert(strlen(text)+strlen(s)+2<sizeof text);
    strcat(text,s); strcat(text,"\n");
}
int keyIsDown(int key) { return key==pressed; }
int holdGamePad(void*,const char*,uint32_t mask) { assert(mask==0x3003); return 1; }
void click() {
    assert(id && selectTile);
    char buf[100];
    snprintf(buf,sizeof(buf),R"({"focused":%u,"item":3,"home":true})",id);
    selectTile("phone_select",buf,nullptr);
}
void phoneState(int state) { open=state!=0; focus=state==2; }
void key(int vk) { pressed=vk; }
const char* screen() { return text; }
int visible() { return shown; }
}
