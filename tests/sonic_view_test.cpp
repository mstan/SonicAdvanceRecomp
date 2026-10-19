#include "sonic_view.h"
#include "vertical_view.h"
#include <cstdio>
#include <cstdlib>
#include <utility>
#define CHECK(x) do { if (!(x)) { std::fprintf(stderr,"line %d: %s\n",__LINE__,#x); std::exit(1); } } while(0)
int main() {
    struct Geometry {
        unsigned width=240, extra_left=0, extra_right=0;
        unsigned height=160, extra_top=0, extra_bottom=0;
    } view;
    sonic_view::geometry(&view,1280,720,false);CHECK(view.width==240&&view.height==160);
    for(auto dims : {std::pair{480,320},std::pair{1280,720},std::pair{1008,432},std::pair{1250,225}}) {
        sonic_view::geometry(&view,dims.first,dims.second,true);
        CHECK(view.height==208&&view.extra_top==12&&view.extra_bottom==36);
        CHECK(view.width==unsigned((std::uint64_t(dims.first)*208+dims.second/2)/dims.second));
        const auto width=view.width;sonic_view::geometry(&view,0,0,true);CHECK(view.width==width);
    }
    for (unsigned width : {284u,373u,569u,889u}) {
        view = {}; view.width=width;
        sonic_view::geometry(&view,0,0,true);
        CHECK(view.width==(width*208+80)/160&&view.height==208);
        const auto fixed=view.width;
        sonic_view::geometry(&view,0,0,true);CHECK(view.width==fixed);
    }
    sonic_view::geometry(&view,20000,200,true);CHECK(view.width==1165);
    sonic_view::geometry(&view,200,2000,true);CHECK(view.width==240);
    for(unsigned world=208;world<1200;world+=13)for(unsigned camera=0;camera<=world-160;++camera) {
        const auto top=sonic_view::top(camera,world);
        CHECK(top<=48&&top<=camera&&world-camera-160>=48-top);
    }
    for(int y=-80;y<400;++y)CHECK(sonic_view::unwrap_y(unsigned(y)&255,y+4)==y);
    CHECK(sonic_view::hud_y(0,12)==-12&&sonic_view::hud_y(152,12)==188);
    for(const auto& site:vertical_view::sites)for(unsigned top:{0u,12u,48u}) {
        unsigned value=0;CHECK(vertical_view::immediate(site.pc,site.original,top,48-top,&value));
        CHECK(value==(site.kind==vertical_view::Kind::top?unsigned(-int(top)):site.original+(site.kind==vertical_view::Kind::bias?top:48-top)));
        CHECK(!vertical_view::immediate(site.pc,site.original+1,top,48-top,&value));
    }
    unsigned biased=999;
    for (unsigned camera : {0u,5u,12u,13u,256u}) {
        CHECK(vertical_view::camera_read(0x08008340,0x030059D2,2,camera,12,&biased));
        CHECK(biased==(camera>12?camera-12:0));
    }
    CHECK(!vertical_view::camera_read(0x08008342,0x030059D2,2,256,12,&biased));
    CHECK(!vertical_view::camera_read(0x08008340,0x030059D4,2,256,12,&biased));
    CHECK(!vertical_view::camera_read(0x08008340,0x030059D2,2,256,0,&biased));
    CHECK(vertical_view::camera_read(0x08008340,0x030059D2,2,65535,12,&biased)&&biased==0);
    std::puts("fixed view, native fallback, stage limits, Y wrap, HUD and exact vertical operands passed");
}
