#include "room.h"

#include <algorithm>
#include <cstring>

namespace dial {
using config::maxDevices;

// Only request the catalogues used by the enabled pages.
static int nextMetadata(const config::Settings &s,int start) {
    if (start<=0 && (s.hasPage('e') || s.hasPage('a'))) return 0;
    if (start<=1 && s.needsPalettes()) return 1;
    if (start<=2 && s.hasPage('a')) return 2;
    return s.needsPalettes() ? 3 : -1;
}

void Room::configure(const config::Settings &s, bool previewOnly) {
    settings = &s;
    preview.configure(s);
    if (previewOnly) return;
    unsigned enabled = 0, all = 0;
    for (const auto &p : s.pages) {
        if (!p.device() || !p.enabled) continue;
        auto &slot = slots[p.id - 1];
        slot.config = &p;
        slot.dial.configure(s);
        enabled |= p.deviceMask();
        if (p.all) all |= p.deviceMask();
        if (!config::multiple) break;
    }
    for (const auto &p : s.pages) {
        if (!p.device() && !(enabled & (enabled - 1))) continue; // zero or one target
        const unsigned mask = enabled & (p.device() ? p.deviceMask() : p.id ? p.members : all);
        if (mask && !p.hidden) pages.push_back({&p, mask});
    }
    if (pages.empty() && enabled)
        for (const auto &p:s.pages) if (p.deviceMask()&enabled) { pages.push_back({&p,p.deviceMask()}); break; }
    if (s.startAtWake && !pages.empty()) wake();
}

bool Room::anyOnline() const {
    for (const auto &slot : slots) if (slot.dial.link() == Link::Ready) return true;
    return false;
}

void Room::wake() {
    const bool wasPalette = !panel.palettePresets && !strcmp(panel.choice.key,"pal");
    panel = {};
    if (pages.empty()) return preview.setMode(settings && settings->wakeMode == 1 ? Mode::Hue : Mode::Brightness);
    const int previous=index;
    const Mode previousMode=preferred;
    enterMode(Mode::Brightness);
    index = direction = 0;
    for (int i = 0; i < int(pages.size()); ++i) {
        const int id = pages[i].config->id;
        if (!id || id == settings->wakePage) index = i;
        if (id == settings->wakePage) break;
    }
    preferred = Mode(settings->wakeMode);
    if (settings->rememberPage && anyOnline()) {index=previous; preferred=previousMode;}
    awaitingPalette = settings->rememberPage && anyOnline() ? wasPalette :
        settings->palettePage && preferred==Mode::Hue;
    if ((preferred==Mode::Temperature && !settings->hasPage('t')) || awaitingPalette)
        preferred=Mode::Brightness;
    const auto &page = pages[index];
    if (preferred == Mode::Presets && !page.config->device() &&
        (page.config->id || local.entries.empty())) preferred = Mode::Brightness;
    enterMode(preferred);
    lastKind = Kind::Idle;
    undoMask = 0;
    local.cursor = -1;
    for (int i = 0; i < maxDevices; ++i) {
        if (!(page.mask & (1U << i))) continue;
        slots[i].waking = true;
        slots[i].wakeRead = false; // a poll started before wake cannot release the input guard
    }
}

void Room::setLibrary(uint32_t revision, Presets entries) {
    if (!strcmp(panel.choice.key,"scenes")) panel={};
    libraryRevision = revision;
    local.entries = std::move(entries);
    local.cursor = local.pending = -1;
    local.skipped = local.total = 0;
    if (local.entries.empty() && !pages.empty() && !pages[index].config->id &&
        preferred == Mode::Presets) preferred = Mode::Brightness;
}

View Room::view() const {
    View v;
    if (pages.empty()) {
        v.device = &preview;
        v.link = Link::Preview;
        v.light = preview.light();
        v.mode = preview.mode();
        return v;
    }
    const auto &page = pages[index];
    const auto &p = *page.config;
    v.position = index + 1;
    v.pages = int(pages.size());
    v.direction = direction;
    if (!panel.title.empty()) v.panel = &panel;
    for (int i = 0; i < maxDevices; ++i)
        if ((page.mask & (1U << i)) && slots[i].unconfirmed) ++v.unconfirmed;
    if (p.device()) {
        const auto &s = slots[p.id - 1];
        v.name = !p.name.empty() ? p.name.c_str() : s.name.empty() ? p.host.c_str() : s.name.c_str();
        v.device = &s.dial;
        v.link = s.waking ? Link::Connecting : s.dial.link();
        v.light = s.dial.light();
        v.mode = s.dial.mode();
        if ((v.mode == Mode::Hue && v.light.segment < 0) ||
            (v.mode == Mode::Temperature && v.light.cctSegment < 0) ||
            (v.mode == Mode::Presets && s.dial.presets().empty()))
            v.mode = Mode::Brightness;
        v.duplicate = s.duplicate;
        return v;
    }
    v.name = p.id ? p.name.c_str() : "All Lights";
    if (!p.id && !local.entries.empty()) v.local = &local;
    v.mode = preferred == Mode::Presets && !v.local ? Mode::Brightness : preferred;
    unsigned online = 0, powered = 0;
    for (int i = 0; i < maxDevices; ++i) {
        if (!(page.mask & (1U << i))) continue;
        const auto &d = slots[i].dial;
        ++v.total;
        v.connecting |= slots[i].waking || d.link() == Link::Connecting;
        if (slots[i].waking || d.link() != Link::Ready) continue;
        online |= 1U << i;
        ++v.online;
        if (d.light().on) {
            powered |= 1U << i;
            ++v.onCount;
        }
    }
    v.link = v.online ? Link::Ready : v.connecting ? Link::Connecting : Link::Stale;
    if (!online) {
        if (v.mode != Mode::Presets) v.mode = Mode::Brightness;
        return v;
    }

    // While off, keep a shared remembered level for the first turn.
    const unsigned members = powered ? powered : online;
    int sum = 0, first = 0, cctSum = 0, cctCount = 0, firstCct = -1;
    for (int i = 0; i < maxDevices; ++i) {
        if (!(members & (1U << i))) continue;
        const auto &l = slots[i].dial.light();
        if (!first) first = l.brightness;
        if (powered && first != l.brightness) v.mixedBrightness = true;
        sum += l.brightness;
        if (l.cctSegment >= 0) {
            if (!cctCount) firstCct = l.cct;
            v.mixedTemperature |= l.cct != firstCct;
            cctSum += l.cct;
            ++cctCount;
        }
        if (l.segment < 0) continue;
        if (!v.colourCount) v.light = l;
        if (l.rgb.r != v.light.rgb.r || l.rgb.g != v.light.rgb.g || l.rgb.b != v.light.rgb.b ||
            std::max(0, l.white) != std::max(0, v.light.white)) v.mixedColour = true;
        v.colours[v.colourCount++] = primaryColour(l);
    }
    if (v.mode == Mode::Hue && !v.colourCount) v.mode = Mode::Brightness;
    // A group exposes a level, never a shared segment ID.
    v.light.cctSegment = -1;
    v.light.cct = cctCount ? (cctSum + cctCount / 2) / cctCount : -1;
    if (v.mode == Mode::Temperature && !cctCount) v.mode = Mode::Brightness;
    v.mixedPower = v.onCount && v.onCount < v.online;
    v.light.on = v.onCount != 0;
    const int count = v.onCount ? v.onCount : v.online;
    v.light.brightness = (sum + count / 2) / count;
    return v;
}

void Room::enterMode(Mode mode) {
    local.pending = -1;
    const auto &page = pages[index];
    if (!page.config->device() && mode == Mode::Presets) mode = Mode::Brightness;
    for (int i = 0; i < maxDevices; ++i)
        if (page.mask & (1U << i)) slots[i].dial.setMode(mode);
}

void Room::refreshPanel() {
    if (source < 0 || !slots[source].data) return;
    if (panel.limit) {
        const int n = panel.choice.value;
        panel.display = panel.limit == 1 ? (n ? "On" : "Off") :
            std::to_string(n) + (panel.limit == 100 ? "%" : panel.limit == 359 ? " deg" : "");
    } else if (!strcmp(panel.choice.key,"pal")) lighting::preview(panel,slots[source].data->previews);
}

int Room::targetSegment(int i) const {
    const auto &p=*pages[index].config;
    return p.device()?slots[i].segment:p.segments[i];
}

void Room::browse(int delta) {
    const auto v = view();
    const auto &page = pages[index];
    source = -1;
    for (int i=0;i<maxDevices;++i) {
        const auto &s=slots[i];
        if ((page.mask & (1U<<i)) && !s.waking && s.dial.link()==Link::Ready && s.data &&
            lighting::segment(s.data->state,targetSegment(i))) {
            if (source<0) source=i;
            if (s.dial.light().on) {source=i;break;}
        }
    }
    struct Tab {
        const char *key;
        std::string label;
        int value, limit, step, slot;
        size_t rank;
    };
    std::vector<Tab> tabs;
    std::string order=settings->palettePage ? "fp" : "hp";
    for (char code:std::string("qxtseacg"))
        if (settings->hasPage(code)) order+=code=='x'?(settings->palettePage?'h':'f'):code;
    auto add=[&](const char *key,std::string label="",int value=0,int limit=0,int step=1,int slot=0) {
        const std::string k=key;
        const char group=k=="palPresets"?'q':k=="primary"?'h':k=="temperature"?'t':k=="presets"?'p':k=="scenes"?'s':
            k=="fx"?'e':k=="pal"?'f':k=="sat"||k=="white"||k=="hue"||k=="value"?'c':
            k=="segment"||k=="on"||k=="bri"||k=="cct"?'g':'a';
        const auto rank=order.find(group);
        if (k=="brightness" || rank!=std::string::npos) tabs.push_back({key,label,value,limit,step,slot,rank});
    };
    add("brightness");
    if (v.light.segment>=0) add("primary");
    if (v.light.cct>=0) add("temperature");
    if (v.local || (v.device && !v.device->presets().empty())) add("presets");
    lighting::Panel scenes;
    if (settings->hasPage('s') && page.config->id) {
        for (const auto &entry:local.entries)
            if (entry.targets==page.mask || (!entry.targets && pages.size()==1 && page.config->device() && page.config->all))
                scenes.rows.push_back(entry);
        if (!scenes.rows.empty()) add("scenes");
    }
    lighting::Panel fx,pal;
    Presets picks;
    JsonObjectConst seg;
    if (source>=0 && (settings->palettePage || !settings->extraPages.empty())) {
        auto &s=slots[source];
        auto &d=*s.data;
        seg=lighting::segment(d.state,targetSegment(source));
        if (settings->hasPage('e') && lighting::catalogue(fx,d.effects,seg,false,settings->favourites,settings->hiddenNames)) add("fx");
        if (settings->needsPalettes() && ((seg["lc"] | 1)&1)) {
            lighting::catalogue(pal,d.palettes,seg,true,settings->favourites,settings->hiddenNames);
            if (v.device) lighting::customPalettes(pal,d,seg,*settings);
            if (!pal.rows.empty()) add("pal");
            if (settings->hasPage('q') && !pal.rows.empty()) {
                const auto &names=settings->palettePresets;
                for (size_t pos=0;pos<names.size();) {
                    const auto end=names.find('|',pos);
                    const auto name=names.substr(pos,end-pos);
                    for (const auto &row:pal.rows) {
                        if (row.name!=name) continue;
                        if (std::none_of(picks.begin(),picks.end(),[&](const Preset &p){return p.id==row.id;}))
                            picks.push_back(row);
                        break;
                    }
                    if (end==std::string::npos) break;
                    pos=end+1;
                }
                if (names.empty() || !picks.empty()) add("palPresets");
            }
        }
        if (settings->hasPage('a') && seg["fx"].is<uint8_t>() && d.effects[seg["fx"].as<int>()].is<const char *>()) {
            static const char *keys[]={"sx","ix","c1","c2","c3","o1","o2","o3"};
            for (const auto &param:lighting::controls(seg,d.parameters))
                for (auto k:keys) if (param.first==k)
                    add(k,param.second,seg[k].as<int>(),*k=='o'?1:param.first=="c3"?31:255);
        }
        const int caps=seg["lc"] | 1;
        for (int j=0;settings->hasPage('c') && j<3;++j) {
            const auto c=seg["col"][j];
            if (!c[0].is<uint8_t>() || !c[1].is<uint8_t>() || !c[2].is<uint8_t>()) continue;
            Rgb rgb{c[0].as<uint8_t>(),c[1].as<uint8_t>(),c[2].as<uint8_t>()};
            const auto suffix=" "+std::to_string(j+1);
            if (caps&1) {
                if (j || targetSegment(source)>=0 || order.find('h')==std::string::npos) add("hue","Hue"+suffix,hueOf(rgb),359,settings->hueStep,j);
                add("sat","Saturation"+suffix,lighting::saturation(rgb),100,settings->colourStep,j);
                add("value","Value"+suffix,(std::max({rgb.r,rgb.g,rgb.b})*100+127)/255,100,settings->colourStep,j);
            }
            if ((caps&2) && c[3].is<uint8_t>())
                add("white","White"+suffix,(c[3].as<int>()*100+127)/255,100,settings->colourStep,j);
        }
        if (settings->hasPage('g') && (v.device || page.config->id>config::maxDevices)) {
            if (v.device) add("segment","SEGMENT");
            if (seg["on"].is<bool>()) add("on","Segment power",seg["on"].as<bool>(),1);
            if (seg["bri"].is<uint8_t>()) add("bri","Segment level",seg["bri"].as<int>(),255);
            if ((caps&4) && seg["cct"].is<uint8_t>()) add("cct","Segment temp",seg["cct"].as<int>(),255);
        }
    }
    std::stable_sort(tabs.begin()+1,tabs.end(),[](const Tab &a,const Tab &b){return a.rank<b.rank;});
    const std::string current=awaitingPalette?"pal":panel.palettePresets?"palPresets":v.panel?panel.choice.key:v.mode==Mode::Hue?"primary":
        v.mode==Mode::Temperature?"temperature":v.mode==Mode::Presets?"presets":"brightness";
    int at=0;
    for (int i=0;i<int(tabs.size());++i)
        if (current==tabs[i].key && (!v.panel || panel.choice.colour==tabs[i].slot)) at=i;
    const auto &t=tabs[(at+delta+int(tabs.size()))%tabs.size()];
    const std::string key=t.key;
    panel={};
    preferred=key=="primary"?Mode::Hue:key=="temperature"?Mode::Temperature:
              key=="presets"?Mode::Presets:Mode::Brightness;
    enterMode(preferred);
    if (key=="scenes") {
        panel=std::move(scenes);
        panel.title="SCENES";
        strcpy(panel.choice.key,"scenes");
        if (local.cursor>=0)
            for (int i=0;i<int(panel.rows.size());++i)
                if (panel.rows[i].id==local.entries[local.cursor].id) panel.select(i);
    } else if (key=="fx") panel=std::move(fx);
    else if (key=="pal" || key=="palPresets") {
        panel=std::move(pal);
        awaitingPalette=false;
        if (key=="palPresets") {
            panel.title="PAL PRESETS";
            panel.palettePresets=true;
            if (!picks.empty()) {
                panel.rows=std::move(picks);
                panel.index=-1;
                panel.choice.name[0]=0;
                panel.choice.value=-1;
                for (size_t i=0;i<panel.rows.size();++i)
                    if (seg["pal"]==panel.rows[i].id) panel.select(int(i));
            }
        }
    }
    else if (!t.label.empty()) {
        panel.title=t.label;
        strcpy(panel.choice.key,t.key);
        panel.choice.colour=t.slot;
        panel.choice.value=t.value;
        panel.limit=t.limit;
        panel.step=t.step;
        auto &d=*slots[source].data;
        if (key=="segment") {
            for (JsonObjectConst item:d.state["seg"].as<JsonArrayConst>()) {
                const int id=item["id"] | -1;
                if (id<0 || !lighting::segment(d.state,id)) continue;
                panel.rows.push_back({id,"#"+std::to_string(id)+" "+(item["n"] | "")});
                if (seg["id"]==id) panel.select(int(panel.rows.size())-1);
            }
        } else snprintf(panel.choice.effect,sizeof(panel.choice.effect),"%s",d.effects[seg["fx"].as<int>()] | "");
    }
    if (!v.device && (key=="fx" || key=="pal" || key=="palPresets")) {
        for (int i=0;i<maxDevices;++i) {
            const auto &member=slots[i];
            if (!(page.mask&(1U<<i)) || !member.data || !member.dial.light().on) continue;
            const auto &d=*member.data;
            const auto part=lighting::segment(d.state,targetSegment(i));
            const auto &list=key=="fx"?d.effects:d.palettes;
            panel.mixed |= !part || lighting::find(list,panel.choice.name)!=(part[panel.choice.key] | -2);
        }
    }
    refreshPanel();
}

void Room::swipe(Swipe swipe) {
    if (swipe == Swipe::None) return;
    awaitingPalette=false;
    if (pages.empty()) return preview.swipe(swipe);
    if (swipe == Swipe::Left || swipe == Swipe::Right) {
        if (pages.size() == 1) return;
        panel={};
        // Cancel a highlighted preset before its selection delay elapses.
        enterMode(Mode::Brightness);
        direction = swipe == Swipe::Left ? 1 : -1;
        index = (index + direction + int(pages.size())) % int(pages.size());
        for (int i = 0; i < maxDevices; ++i)
            slots[i].selected = pages[index].mask & (1U << i);
        enterMode(preferred);
    } else {
        browse(swipe==Swipe::Up?1:-1);
    }
    lastKind = Kind::Idle;
}

void Room::remember(unsigned mask, Kind kind, uint32_t now) {
    const bool burst = (kind == Kind::Brightness || kind == Kind::Colour || kind == Kind::Temperature) &&
                       lastKind == kind && index == undoPage && now - lastTurn < turnWindowMs;
    if (!mask && !burst) return;
    undoMask = burst ? undoMask | mask : mask;
    undoPage = index;
    lastKind = kind;
    lastTurn = now;
}

void Room::turn(int steps, uint32_t now) {
    if (pages.empty()) return preview.turn(steps, now);
    if (!steps) return;
    awaitingPalette=false;
    const View v = view();
    const auto &page = pages[index];
    if (v.link != Link::Ready) return;
    if (v.panel) {
        if (!v.light.on && strcmp(panel.choice.key,"scenes") && strcmp(panel.choice.key,"segment")) return;
        if (panel.limit) {
            int n=panel.choice.value+std::max(-360,std::min(360,steps))*panel.step*(settings->reverse?-1:1);
            panel.choice.value=panel.limit==359?(n%360+360)%360:std::max(0,std::min(panel.limit,n));
        } else {
            if (panel.rows.empty()) return;
            panel.select(stepPreset(panel.index,int(panel.rows.size()),steps,settings->reverse));
            if (!strcmp(panel.choice.key,"segment")) {
                slots[source].segment=panel.choice.value;
                return;
            }
        }
        refreshPanel();
        panel.pending=true;
        selectionTime=now;
        selectionMask=0;
        for (int i=0;i<maxDevices;++i)
            if ((page.mask&(1U<<i)) && !slots[i].waking && slots[i].data &&
                slots[i].dial.link()==Link::Ready && (slots[i].dial.light().on || !strcmp(panel.choice.key,"scenes"))) {
                pendingSegments[i]=lighting::segment(slots[i].data->state,targetSegment(i))["id"] | -2;
                selectionMask|=1U<<i;
            }
        return;
    }
    if (v.mode == Mode::Presets) {
        if (v.device) return slots[page.config->id - 1].dial.turn(steps, now);
        if (!v.local || !v.online) return;
        local.pending = stepPreset(local.selected(), int(local.entries.size()), steps, settings->reverse);
        selectionTime = now;
        selectionMask = 0;
        for (int i = 0; i < maxDevices; ++i)
            if ((page.mask & (1U << i)) && !slots[i].waking && slots[i].dial.link() == Link::Ready)
                selectionMask |= 1U << i;
        return;
    }
    const Kind kind = v.mode == Mode::Brightness ? Kind::Brightness :
                      v.mode == Mode::Temperature ? Kind::Temperature : Kind::Colour;
    const int direction = settings->reverse ? -1 : 1;
    const int offset = (steps % 360) * direction * settings->hueStep;
    if (kind == Kind::Colour && offset % 360 == 0) return;
    // Compute one target from the displayed value before editing any member.
    const bool continuing = lastKind == Kind::Brightness && index == undoPage && now - lastTurn < turnWindowMs;
    const int target = kind == Kind::Brightness
        ? brightnessTarget(v.light, steps, direction * settings->brightnessStep, continuing)
        : kind == Kind::Temperature ? stepTemperature(v.light.cct, steps, settings->reverse)
        : hueOf(v.light.rgb) + offset;
    // Include even a member whose cached level already matches the new
    // target. A pending poll may still report a different starting level.
    const bool overwrite = (kind == Kind::Brightness && v.mixedBrightness) ||
                           (kind == Kind::Temperature && v.mixedTemperature);
    unsigned changed = 0;
    for (int i = 0; i < maxDevices; ++i) {
        if (!(page.mask & (1U << i)) || slots[i].waking) continue;
        if (kind == Kind::Brightness && v.mixedPower && !settings->wakeGroup && !slots[i].dial.light().on)
            continue;
        const bool relative=settings->relative && !v.device && kind==Kind::Brightness;
        const int level=relative?brightnessTarget(slots[i].dial.light(),steps,direction*settings->brightnessStep,continuing):target;
        if (slots[i].dial.adjust(kind, level, now, overwrite && !relative)) changed |= 1U << i;
    }
    remember(changed, kind, now);
}

void Room::press() {
    awaitingPalette=false;
    if (panel.pending) browse(0);
    if (pages.empty()) return preview.press();
    local.pending = -1;
    const View v = view();
    const auto &page = pages[index];
    const bool master = page.config->id == 0;
    const bool on = master ? v.onCount == 0 : !v.light.on || v.mixedPower;
    unsigned changed = 0;
    for (int i = 0; i < maxDevices; ++i)
        if ((page.mask & (1U << i)) && !slots[i].waking && slots[i].dial.power(on, master)) changed |= 1U << i;
    remember(changed, Kind::Power, 0);
}

void Room::undo() {
    awaitingPalette=false;
    if (panel.pending) return browse(0);
    if (pages.empty()) return preview.undo();
    if (local.pending >= 0) {
        local.pending = -1;
        return;
    }
    const auto &p = *pages[index].config;
    if (p.device() && slots[p.id - 1].dial.browsing()) return slots[p.id - 1].dial.undo();
    if (undoPage != index) return;
    if (lastKind == Kind::LocalPreset) local.cursor = -1;
    for (int i = 0; i < maxDevices; ++i) if (undoMask & (1U << i)) slots[i].dial.undo();
    undoMask = 0;
    lastKind = Kind::Idle;
}

void Room::settleSelection(uint32_t now) {
    if ((!panel.pending && local.pending < 0) || local.applying || now - selectionTime < unsigned(settings->presetDelay)) return;
    // Keep the destination set from the last detent. Allow older jobs to
    // drain, but never replay a selection on a late or reconnected member.
    unsigned ready = 0;
    for (int i = 0; i < maxDevices; ++i) {
        if (!(selectionMask & (1U << i))) continue;
        auto &s = slots[i];
        if (!s.token && !s.rechecking && s.dial.canRecallLocal()) ready |= 1U << i;
        else if (now - selectionTime < unsigned(settings->presetDelay) + 2000) return;
    }
    if (panel.pending && !strcmp(panel.choice.key,"scenes")) {
        panel.pending=false;
        for (size_t i=0;i<local.entries.size();++i)
            if (local.entries[i].id==panel.choice.value) local.pending=int(i);
        if (local.pending<0) return;
    }
    if (panel.pending) {
        panel.pending=false;
        for (int i=0;i<maxDevices;++i) if (ready&(1U<<i)) {
            auto &s=slots[i];
            s.choice=panel.choice;
            s.choice.segment=pendingSegments[i];
            if (!s.data || s.choice.segment<0 ||
                lighting::segment(s.data->state,targetSegment(i))["id"]!=s.choice.segment) {
                s.choice={};
                s.unconfirmed=true;
                s.warningAt=now;
                ready &= ~(1U<<i);
                continue;
            }
            s.dial.queueLocal(1);
        }
        if (ready) remember(ready,Kind::LocalPreset,now);
        return;
    }
    local.cursor = local.pending;
    const auto targets=local.entries[local.cursor].targets;
    if (targets) ready &= targets;
    local.pending = -1;
    local.applying = ready;
    local.total = __builtin_popcount(targets?targets:pages[index].mask);
    local.skipped = local.total - __builtin_popcount(ready);
    sendingRevision = libraryRevision;
    for (int i = 0; i < maxDevices; ++i)
        if (ready & (1U << i)) slots[i].dial.queueLocal(local.entries[local.cursor].id);
    if (ready) remember(ready, Kind::LocalPreset, now);
    else undoMask = 0;
}

Job Room::next(uint32_t now, bool editsOnly) {
    if (pages.empty()) return {};
    for (auto &s : slots)
        if (s.unconfirmed && now - s.warningAt >= 4000) s.unconfirmed = false;
    settleSelection(now);
    const unsigned selected = pages[index].mask;
    // A short poll already in progress can stagger an otherwise simultaneous
    // press. Give it up to 80 ms from its start, without holding up the UI,
    // other edits, or subsequent presses behind a long-running request.
    bool waitForPoll = false;
    for (const auto &s : slots) {
        if (s.token && s.polling && now - s.pollStarted < 80 && s.dial.masterPending()) {
            waitForPoll = true;
            break;
        }
    }
    // Drain edits first, then poll the selected page, then other devices.
    // Metadata is optional and never acknowledges a light-state request.
    for (int pass = 0; pass < (editsOnly ? 1 : 5); ++pass) {
        for (int j = 0; j < maxDevices; ++j) {
            const int i = (cursor + j) % maxDevices;
            auto &s = slots[i];
            if (!s.config || s.token) continue;
            const bool visible = selected & (1U << i);
            Job job;
            if (pass == 0 && !s.dial.pendingEdit(now)) continue;
            if (pass && visible != (pass == 1 || pass == 3)) continue;
            if (s.rechecking) {
                // Hold queued edits behind a fresh read of the same member.
                if (now - s.failedAt < 100) continue;
                job.request.kind = Kind::Read;
            } else if (pass < 3) {
                if (waitForPoll && s.dial.masterPending()) continue;
                const uint32_t interval = s.waking ? 0 : s.duplicate ? 30000 :
                    !visible ? 6000 : s.selected && s.dial.link() == Link::Ready ? 1000 : 2000;
                job.request = s.dial.next(now, interval);
                if (pass && job.request.kind == Kind::Idle) s.selected = false;
            } else if (s.dial.link() == Link::Ready && !s.dial.pendingEdit(now)) {
                if (s.needInfo || now - s.lastInfo >= 60000) job.request.kind = Kind::Info;
                else if (s.needList && !listing) job.request.kind = Kind::List;
                else if (s.metadata>=0 && s.data && !s.needList) {
                    job.request.kind=Kind::Metadata;
                    job.revision=s.metadata;
                }
            }
            if (job.request.kind == Kind::Idle) continue;
            if (job.request.kind == Kind::Read) {
                s.wakeRead = s.waking;
                s.selected = false;
            }
            if (stateEdit(job.request.kind)) s.expected = job.request;
            s.polling = !s.rechecking && (job.request.kind == Kind::Read ||
                        job.request.kind == Kind::Info || job.request.kind == Kind::List ||
                        job.request.kind == Kind::Metadata);
            if (s.polling) s.pollStarted = now;
            if (job.request.kind == Kind::List) listing = true;
            if (job.request.kind == Kind::Preset) remember(1U << i, Kind::Preset, now);
            if (job.request.kind == Kind::LocalPreset) {
                job.revision = sendingRevision;
                job.choice=s.choice;
                s.choice={};
            }
            job.id = i + 1;
            job.host = s.config->host.c_str();
            job.address = s.address;
            if (job.request.kind == Kind::Read && now - s.resolved >= 60000) job.address = 0;
            if (!++serial) ++serial;
            job.token = s.token = serial;
            cursor = (i + 1) % maxDevices;
            return job;
        }
    }
    return {};
}

static bool matches(const Request &r, const Light &l) {
    const auto &v = r.value;
    if (r.kind == Kind::Power) return l.on == v.on;
    if (r.kind == Kind::Temperature) return l.cctSegment == v.cctSegment && l.cct == v.cct;
    if (r.kind == Kind::Brightness)
        return (!r.setPower || l.on == v.on) && l.brightness == v.brightness;
    return (v.effect < 0 || l.effect == v.effect) && (v.palette < 0 || l.palette == v.palette) &&
           l.segment == v.segment && l.rgb.r == v.rgb.r && l.rgb.g == v.rgb.g &&
           l.rgb.b == v.rgb.b && (v.white < 0 || l.white == v.white);
}

void Room::finish(const Job &job, uint32_t now, bool success, uint32_t address,
                  const Light &sample, const char *name, Presets *list, lighting::Data *data) {
    if (job.id < 1 || job.id > maxDevices || !job.token) return;
    auto &s = slots[job.id - 1];
    if (s.token != job.token) return;
    s.token = 0;
    if (job.request.kind==Kind::Metadata) {
        const int part=s.metadata++;
        if (part<3) s.metadata=nextMetadata(*settings,part+1);
        if (!data || !s.data) { s.metadata=-1; return; }
        auto &d=*s.data;
        if (part<3) {
            auto &dest=part==0?d.effects:part==1?d.palettes:d.parameters;
            if (success && data->state.is<JsonArray>()) dest=std::move(data->state);
            if (awaitingPalette && part==1) browse(0);
        } else {
            if (success) {
                if (part==3) d.previews.clear();
                for (JsonPairConst entry:data->state["p"].as<JsonObjectConst>()) {
                    d.previews["p"][entry.key()].set(entry.value());
                    if (entry.value().is<JsonArrayConst>() && d.palettes.size() &&
                        atoi(entry.key().c_str())>=int(d.palettes.size()))
                        d.previews["page"][entry.key()]=part-3;
                }
                if (source==job.id-1) refreshPanel();
            }
            if (!success || part>=34 || part-3>=(data->state["m"] | 0)) s.metadata=-1;
        }
        return;
    }
    if (job.request.kind == Kind::Info) {
        if (s.data) s.metadata=nextMetadata(*settings,0);
        if (success) s.name = name;
        s.lastInfo = now;
        s.needInfo = false;
        s.needList = true;
        return;
    }
    if (job.request.kind == Kind::List) {
        listing = s.needList = false;
        if (success && list) s.dial.setPresets(std::move(*list));
        else s.dial.listFailed();
        return;
    }
    if (job.request.kind == Kind::LocalPreset) {
        s.expected = {};
        local.applying &= ~s.config->deviceMask();
        if (*job.choice.key) {
            s.unconfirmed=!success;
            s.warningAt=now;
        } else if (!success && job.revision == libraryRevision) {
            ++local.skipped;
            s.unconfirmed=true;
            s.warningAt=now;
        }
        s.dial.finish(now, success, {});
        return;
    }
    // Check the initial connection or a previously online member once
    // more before reporting a failure. Keep the original flight open,
    // so a fresh read can confirm a missed reply without repeating a turn.
    if (!success && !s.rechecking && (s.address || s.dial.link() == Link::Connecting) &&
        (job.request.kind == Kind::Read || stateEdit(job.request.kind))) {
        s.failedAt = now;
        s.rechecking = true;
        return;
    }
    s.rechecking = false;
    if (job.request.kind == Kind::Read) {
        if (s.wakeRead) s.waking = s.wakeRead = false;
        s.duplicate = false;
        if (success && address) {
            // A DNS alias must never create a second writable copy.
            for (const auto &other : slots)
                if (&other != &s && other.address == address) s.duplicate = true;
        }
        success = success && address && !s.duplicate;
        if (success && s.lastAddress && s.lastAddress != address) {
            if (source==job.id-1) panel={};
            s.data.reset();
            s.segment=-1;
            s.choice={};
            s.expected = {};
            s.dial.disconnected(); // discard edits made against the old address
            s.dial.next(now);
            s.needInfo = true;
            s.name.clear();
            s.dial.setPresets({});
            undoMask &= ~s.config->deviceMask();
            selectionMask &= ~s.config->deviceMask();
        }
        if (success) s.lastAddress = address;
        if (!job.address) s.resolved = now;
    }
    s.dial.finish(now, success, sample);
    if (success && data && job.request.kind==Kind::Read) {
        if (!s.data) s.data.reset(new lighting::Data);
        s.data->state=std::move(data->state);
        if (data->mismatch) {s.unconfirmed=true; s.warningAt=now;}
        if (s.segment>=0 && !lighting::segment(s.data->state,s.segment)) {
            s.segment=-1;
            selectionMask &= ~s.config->deviceMask();
            if (source==job.id-1) panel={};
        }
        if (awaitingPalette || (source==job.id-1 && !panel.title.empty() && !panel.pending)) browse(0);
    }
    if (s.expected.kind != Kind::Idle && (!success || sample.brightness)) {
        s.unconfirmed = !success || (!matches(s.expected, sample) && !s.dial.masterPending());
        s.warningAt = now;
        s.expected = {};
    } else if (job.request.kind == Kind::Preset || job.request.kind == Kind::Restore) {
        s.expected = {};
        s.unconfirmed = !success;
        s.warningAt = now;
    }
    s.address = success ? address : 0;
    if (!success) {
        s.data.reset();
        s.choice={};
        if (source==job.id-1) panel={};
        s.needInfo = true;
        undoMask &= ~s.config->deviceMask();
        selectionMask &= ~s.config->deviceMask();
    }
}

void Room::disconnected() {
    awaitingPalette=false;
    panel={};
    for (auto &s : slots) {
        if (!s.config) continue;
        s.dial.disconnected();
        s.data.reset();
        s.choice={};
        s.address = s.token = 0;
        s.needInfo = true;
        s.needList = s.duplicate = s.rechecking = false;
        s.waking = s.wakeRead = s.selected = s.unconfirmed = false;
        s.expected = {};
    }
    listing = false;
    local.pending = local.cursor = -1;
    local.applying = selectionMask = 0;
    local.total = local.skipped = 0;
    undoMask = 0;
    lastKind = Kind::Idle;
}
} // namespace dial
