#include "arrival.hpp"
#include "controls.hpp"
#include "undertow/network.hpp"
#include <Windows.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <memory>
#include <stdexcept>
#include <string>
#define STBI_NO_STDIO
#define STBI_ONLY_PNG
#include <stb_image.h>

namespace undertow {
namespace {
constexpr COLORREF paper=RGB(246,249,244),soft=RGB(187,207,204),night=RGB(8,28,30);
struct Image {
    int w{},h{};
    std::unique_ptr<stbi_uc,decltype(&stbi_image_free)> pixels{nullptr,stbi_image_free};
    void read(const wchar_t* name) {
        if(pixels)return;
        const auto app=GetModuleHandleW(nullptr);
        auto entry=FindResourceW(app,name,RT_RCDATA);
        auto data=entry?LoadResource(app,entry):nullptr;
        auto bytes=data?static_cast<const stbi_uc*>(LockResource(data)):nullptr;
        if(!bytes)throw std::runtime_error("Missing portrait");
        pixels.reset(stbi_load_from_memory(bytes,int(SizeofResource(app,entry)),&w,&h,nullptr,4));
        if(!pixels)throw std::runtime_error("Cannot open the hunter portrait");
        // A fixed crop keeps every face clear of the menu. Decode once
        // per hunter. Cycling a setting only blits the cached image.
        for(int y=0;y<h;++y)for(int x=0;x<w;++x) {
            auto p=pixels.get()+(y*w+x)*4;
            float a=std::clamp((float(x)/w-.18f)/.526f,0.f,1.f);
            a=a*a*(3-2*a);
            float b=std::clamp((float(y)/h-.78f)*2.2f,0.f,1.f);
            const float contrast=(.043f+.957f*a)*(1-b*b);
            auto channel=[&](float c,float base) {return stbi_uc(base+(c-base)*contrast);};
            const auto red=channel(p[0],4);
            p[0]=channel(p[2],20);p[1]=channel(p[1],18);p[2]=red;
        }
    }
    void paint(HDC dc,int width,int height) const {
        BITMAPINFO info{};
        auto& b=info.bmiHeader;
        b.biSize=sizeof b;b.biWidth=w;b.biHeight=-h;b.biPlanes=1;b.biBitCount=32;
        SetStretchBltMode(dc,HALFTONE);SetBrushOrgEx(dc,0,0,nullptr);
        const float scale=std::min(float(width)/w,float(height)/h);
        const int dx=int(std::round(scale*w)),dy=int(std::round(scale*h));
        // Grow the side with empty space for very wide displays.
        RECT fill{0,0,width,height};auto base=CreateSolidBrush(RGB(5,18,20));
        FillRect(dc,&fill,base);DeleteObject(base);
        StretchDIBits(dc,width-dx,(height-dy)/2,dx,dy,0,0,w,h,pixels.get(),&info,DIB_RGB_COLORS,SRCCOPY);
    }
};
struct Choice {
    int hunter{},rival{},row{};
    bool island{true},duel{},pad{};
    std::array<Image,4> art{};
    static constexpr int rows=5;
    static constexpr std::array names{L"Kestrel",L"Rook",L"Mantle",L"Sail"};
    static constexpr std::array labels{L"FIELD_KESTREL",L"FIELD_ROOK",L"FIELD_MANTLE",L"FIELD_SAIL"};
    int other() const {return (hunter<2?2:0)+rival;}
    void alter(int step) {
        switch(row) {
            case 0:hunter=(hunter+4+step)%4;break;
            case 1:rival=1-rival;break;
            case 2:island=!island;break;
            case 3:duel=!duel;break;
        }
    }
    void select(int delta){row=(row+rows+delta)%rows;}
    struct Layout {
        int w,h;
        float scale;
        Layout(int x,int y):w(x),h(y),scale(std::min(w/1080.f,h/614.f)) {}
        int x(float v)const{return int(std::lround(.064f*w+scale*v));}
        int y(float v)const{return int(std::lround(.5f*h+(v-307)*scale));}
        int hit(int at,int down) const {
            if(at<x(-18)||at>x(397))return -1;
            if(down>=y(79)&&down<y(176))return 0;
            for(int i=1;i<=3;++i)if(std::abs(down-y(212.f+47*i))<24*scale)return i;
            return down>=y(425)&&down<=y(479)&&at<x(186)?4:-1;
        }
    };
    void paint(HDC dc,Layout l) {
        auto& image=art[hunter];image.read(labels[hunter]);image.paint(dc,l.w,l.h);
        const auto light=hunter<2?RGB(163,242,234):RGB(253,198,130);
        auto rectangle=[&](float x,float y,float width,float height,COLORREF tone) {
            RECT rect{l.x(x),l.y(y),l.x(x+width),std::max(l.y(y)+1,l.y(y+height))};
            auto brush=CreateSolidBrush(tone);FillRect(dc,&rect,brush);DeleteObject(brush);
        };
        SetBkMode(dc,TRANSPARENT);
        auto type=[&](const wchar_t* label,float x,float y,float size,COLORREF tone,
                      int weight=FW_NORMAL,int align=0,float track=0.f) {
            auto font=CreateFontW(-std::max(9,int(std::round(l.scale*size))),0,0,0,weight,FALSE,FALSE,FALSE,
                DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,ANTIALIASED_QUALITY,DEFAULT_PITCH,L"Segoe UI");
            auto old=SelectObject(dc,font);
            SetTextCharacterExtra(dc,int(std::round(track*l.scale)));
            SIZE bounds{};const auto n=lstrlenW(label);
            GetTextExtentPoint32W(dc,label,n,&bounds);SetTextColor(dc,tone);
            TextOutW(dc,l.x(x)-align*int(bounds.cx)/2,l.y(y)-int(bounds.cy)/2,label,n);
            SelectObject(dc,old);DeleteObject(font);
        };
        type(hunter<2?L"HUNTERS WAKE    /    CYBORG":L"HUNTERS WAKE    /    ALIEN",
             0,69,14,light,FW_SEMIBOLD,0,2);
        type(names[hunter],-3,132,61,paper,FW_LIGHT);
        auto arrows=[&](int idx,float y) {
            auto ink=idx==row?light:RGB(150,175,171);
            type(L"‹",329,y-1,30,ink,FW_NORMAL,1);type(L"›",377,y-1,30,ink,FW_NORMAL,1);
        };
        arrows(0,135);
        constexpr std::array talents{L"Track from range. Dodge more often.",L"Hold the longest sightlines through the trees.",
            L"Close the gap. Reach farther and take less damage.",L"Blend into cover and move quietly at a faster pace."};
        type(island?talents[hunter]:(hunter<2?L"Hold a clear sightline to finish a track.":
             L"Use a pulse to approach unseen. Strike up close."),0,185,17.4f,soft);
        rectangle(0,218,388,1,RGB(57,79,80));
        std::array words{names[other()],island?L"Wild Island":L"Tide Station",duel?L"Local duel":L"Solo practice"};
        constexpr std::array lines{L"Rival",L"Ground",L"Match"};
        for(int i=0;i<3;++i) {
            auto y=259.f+i*47.f;
            type(lines[i],0,y,18,row==i+1?light:soft);type(words[i],298,y,18,paper,FW_MEDIUM,2);
            arrows(i+1,y);
        }
        if(row<4) {
            const float y=row==0?132.f:212.f+row*47.f;
            rectangle(-15,y-10,2,21,light);
        }
        if(row==4)rectangle(-3,424,181,55,paper);
        rectangle(0,427,175,49,light);
        type(L"Begin hunt",87.5f,451,19,night,FW_SEMIBOLD,1);
        type(island?L"5 min preparation    /    15 min hunt":L"24 s preparation    /    2 min hunt",0,507,15,soft);
        type(pad?L"D-pad    Choose          A    Begin          B    Back":
             L"Arrows    Choose          Enter    Begin          Esc    Back",0,564,14,soft);
    }
};
} // namespace

bool chooseHunt(SDL_Window* window,Controller& controller,NetworkOptions& net,bool& island,bool& duel) {
    auto handle=static_cast<HWND>(SDL_GetPointerProperty(SDL_GetWindowProperties(window),
                                                     SDL_PROP_WINDOW_WIN32_HWND_POINTER,nullptr));
    if(!handle)throw std::runtime_error("Cannot open the hunt selection");
    Choice choice;
    choice.duel=duel;choice.island=island;
    choice.hunter=net.startAlien?2+net.roster.sail:int(net.roster.rook);
    choice.rival=net.startAlien?net.roster.rook:net.roster.sail;
    bool redraw=true,begin=false;
    auto measure=[&] {
        RECT area{};GetClientRect(handle,&area);
        return Choice::Layout(std::max(1,int(area.right)),std::max(1,int(area.bottom)));
    };
    auto paint=[&] {
        auto rect=measure();
        auto target=GetDC(handle);
        if(!target)return;
        auto canvas=CreateCompatibleDC(target);
        auto buffer=CreateCompatibleBitmap(target,rect.w,rect.h);
        if(canvas&&buffer) {
            auto old=SelectObject(canvas,buffer);
            choice.paint(canvas,rect);
            BitBlt(target,0,0,rect.w,rect.h,canvas,0,0,SRCCOPY);
            SelectObject(canvas,old);
        }
        if(buffer)DeleteObject(buffer);
        if(canvas)DeleteDC(canvas);
        ReleaseDC(handle,target);
    };
    auto cursor=[&](float x,float y,bool click) {
        int windowW,windowH;
        if(!SDL_GetWindowSize(window,&windowW,&windowH)||!windowW||!windowH)return;
        auto l=measure();
        int left=int(x*l.w/windowW),top=int(y*l.h/windowH);
        const auto hit=l.hit(left,top);
        if(hit<0)return;
        redraw|=hit!=choice.row || choice.pad || click;
        choice.row=hit;choice.pad=false;
        if(click) {
            if(hit==4)begin=true;
            else choice.alter(left>l.x(305)&&left<l.x(352)?-1:1);
        }
    };
    while(!begin) {
        if(redraw){paint();redraw=false;}
        SDL_Event e;
        if(SDL_WaitEventTimeout(&e,22))do {
            switch(e.type) {
                case SDL_EVENT_QUIT:case SDL_EVENT_WINDOW_CLOSE_REQUESTED:return false;
                case SDL_EVENT_WINDOW_EXPOSED:case SDL_EVENT_WINDOW_RESTORED:
                case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:redraw=true;break;
                case SDL_EVENT_MOUSE_MOTION:cursor(e.motion.x,e.motion.y,false);break;
                case SDL_EVENT_MOUSE_BUTTON_DOWN:
                    if(e.button.button==SDL_BUTTON_LEFT)cursor(e.button.x,e.button.y,true);
                    break;
                case SDL_EVENT_MOUSE_WHEEL:choice.alter(e.wheel.y>0?-1:1);redraw=true;break;
                case SDL_EVENT_KEY_DOWN:
                    if(e.key.repeat)break;
                    choice.pad=false;redraw=true;
                    switch(e.key.scancode) {
                        case SDL_SCANCODE_ESCAPE:return false;
                        case SDL_SCANCODE_UP:case SDL_SCANCODE_W:choice.select(-1);break;
                        case SDL_SCANCODE_DOWN:case SDL_SCANCODE_S:case SDL_SCANCODE_TAB:choice.select(1);break;
                        case SDL_SCANCODE_LEFT:case SDL_SCANCODE_A:choice.alter(-1);break;
                        case SDL_SCANCODE_RIGHT:case SDL_SCANCODE_D:choice.alter(1);break;
                        case SDL_SCANCODE_SPACE:if(choice.row!=4){choice.alter(1);break;}[[fallthrough]];
                        case SDL_SCANCODE_RETURN:case SDL_SCANCODE_KP_ENTER:begin=true;break;
                        default:break;
                    }
                    break;
                default:break;
            }
        } while(!begin&&SDL_PollEvent(&e));
        const auto pad=controller.read(0,true);
        if(pad.active()) {
            if(pad.guide)return false;
            choice.pad=true;redraw=true;
            if(pad.row)choice.select(pad.row);
            if(pad.adjust)choice.alter(pad.adjust);
            if(pad.accept)begin=true;
        }
    }
    duel=choice.duel;island=choice.island;
    net.practice=!duel;
    net.startAlien=choice.hunter>=2;
    net.roster.rook=(choice.hunter==1 || choice.other()==1);
    net.roster.sail=(choice.hunter==3 || choice.other()==3);
    return true;
}
} // namespace undertow
