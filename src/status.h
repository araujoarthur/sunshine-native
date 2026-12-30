#pragma once
#include "json.h"

namespace sunshine {
using namespace wire;
using Key = Text<48>;
using Label = Text<72>;
struct Lot { Key id; Label title, area; bool owned; int price, used, slots; };
struct Car { int id, cost; Label title, state, space; Key lot; bool scuba; };
struct Message { Text<768> body; };
struct Status {
    bool llc, driver, offered, registerable;
    int llcPrice, driverPrice, gearPrice, registration, bank, cash, nLots, nCars, nMessages;
    Label current;
    Text<128> reason;
    Lot lots[48];
    Car cars[128];
    Message messages[48];
};
struct Destination { int lot, slot, price; bool free; Label name; };
static Destination moves[192];
static int nMoves;
static Status snapshots[2];
static Status* data = snapshots;
static Text<32769> packed;
static Text<131073> vehicleList;
static Key batch;
static int part, parts;
static bool identifier(const Key& id) {
    for (char c : id.s) {
        if (!c) return id.n > 0;
        if (!(c >= 'a' && c <= 'z') && !(c >= 'A' && c <= 'Z') &&
            !(c >= '0' && c <= '9') && c != '_' && c != '-') return false;
    }
    return false;
}
static int lotNumber(const Status& status, Json id) {
    for (int i = 0; i < status.nLots; ++i) if (id.is(status.lots[i].id.s)) return i;
    return -1;
}
static Json unpack(Json value) {
    packed.clear();
    return value.join(packed) ? Json::read(packed.s,packed.n) : Json{};
}
static void resetBatch() {
    part = parts = 0;
    batch.clear(); vehicleList.clear();
}
static bool chunk(Json v) {
    int i = v.get("i").num(), total = v.get("of").num();
    if (i == 1) {
        resetBatch();
        if (!v.get("at").append(batch) || !batch.n || total < 1 || total > 32) return false;
        parts = total;
    }
    if (!parts || !v.get("at").is(batch.s) || total != parts || i != part+1 ||
        i > total || !v.get("text").join(vehicleList)) { resetBatch(); return false; }
    part = i;
    return true;
}
static bool parseStatus(Json v) {
    if (!v.get("version").is("0.30.0") || !v.get("packed").yes() ||
        !v.get("cars_at").is(batch.s) || !parts || part != parts || v.get("cars_of").num() != parts) return false;
    Status& next = snapshots[data == snapshots ? 1 : 0];
    next.llc = v.get("llc").yes();
    next.llcPrice = v.get("llc_fee").num();
    next.gearPrice = v.get("scuba_price").num();
    next.bank = v.get("bank").num();
    next.cash = v.get("cash").num();
    Json driver = v.get("driver"), current = v.get("current");
    next.driver = driver.get("hired").yes();
    next.offered = driver.get("offered").yes();
    next.driverPrice = driver.get("price").num();
    next.registration = current.get("fee").num();
    next.registerable = current.get("ok").yes() && next.registration >= 0;
    current.get("title").show(next.current);
    current.get("why").show(next.reason);
    if (current.get("registered").num() > 0) next.reason.set("Already registered.");
    if (!next.reason.n) next.reason.set("Bring an eligible vehicle to a property you own.");
    next.nLots = next.nMessages = next.nCars = 0;
    if (!unpack(v.get("lots")).each([&](Json j,int i) {
        if (i >= 48) return false;
        auto& lot = next.lots[next.nLots++];
        lot.id.clear();
        if (!j.get("id").append(lot.id) || !identifier(lot.id)) return false;
        j.get("name").show(lot.title);
        j.get("area").show(lot.area);
        lot.owned = j.get("owned").yes();
        lot.price = j.get("price").num();
        lot.used = j.get("used").num(0);
        lot.slots = j.get("slots").num(0);
        return lot.title.n && lot.price >= 0;
    })) return false;
    if (!unpack(v.get("messages")).each([&](Json j,int i) {
        if (i >= 48) return false;
        j.get("text").show(next.messages[next.nMessages++].body);
        return true;
    })) return false;
    Json fields[48]{};
    int nFields=0;
    if (!v.get("car_fields").each([&](Json f,int i) {
        if (i >= 48 || f.kind() != '"') return false;
        fields[nFields++] = f;
        return true;
    })) return false;
    Json list = Json::read(vehicleList.s,vehicleList.n);
    if (!list.each([&](Json j,int i) {
        if (i >= 128) return false;
        auto& car = next.cars[next.nCars++];
        car.id = car.cost = -1; car.scuba = false;
        car.title.clear(); car.state.clear(); car.space.clear(); car.lot.clear();
        if (!j.each([&](Json value,int k) {
            if (k >= nFields) return false;
            Json f = fields[k];
            if (f.is("id")) car.id = value.num();
            if (f.is("title")) value.show(car.title);
            if (f.is("state")) value.show(car.state);
            if (f.is("space")) value.show(car.space);
            if (f.is("lot")) value.show(car.lot);
            if (f.is("quote")) car.cost = value.get("total").num();
            if (f.is("scuba")) car.scuba = value.is("add") || value.is("swap");
            return true;
        })) return false;
        return car.id > 0 && car.title.n && car.lot.n;
    })) return false;
    if (next.llcPrice < 0 || !next.nLots) return false;
    data = &next;
    return true;
}
static bool parseMoves(Json packedMoves) {
    nMoves = 0;
    return unpack(packedMoves).each([](Json dest,int) {
        int lot = lotNumber(*data,dest.get("lot"));
        int cost = dest.get("total").num();
        if (lot < 0 || cost < 0) return false;
        return dest.get("spaces").each([&](Json space,int) {
            if (nMoves >= 192) return false;
            auto& m = moves[nMoves++];
            m.lot = lot; m.price = cost; m.free = dest.get("free").yes();
            m.slot = space.get("i").num();
            space.get("name").show(m.name);
            return m.slot > 0;
        });
    });
}
}
