#include "lighting.h"
#include "library.h"
#include <algorithm>
#include <cstring>
#include <strings.h>
#include <cstdio>

namespace lighting {
Data::Data() : state(library::document()), effects(library::document()),
    palettes(library::document()), parameters(library::document()), previews(library::document()) {}

JsonObjectConst segment(JsonVariantConst state, int id) {
    if (id < 0) id = state["mainseg"] | -1;
    JsonObjectConst match;
    for (JsonObjectConst s : state["seg"].as<JsonArrayConst>()) {
        if (!s["id"].is<uint8_t>() || s["id"] != id) continue;
        if (match || s["stop"] == 0 || s["frz"].as<bool>()) return {};
        match = s;
    }
    return match;
}

static bool valid(const char *s) {
    if (!s || !*s || strlen(s)>96 || !strncasecmp(s,"RSVD",4) || !strncasecmp(s,"reserved",8)) return false;
    for (auto p=s; *p; ++p) if ((unsigned char)*p < 32) return false;
    return true;
}
int find(JsonVariantConst list, const char *name) {
    if (!valid(name)) return -1;
    int i=0, id=-1;
    for (JsonVariantConst entry : list.as<JsonArrayConst>()) {
        if (entry == name) {
            if (id >= 0 || i>255) return -1;
            id=i;
        }
        ++i;
    }
    return id;
}
static bool matrix(JsonObjectConst s) {
    return (s["stopY"] | 0) - int64_t(s["startY"] | 0) > 1;
}
static bool contains(const std::string &lines, const char *s) {
    return !lines.empty() && ("|"+lines+"|").find(std::string("|")+s+"|") != std::string::npos;
}
void Panel::select(int i) {
    index=i;
    if (rows.empty() || i<0 || i>=int(rows.size())) return;
    const int n=int(rows.size());
    previous=rows[(i+n-1)%n].name;
    next=rows[(i+1)%n].name;
    snprintf(choice.name,sizeof(choice.name),"%s",rows[i].name.c_str());
    choice.value=rows[i].id;
}
bool catalogue(Panel &p, JsonVariantConst list, JsonObjectConst seg, bool palette,
               const std::string &favourites, const std::string &hidden) {
    const char *key=palette?"pal":"fx";
    if (!seg[key].is<uint8_t>() || list.size()>256) return false;
    p.title=palette?"PALETTE":"EFFECT";
    strcpy(p.choice.key,key);
    int id=0;
    for (JsonVariantConst entry : list.as<JsonArrayConst>()) {
        const char *name=entry.as<const char *>();
        if (valid(name) && entry.as<JsonString>().size()==strlen(name) && !contains(hidden,name) &&
            (palette || matrix(seg) || strncasecmp(name,"2D ",3)))
            p.rows.push_back({id,name});
        ++id;
    }
    if (!favourites.empty()) std::stable_partition(p.rows.begin(),p.rows.end(),[&](const dial::Preset &r){
        return contains(favourites,r.name.c_str());
    });
    for (size_t i=0;i<p.rows.size();++i) if (p.rows[i].id==seg[key]) p.select(int(i));
    return !p.rows.empty();
}
void customPalettes(Panel &p,const Data &d,JsonObjectConst seg,const config::Settings &settings) {
    if (!seg["pal"].is<uint8_t>() || !d.palettes.is<JsonArrayConst>() || !d.palettes.size()) return;
    for (JsonPairConst item:d.previews["page"].as<JsonObjectConst>()) {
        char *end=nullptr;
        const long id=strtol(item.key().c_str(),&end,10);
        if (*end || id<long(d.palettes.size()) || id>255) continue;
        const std::string name="Custom #"+std::to_string(id);
        if (!contains(settings.hiddenNames,name.c_str())) p.rows.emplace_back(int(id),name);
    }
    if (!settings.favourites.empty()) std::stable_partition(p.rows.begin(),p.rows.end(),[&](const dial::Preset &r){
        return contains(settings.favourites,r.name.c_str());
    });
    p.index=-1;
    for (int i=0;i<int(p.rows.size());++i) if (seg["pal"]==p.rows[i].id) p.select(i);
}

void preview(Panel &p, JsonVariantConst data) {
    p.colours=0;
    if (p.index<0) return;
    const std::string id=std::to_string(p.rows[p.index].id);
    p.choice.customPage=data["page"][id] | -1;
    for (JsonArrayConst c : data["p"][id].as<JsonArrayConst>()) {
        if (c.size()!=4 || !c[1].is<uint8_t>() || !c[2].is<uint8_t>() || !c[3].is<uint8_t>()) continue;
        p.preview[p.colours++]={c[1].as<uint8_t>(),c[2].as<uint8_t>(),c[3].as<uint8_t>()};
        if (p.colours==8) break;
    }
}
std::vector<std::pair<std::string,std::string>> controls(JsonObjectConst s, JsonVariantConst meta) {
    const char *keys[]={"sx","ix","c1","c2","c3","o1","o2","o3"};
    const char *labels[]={"Speed","Intensity","Custom 1","Custom 2","Custom 3","Option 1","Option 2","Option 3"};
    std::vector<std::pair<std::string,std::string>> out;
    if (!s["fx"].is<uint8_t>()) return out;
    auto entry=meta[s["fx"].as<int>()];
    std::string text=entry | "!,!";
    text=text.substr(0,text.find(';'));
    const auto at=text.find('@');
    if (at!=std::string::npos) text.erase(0,at+1);
    for (int i=0;i<8 && !text.empty();++i) {
        auto end=text.find(',');
        auto label=text.substr(0,end);
        if (valid(label.c_str()) && (i<5?s[keys[i]].is<uint8_t>():s[keys[i]].is<bool>()))
            out.emplace_back(keys[i],label=="!"?labels[i]:label);
        if (end==std::string::npos) break;
        text.erase(0,end+1);
    }
    return out;
}
int saturation(dial::Rgb c) {
    int hi=std::max({c.r,c.g,c.b}), lo=std::min({c.r,c.g,c.b});
    return hi ? 100-(100*lo+hi/2)/hi : 0;
}
static bool colourEdit(const Choice &q,JsonObjectConst s,JsonObject to,JsonObject back) {
    const int slot=q.colour;
    if (slot<0 || slot>2) return false;
    auto c=s["col"][slot].as<JsonArrayConst>();
    if (c.size()!=3 && c.size()!=4) return false;
    for (JsonVariantConst v:c) if (!v.is<uint8_t>()) return false;
    const int caps=s["lc"] | (c.size()==4?3:1);
    auto col=to["col"].to<JsonArray>(), original=back["col"].to<JsonArray>();
    for (int i=0;i<slot;++i) { col.add<JsonArray>(); original.add<JsonArray>(); }
    original.add(c);
    auto channels=col.add<JsonArray>();
    dial::Rgb rgb{c[0].as<uint8_t>(),c[1].as<uint8_t>(),c[2].as<uint8_t>()};
    int white=c[3] | -1;
    if (!strcmp(q.key,"white")) {
        if (!(caps&2) || white<0 || q.value>100) return false;
        white=(q.value*255+50)/100;
    } else {
        if (!(caps&1)) return false;
        if (!strcmp(q.key,"hue")) {
            if (q.value>=360) return false;
            rgb=dial::wheel(q.value);
            if (slot==0) {
                for (auto k:{"fx","pal"}) if (s[k].is<uint8_t>()) {to[k]=0;back[k]=s[k];}
            }
        } else if (!strcmp(q.key,"value")) {
            if (q.value>100) return false;
            const int hi=std::max({rgb.r,rgb.g,rgb.b});
            const int level=(q.value*255+50)/100;
            auto scale=[&](int v){return uint8_t(hi?(v*level+hi/2)/hi:level);};
            rgb={scale(rgb.r),scale(rgb.g),scale(rgb.b)};
        } else {
            if (q.value>100) return false;
            const int hi=std::max({rgb.r,rgb.g,rgb.b});
            auto pure=dial::wheel(dial::hueOf(rgb));
            auto channel=[&](int v){return uint8_t((hi*(25500-(255-v)*q.value)+12750)/25500);};
            rgb={channel(pure.r),channel(pure.g),channel(pure.b)};
        }
    }
    channels.add(rgb.r); channels.add(rgb.g); channels.add(rgb.b);
    if (white>=0) channels.add(white);
    return true;
}
bool edit(const Choice &q, JsonObjectConst live,std::string &send,std::string &undo) {
    const auto state=live["state"];
    auto s=segment(state,q.segment);
    if (!s || !state["on"].as<bool>() || live["info"]["live"].as<bool>() || q.value<0) return false;
    auto body=library::document(), previous=library::document();
    body["udpn"]["nn"]=previous["udpn"]["nn"]=true;
    auto to=body["seg"].add<JsonObject>(), back=previous["seg"].add<JsonObject>();
    to["id"]=s["id"]; back["id"]=s["id"];
    std::string k=q.key;
    if (k=="hue" || k=="sat" || k=="white" || k=="value") {
        if (!colourEdit(q,s,to,back)) return false;
    } else {
        if (s[k].isNull()) return false;
        int value=q.value;
        if (k=="fx" || k=="pal") {
            if (k=="pal" && q.customPage>=0) {
                if (!live["custom"][std::to_string(value)].is<JsonArrayConst>() ||
                    !live["palettes"].size() || value<int(live["palettes"].size())) return false;
            } else value=find(live[k=="fx"?"effects":"palettes"],q.name);
            if (value<0 || !s[k].is<uint8_t>() || (k=="pal" && value && !((s["lc"] | 1)&1)) ||
                (k=="fx" && !matrix(s) && !strncasecmp(q.name,"2D ",3))) return false;
        } else if (k!="on" && k!="bri" && k!="cct") {
            if (k!="sx" && k!="ix" && k!="c1" && k!="c2" && k!="c3" && k!="o1" && k!="o2" && k!="o3") return false;
            if (find(live["effects"],q.effect)!=(s["fx"] | -2)) return false;
        }
        if (k=="cct" && !((s["lc"] | 0)&4)) return false;
        if (value>(k=="c3"?31:255)) return false;
        back[k]=s[k];
        if (k=="on" || k[0]=='o') to[k]=bool(value);
        else to[k]=value;
    }
    if (previous.overflowed() || body.overflowed()) return false;
    send.clear();undo.clear();
    return serializeJson(body,send)==measureJson(body) && serializeJson(previous,undo)==measureJson(previous);
}

bool matches(JsonVariantConst state,const std::string &expected) {
    auto doc=library::document();
    if (deserializeJson(doc,expected)) return false;
    const auto patch=doc["seg"][0].as<JsonObjectConst>();
    if (!patch["id"].is<uint8_t>()) return false;
    const auto current=segment(state,patch["id"].as<int>());
    if (!current) return false;
    for (JsonPairConst field:patch) {
        if (field.key()=="col") {
            int slot=0;
            for (JsonArrayConst channels:field.value().as<JsonArrayConst>()) {
                int n=0;
                for (JsonVariantConst value:channels) if (current["col"][slot][n++]!=value) return false;
                ++slot;
            }
        } else if (current[field.key()]!=field.value()) return false;
    }
    return true;
}
}
