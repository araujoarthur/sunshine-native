#pragma once
#include "status.h"

namespace sunshine {
enum class Page { Home, Lots, Property, Cars, Car, Messages, Letter, Moves, Balance };
enum class Act { None, Nav, Form, Buy, Register, Deliver, Locate, Route, Gear, Hire, Forget, Read, Moves, Move, Status };
struct Row {
    Label title, detail;
    Act action;
    Page page;
    int index, price;
};
struct Screen {
    Page page;
    int index, cursor;
};
static Screen history[8];
static int depth, count;
static Row rows[196];
static Label heading;
static Text<130> help, notice;
static Row confirmation;
static bool asking, ready, locked;
static double noticeTime;
static Screen& page() { return history[depth]; }
static void back() { if (depth) --depth; }
static void enter(Page target,int index=0) {
    if (depth < 7) history[++depth] = {target,index,0};
}
static void note(const char* message) { notice.set(message); noticeTime = 4; }
static Row& add(const char* label, Act action=Act::None, int index=0, int price=-1) {
    Row& r = rows[count++];
    r.title.set(label); r.detail.clear(); r.action = action; r.index = index; r.price = price;
    if (price >= 0) r.detail.dollars(price);
    return r;
}
static Row& link(const char* label, Page dest, int index=0) {
    Row& r = add(label,Act::Nav,index);
    r.page = dest; return r;
}
static void carRow(int i) {
    auto& c = data->cars[i];
    link(c.title.s, Page::Car, i).detail.set(c.state.s);
}
static void layout() {
    count=0;
    auto& s = page();
    int k = s.index;
    auto& d = *data;
    heading.set("Storage & Registry"); help.clear();
    if (!ready) {
        add(locked ? "Unavailable" : "Loading Sunshine");
        help.set(notice.n ? notice.s : "Waiting for Real Garages VI 0.30.0");
        s.cursor=0; return;
    }
    switch (s.page) {
    case Page::Home:
        if (!d.llc) add("Form your LLC",Act::Form,0,d.llcPrice);
        link("Properties",Page::Lots).detail.set("Lots, slips and airfields");
        if (d.registerable) add("Register this vehicle",Act::Register,0,d.registration);
        else add("Register this vehicle");
        link("My vehicles",Page::Cars).detail.number(d.nCars);
        link("Marv's messages",Page::Messages).detail.number(d.nMessages);
        if (!d.driver && d.offered && d.driverPrice >= 0) add("Hire Rafi",Act::Hire,0,d.driverPrice);
        link("BuckMe balance",Page::Balance).detail.dollars(d.bank);
        help.set(d.llc ? "Select a service or manage your vehicles." : "Form your LLC, then buy a property.");
        break;
    case Page::Lots:
        heading.set("Properties");
        for (int i=0; i<d.nLots; ++i) {
            const auto& lot=d.lots[i];
            auto& r=link(lot.title.s,Page::Property,i);
            if (lot.owned) r.detail.set("Owned"); else r.detail.dollars(lot.price);
        }
        break;
    case Page::Property: {
        if (k>=d.nLots) { back(); layout(); return; }
        const auto& lot=d.lots[k];
        heading.set(lot.title.s); help.set(lot.area.s);
        if (!lot.owned) add("Buy property",Act::Buy,k,lot.price);
        add("Set waypoint",Act::Route,k);
        for (int i=0;i<d.nCars;++i) if (d.cars[i].lot.is(lot.id.s)) carRow(i);
        break;
    }
    case Page::Cars:
        heading.set("My vehicles");
        for (int i=0; i<d.nCars; ++i) carRow(i);
        break;
    case Page::Car: {
        if (k>=d.nCars) { back(); layout(); return; }
        const auto& car=d.cars[k];
        heading.set(car.title.s);
        add("Locate vehicle",Act::Locate,k);
        if (car.cost >= 0) add("Deliver or repair",Act::Deliver,k,car.cost);
        add("Move to another space",Act::Moves,k);
        if (car.scuba && d.gearPrice >= 0) add("Fit scuba gear",Act::Gear,k,d.gearPrice);
        add("Remove registration",Act::Forget,k);
        for (int i=0;i<d.nLots;++i) if (car.lot.is(d.lots[i].id.s)) {
            help.set(d.lots[i].title.s); help.append(" / "); help.append(car.space.s);
        }
        break;
    }
    case Page::Moves:
        heading.set("Available spaces");
        for (int i=0; i<nMoves; ++i) {
            auto& m=moves[i];
            Row& r=add(d.lots[m.lot].title.s,Act::Move,i,m.price);
            r.detail.append(" / "); r.detail.append(m.name.s);
        }
        break;
    case Page::Messages:
        heading.set("Marv's messages");
        add("Mark all as read",Act::Read);
        for (int i=d.nMessages-1; i>=0; --i) link(d.messages[i].body.s,Page::Letter,i);
        break;
    case Page::Letter: {
        heading.set("Marv");
        if (k>=d.nMessages) { back(); layout(); return; }
        const char* p=d.messages[k].body.s;
        while (*p) {
            auto& line=add("").title;
            for (int i=0; i<26 && *p; ++i) line.put(*p++);
            if (*p && *p!=' ') {
                size_t cut=line.n;
                while (cut && line.s[cut-1]!=' ') --cut;
                if (cut) { p -= line.n-cut; line.n=cut; line.s[cut]=0; }
            }
            while (*p==' ') ++p;
        }
        break;
    }
    case Page::Balance:
        heading.set("Balances");
        add("BuckMe").detail.dollars(d.bank); add("Wallet").detail.dollars(d.cash);
        add("Refresh", Act::Status);
        help.set("Real Garages selects the payment source.");
        break;
    }
    if (!count) add("No entries yet");
    if (s.cursor>=count) s.cursor=count-1;
    if (s.page==Page::Home && rows[s.cursor].title.is("Register this vehicle"))
        help.set(d.registerable ? d.current.s : d.reason.s);
    if (noticeTime>0) help.set(notice.s);
    if (asking) {
        if (confirmation.action==Act::Forget) help.set("Remove this registration permanently?");
        else {
            help.set(confirmation.title.s); help.append(" for ");
            help.dollars(confirmation.price); help.put('?');
        }
    }
}
static const char* operation(Act action) {
    switch(action) {
    case Act::Status: return "status";
    case Act::Form: return "form_llc";
    case Act::Buy: return "buy_lot";
    case Act::Register: return "register";
    case Act::Deliver: return "deliver";
    case Act::Locate: return "gps";
    case Act::Route: return "gps_lot";
    case Act::Gear: return "add_scuba";
    case Act::Hire: return "hire_driver";
    case Act::Forget: return "unregister";
    case Act::Read: return "read_all";
    case Act::Moves: return "moves";
    case Act::Move: return "move";
    default: return nullptr;
    }
}
static void args(Text<256>& msg,Act action,int k) {
    auto lot = [&](int index){ msg.put('"'); msg.append(data->lots[index].id.s); msg.put('"'); };
    switch (action) {
    case Act::Buy: case Act::Route: lot(k); break;
    case Act::Deliver: case Act::Gear: case Act::Locate: case Act::Forget: case Act::Moves:
        msg.number(data->cars[k].id); break;
    case Act::Move: {
        auto& m=moves[k];
        msg.number(data->cars[page().index].id); msg.put(','); lot(m.lot);
        msg.put(','); msg.number(m.slot); msg.put(','); msg.number(m.price);
        msg.append(m.free ? ",true" : ",false"); break;
    }
    default: break;
    }
}
}
