#include "ui.h"
#include "ui/editor_widgets.h"
#include <algorithm>
#include <cstdio>

namespace {
constexpr int kPlane=10, kHue=11, kCancel=12, kApply=13, kUndo=14, kKey=20;
constexpr int width=414, height=256;
const char* titles[]={"BACKGROUND","TILE FILL","BORDER","ACCENT"};
// Keep all 24 bits until the value is rendered on a particular LCD.
uint32_t rgbFromHsv(lv_color_hsv_t hsv) {
    unsigned v=(hsv.v*255+50)/100;
    unsigned lo=(v*(100-hsv.s)+50)/100;
    unsigned t=((v-lo)*(hsv.h%60)+30)/60;
    const unsigned up=lo+t,down=v-t;
    const unsigned values[][3]={{v,up,lo},{down,v,lo},{lo,v,up},{lo,down,v},{up,lo,v},{v,lo,down}};
    const auto& c=values[(hsv.h/60)%6];
    return (c[0]<<16)|(c[1]<<8)|c[2];
}
lv_color_hsv_t hsvFromRgb(uint32_t c) {
    return lv_color_rgb_to_hsv((c>>16)&255,(c>>8)&255,c&255);
}
}

void Ui::openColorPicker(unsigned index) {
    if(picker_.root || index>=4) return;
    auto& p=picker_;
    p.index=index;
    p.rgb=settingsConfig().theme.color(index);
    p.hsv=hsvFromRgb(p.rgb);
    p.root=EditorWidgets::panel(settings_,0,0,800,480);
    lv_obj_set_style_bg_color(p.root,lv_color_hex(0x0B1016),0);
    lv_obj_set_style_bg_opa(p.root,LV_OPA_COVER,0);
    EditorWidgets::label(p.root,titles[index],24,18,&lv_font_montserrat_24);
    EditorWidgets::label(p.root,"SATURATION  /  BRIGHTNESS",24,60,&lv_font_montserrat_12,UiTheme::muted());
    auto area=[&](int y,int h,int action) {
        auto* o=lv_obj_create(p.root);
        lv_obj_remove_style_all(o);
        lv_obj_set_pos(o,24,y);
        lv_obj_set_size(o,width,h);
        lv_obj_clear_flag(o,LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_add_flag(o,LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_event_cb(o,colorDraw,LV_EVENT_DRAW_MAIN,nullptr);
        lv_obj_add_event_cb(o,colorEvent,LV_EVENT_PRESSING,reinterpret_cast<void*>(intptr_t(action)));
        return o;
    };
    p.plane=area(82,height,kPlane);
    p.hue=area(357,44,kHue);
    EditorWidgets::label(p.root,"HUE",24,414,&lv_font_montserrat_12,UiTheme::muted());
    EditorWidgets::label(p.root,"HEX   /   RRGGBB",466,28,&lv_font_montserrat_14,UiTheme::muted());
    p.swatch=EditorWidgets::panel(p.root,466,62,90,54);
    lv_obj_set_style_border_width(p.swatch,1,0);
    lv_obj_set_style_border_color(p.swatch,UiTheme::muted(),0);
    p.hex=EditorWidgets::label(p.root,"",572,74,&lv_font_montserrat_24);
    for(int i=0;i<16;i++){
        char digit[]={"0123456789ABCDEF"[i],0};
        auto* key=EditorWidgets::button(p.root,digit,466+79*(i%4),132+54*(i/4),73,48,colorEvent,kKey+i);
        lv_obj_set_style_bg_color(key,lv_color_hex(0x1C2732),0);
        lv_obj_set_style_text_font(lv_obj_get_child(key,0),&lv_font_montserrat_20,0);
    }
    EditorWidgets::button(p.root,"UNDO",682,14,92,38,colorEvent,kUndo);
    EditorWidgets::button(p.root,"CANCEL",466,356,148,60,colorEvent,kCancel);
    auto* apply=EditorWidgets::button(p.root,"APPLY",624,356,150,60,colorEvent,kApply,true);
    lv_obj_set_style_bg_color(apply,UiTheme::blue(),0);
    lv_obj_set_style_text_color(lv_obj_get_child(apply,0),lv_color_black(),0);
    EditorWidgets::label(p.root,"Drag to pick a color or enter six hex digits.",466,434,&lv_font_montserrat_12,UiTheme::muted());
    refreshColorPicker();
}

void Ui::refreshColorPicker() {
    auto& p=picker_;
    char text[10];
    std::snprintf(text,sizeof text,"#%06X",unsigned(p.rgb));
    if(p.digits && p.digits<6) for(unsigned i=p.digits+1;i<=6;i++) text[i]='_';
    lv_label_set_text(p.hex,text);
    lv_obj_set_style_bg_color(p.swatch,lv_color_hex(p.rgb),0);
    lv_obj_invalidate(p.plane);
    lv_obj_invalidate(p.hue);
}

void Ui::colorEvent(lv_event_t* e) {
    auto* ui=instance_;
    if(!ui || ui->pending_settings_exit_) return;
    int action=int(reinterpret_cast<intptr_t>(lv_event_get_user_data(e)));
    if(action>=1 && action<=4){ui->openColorPicker(action-1);return;}
    auto& p=ui->picker_;
    if(!p.root) return;
    if(action==kApply || action==kCancel){
        if(action==kApply){
            if(p.digits && p.digits<6) return;
            auto* next=ui->draftCandidate(ui->settings_draft_);
            if(!next) return;
            next->theme.preset=DisplayTheme::custom;
            next->theme.rgb[p.index]=p.rgb;
            if(!ui->stageSettings(*next,false)) return;
            ui->refreshThemePreview();
        }
        lv_obj_del_async(p.root);
        p={};
        return;
    }
    if(action==kHue || action==kPlane){
        lv_point_t at;
        lv_indev_get_point(lv_indev_get_act(),&at);
        lv_area_t a;
        lv_obj_get_coords(lv_event_get_target(e),&a);
        const int x=std::clamp(int(at.x-a.x1),0,width-1);
        if(action==kHue) {
            unsigned h=359*x/(width-1);
            if(!p.digits && p.hsv.h==h) return;
            p.hsv.h=h;
        } else {
            const int y=std::clamp(int(at.y-a.y1),0,height-1);
            unsigned s=100*x/(width-1),v=100-100*y/(height-1);
            if(!p.digits && p.hsv.s==s && p.hsv.v==v) return;
            p.hsv.s=s; p.hsv.v=v;
        }
        p.digits=0;
        p.rgb=rgbFromHsv(p.hsv);
    } else if(action==kUndo){
        p.digits=0;
        p.rgb=ui->settingsConfig().theme.color(p.index);
        p.hsv=hsvFromRgb(p.rgb);
    } else if(action>=kKey && action<kKey+16) {
        if(p.digits==6) p.digits=0;
        const int shift=4*(5-p.digits++);
        p.rgb=(p.rgb & ~(15U<<shift)) | (uint32_t(action-kKey)<<shift);
        p.hsv=hsvFromRgb(p.rgb);
    }
    ui->refreshColorPicker();
}

void Ui::colorDraw(lv_event_t* e) {
    auto* object=lv_event_get_target(e);
    auto* ctx=lv_event_get_draw_ctx(e);
    const auto& p=instance_->picker_;
    lv_area_t a;
    lv_obj_get_coords(object,&a);
    lv_draw_rect_dsc_t d;
    lv_draw_rect_dsc_init(&d);
    int x,y;
    if(object==p.plane){
        d.bg_grad.dir=LV_GRAD_DIR_HOR;
        d.bg_grad.stops_count=2;
        d.bg_grad.stops[0].frac=0;
        d.bg_grad.stops[1].frac=255;
        for(int row=0;row<height;row+=2){
            const auto v=uint8_t(100-100*row/(height-2));
            d.bg_grad.stops[0].color=lv_color_hsv_to_rgb(p.hsv.h,0,v);
            d.bg_grad.stops[1].color=lv_color_hsv_to_rgb(p.hsv.h,100,v);
            lv_area_t strip=a;
            strip.y1+=row;
            strip.y2=strip.y1+1;
            lv_draw_rect(ctx,&d,&strip);
        }
        x=a.x1+p.hsv.s*(width-1)/100;
        y=a.y2-p.hsv.v*(height-1)/100;
    } else {
        for(int col=0;col<width;col+=2){
            lv_area_t strip=a;
            strip.x1+=col;
            strip.x2=strip.x1+1;
            d.bg_color=lv_color_hsv_to_rgb(col*360/width,100,100);
            lv_draw_rect(ctx,&d,&strip);
        }
        x=a.x1+p.hsv.h*(width-1)/359;
        y=(a.y1+a.y2)/2;
    }
    lv_draw_rect_dsc_init(&d);
    d.bg_opa=LV_OPA_TRANSP;
    d.border_width=2;
    d.radius=LV_RADIUS_CIRCLE;
    for(int r:{10,8}){
        d.border_color=r==10?lv_color_black():lv_color_white();
        lv_area_t mark;
        lv_area_set(&mark,x-r,y-r,x+r,y+r);
        lv_draw_rect(ctx,&d,&mark);
    }
}

