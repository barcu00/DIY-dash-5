#include "navigation_icon.h"
#include <array>
#include <cstdint>

namespace {
// Coverage masks are computed at compile time. Coordinates are in eighths of
// a pixel so the LCD only needs to tint and blend the three 28 px glyphs.
constexpr int side=28;
constexpr int sq(int v) { return v*v; }
constexpr int mag(int v) { return v<0?-v:v; }
constexpr bool glyph(int icon,int x,int y) {
    if(icon==0) {
        const int u=x-112,v=y-132,r=sq(u)+sq(v);
        const bool arc=r<=sq(104) && r>=sq(86) && v<=42;
        const bool marks=(mag(u)<8 && v>=-88 && v<-64) ||
            (mag(mag(u)+v)<11 && v<-43 && v>=-66) ||
            (mag(v)<8 && mag(u)>=68 && mag(u)<=90);
        const bool needle=u>=0 && u<=61 && mag(u+v)*5<=72-u;
        return arc || marks || needle || r<=sq(22) ||
            (v>=49 && v<=64 && mag(u)<=64);
    }
    if(icon==1) {
        // A raked flagstaff and a continuous folded chequered cloth.
        const int u=x+(y-24)/8-34;
        if(mag(u)<=9 && y>=12 && y<=212) return true;
        if(u<0 || u>166) return false;
        const int v=y-30+(u<42?u/4:u<124?10-(u-42)/4:(u-124)/4-10);
        if(v<0 || v>=114) return false;
        return v<10 || v>=104 || u>=156 || ((u/42+v/38)%2==0);
    }
    for(int row=0;row<3;row++) {
        const int v=y-(44+68*row);
        const int u=x-(row==1?154:70);
        const int r=sq(u)+sq(v);
        if((r>=sq(12) && r<=sq(27)) ||
           (mag(v)<=8 && mag(u)>=24 && x>=12 && x<=212)) return true;
    }
    return false;
}
constexpr auto mask(int icon) {
    std::array<uint8_t,side*side> alpha{};
    for(int y=0;y<side;y++) for(int x=0;x<side;x++){
        int n=0;
        for(int v=1;v<8;v+=2) for(int u=1;u<8;u+=2)
            n+=glyph(icon,x*8+u,y*8+v);
        alpha[y*side+x]=(255*n+8)/16;
    }
    return alpha;
}
constexpr auto dash=mask(0),track=mask(1),settings=mask(2);
constexpr lv_img_dsc_t image(const uint8_t* data) {
    lv_img_dsc_t img{};
    img.header.cf=LV_IMG_CF_ALPHA_8BIT;
    img.header.w=img.header.h=side;
    img.data_size=side*side;
    img.data=data;
    return img;
}
constexpr lv_img_dsc_t icons[]={image(dash.data()),image(track.data()),image(settings.data())};
}

void drawNavigationIcon(lv_event_t* event) {
    const auto index=reinterpret_cast<intptr_t>(lv_event_get_user_data(event));
    if(index<0 || index>2) return;
    auto* button=lv_event_get_target(event);
    auto* label=lv_obj_get_child(button,0);
    lv_area_t bounds;
    lv_obj_get_coords(label,&bounds);
    const int left=bounds.x1-side-11,top=(bounds.y1+bounds.y2+1-side)/2;
    lv_area_set(&bounds,left,top,left+side-1,top+side-1);
    lv_draw_img_dsc_t d;
    lv_draw_img_dsc_init(&d);
    d.recolor=lv_obj_get_style_text_color(button,0);
    d.recolor_opa=LV_OPA_COVER;
    lv_draw_img(lv_event_get_draw_ctx(event),&d,&bounds,&icons[index]);
}
