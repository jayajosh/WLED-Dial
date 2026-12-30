#include "room.h"
#include <cassert>
#include <cstdio>
#include <cstring>

using namespace dial;

int main() {
    for (bool optional : {false,true}) for (int palette : {0,1}) {
        config::Settings settings;
        settings.pages.emplace_back(1,"test.local");
        settings.palettePage=palette;
        settings.advanced=false;
        settings.modeOrder="tse";
        settings.wakeMode=3;
        settings.startAtWake=true;
        if (optional) {
            settings.extraPages="q";
            settings.palettePresets="Forest|Missing|Ocean|Forest";
        }
        Room room;
        room.configure(settings);
        room.setLibrary(1,{{1,"Scene",1}});
        Light l;
        l.on=true;
        l.brightness=100;
        l.segment=l.cctSegment=7;
        l.cct=100;
        lighting::Data d;
        const char state[]=R"({"mainseg":7,"on":true,"seg":[{"id":7,"lc":7,"fx":2,"pal":0,"col":[[255,0,0]]}]})";
        assert(!deserializeJson(d.state,state));
        room.finish(room.next(0),1,true,1,l,"",nullptr,&d);
        room.finish(room.next(2),3,true,1,l);
        Presets list{{2,"Night"}};
        room.finish(room.next(4),5,true,1,l,"",&list);
        if (palette || optional) {
            auto job=room.next(6);
            assert(job.request.kind==Kind::Metadata && job.revision==1);
            assert(!deserializeJson(d.state,R"(["Default","Ocean","Forest"])"));
            room.finish(job,7,true,1,l,"",nullptr,&d);
            job=room.next(8);
            assert(job.request.kind==Kind::Metadata && job.revision==3);
            d.state.clear();
            room.finish(job,9,true,1,l,"",nullptr,&d);
        }
        assert(!room.next(10).id);
        auto middle=[&] {
            auto v=room.view();
            if (palette) assert(v.panel && v.panel->title=="PALETTE");
            else assert(!v.panel && v.mode==Mode::Hue);
        };
        assert(room.view().mode==Mode::Brightness && !room.view().panel);
        room.swipe(Swipe::Up);
        middle();
        if (palette) room.turn(1,11);
        room.swipe(Swipe::Up);
        assert(!room.view().panel && room.view().mode==Mode::Presets);
        room.swipe(Swipe::Up);
        if (optional) {
            const auto p=room.view().panel;
            assert(p && p->palettePresets && p->rows.size()==2 && p->rows[0].name=="Forest");
            room.turn(1,20);
            assert(p->pending && !strcmp(p->choice.name,"Forest"));
            room.swipe(Swipe::Up);
        }
        assert(!room.view().panel && room.view().mode==Mode::Brightness && !room.next(500).id);
        room.swipe(Swipe::Down);
        if (optional) {
            assert(room.view().panel && room.view().panel->palettePresets);
            room.swipe(Swipe::Down);
        }
        assert(room.view().mode==Mode::Presets);
        room.swipe(Swipe::Down);
        middle();
        settings.wakeMode=1;
        room.wake();
        assert(!deserializeJson(d.state,state));
        room.finish(room.next(510),511,true,1,l,"",nullptr,&d);
        middle();
        if (optional) {
            room.swipe(Swipe::Up);
            room.swipe(Swipe::Up);
            room.turn(1,520);
            assert(!room.next(969).id);
            const auto job=room.next(970);
            assert(job.request.kind==Kind::LocalPreset && !strcmp(job.choice.key,"pal"));
            JsonDocument live,body;
            assert(!deserializeJson(d.state,state));
            live["state"]=d.state;
            live["palettes"].add("Default");
            live["palettes"].add("Forest");
            live["palettes"].add("Ocean");
            std::string post,undo;
            assert(lighting::edit(job.choice,live.as<JsonObjectConst>(),post,undo));
            assert(!deserializeJson(body,post));
            const auto patch=body["seg"][0].as<JsonObjectConst>();
            assert(body.size()==2 && patch.size()==2 && patch["id"]==7 && patch["pal"]==1);
        } else if (palette) {
            room.turn(1,520);
            const auto job=room.next(970);
            assert(job.request.kind==Kind::LocalPreset && !strcmp(job.choice.key,"pal"));
            assert(!strcmp(job.choice.name,"Ocean") && job.choice.segment==7);
        }
    }
    puts("PASS: three modes, colour/palette, wake, legacy settings, wrap and cancellation");
}
