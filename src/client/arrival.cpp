#include "arrival.hpp"
#include <Windows.h>
#include <algorithm>
#include <cmath>
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_NO_STDIO
#include <stb_image.h>

namespace undertow {
namespace {
// The splash belongs to the existing window before swapchain creation.
// There is no extra GPU context, launch delay or in-match overlay.
void background(HDC dc,int w,int h) {
    const auto app=GetModuleHandleW(nullptr);
    auto entry=FindResourceW(app,L"TIDE_STATION",RT_RCDATA);
    auto data=entry?LoadResource(app,entry):nullptr;
    auto bytes=data?static_cast<const stbi_uc*>(LockResource(data)):nullptr;
    int x=0,y=0;
    auto image=bytes?stbi_load_from_memory(bytes,int(SizeofResource(app,entry)),&x,&y,nullptr,4):nullptr;
    if(!image) {
        RECT box{0,0,w,h};
        FillRect(dc,&box,static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH)));
        return;
    }
    const float scale=std::max(float(w)/x,float(h)/y);
    const int width=std::clamp(int(std::round(w/scale)),1,x);
    const int height=std::clamp(int(std::round(h/scale)),1,y);
    const int left=(x-width)/2,top=(y-height)/2;
    for(int row=top;row<top+height;++row) {
        const float v=float(row-top)/height;
        const float fog=.926f-.904f*v*v*v;
        for(int col=left;col<left+width;++col) {
            auto* p=image+(row*x+col)*4;
            const float light=fog*std::min(1.f,.481f+.84f*(col-left)/width);
            const auto tone=[&](int c,int shade) {return stbi_uc(shade+(c-shade)*light);};
            const auto r=tone(p[0],4);
            p[0]=tone(p[2],18);p[1]=tone(p[1],14);p[2]=r;
        }
    }
    BITMAPINFO format{};
    auto& hdr=format.bmiHeader;
    hdr.biSize=sizeof hdr;hdr.biWidth=x;hdr.biHeight=-y;hdr.biPlanes=1;hdr.biBitCount=32;
    SetStretchBltMode(dc,HALFTONE);SetBrushOrgEx(dc,0,0,nullptr);
    StretchDIBits(dc,0,0,w,h,left,top,width,height,image,&format,DIB_RGB_COLORS,SRCCOPY);
    stbi_image_free(image);
}

void lettering(HDC dc,int w,int h,bool pad,const char* senses,bool island) {
    constexpr COLORREF paper=RGB(245,244,237),slate=RGB(199,219,214),brass=RGB(225,169,111);
    const float scale=std::min(w/1000.f,h/535.f);
    auto u=[&](float n){return int(std::round(n*scale));};
    const int x=int(w*.06f),y=h-std::max(27,u(71));
    SetBkMode(dc,TRANSPARENT);
    auto text=[&](const wchar_t* s,int left,int center,int size,COLORREF color,int weight,
                  bool key=false,bool right=false) {
        const int em=std::max(11,u(float(size)));
        HFONT font=CreateFontW(-em,0,0,0,weight,FALSE,FALSE,FALSE,DEFAULT_CHARSET,
            OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,ANTIALIASED_QUALITY,DEFAULT_PITCH,L"Segoe UI");
        const auto old=SelectObject(dc,font);
        const int len=lstrlenW(s);
        SIZE box{};GetTextExtentPoint32W(dc,s,len,&box);
        int padX=key?std::max(u(6),(u(24)-int(box.cx))/2):0;
        int end=left+box.cx+padX*2;
        if(right){end=left;left-=box.cx;}
        if(key) {
            int dy=std::max({u(12),em*2/3,10});
            auto pen=CreatePen(PS_SOLID,1,RGB(138,156,157));
            auto p=SelectObject(dc,pen),b=SelectObject(dc,GetStockObject(HOLLOW_BRUSH));
            RoundRect(dc,left,center-dy,end,center+dy,u(6),u(6));
            SelectObject(dc,p);SelectObject(dc,b);DeleteObject(pen);
        }
        SetTextColor(dc,color);
        TextOutW(dc,left+padX,center-int(box.cy/2),s,len);
        SelectObject(dc,old);DeleteObject(font);
        return right?left:end;
    };
    auto accent=CreateSolidBrush(brass);
    RECT line{x,y-u(122)-1,x+u(33),y-u(122)+std::max(1,u(1))};
    FillRect(dc,&line,accent);
    SetTextCharacterExtra(dc,u(3));
    text(L"HUNTERS WAKE",x+u(45),y-u(122),14,slate,FW_SEMIBOLD);
    SetTextCharacterExtra(dc,0);
    text(island?L"Wild Island":L"Tide Station",x-u(3),y-u(67),73,paper,FW_LIGHT);
    wchar_t binding[96]{};
    if(!MultiByteToWideChar(CP_UTF8,0,senses,-1,binding,96))lstrcpyW(binding,L"H");
    int edge=text(pad?L"Start":L"F1",x,y,15,paper,FW_SEMIBOLD,true);
    edge=text(L"Field guide",edge+u(9),y,18,paper,FW_MEDIUM);
    edge=text(pad?L"Back":binding,edge+u(23),y,15,paper,FW_SEMIBOLD,true);
    edge=text(L"Toggle senses",edge+u(9),y,18,paper,FW_MEDIUM);
    if(w-x-edge>std::max(85,u(90))) {
        int end=text(L"Loading",w-x,y,16,slate,FW_MEDIUM,false,true)-u(11);
        int r=std::max(2,u(3));
        auto b=SelectObject(dc,accent),p=SelectObject(dc,GetStockObject(NULL_PEN));
        Ellipse(dc,end-r,y-r,end+r+1,y+r+1);
        SelectObject(dc,b);SelectObject(dc,p);
    }
    DeleteObject(accent);
}
}

void showArrival(SDL_Window* window,bool pad,const char* senses,bool island) {
    auto handle=static_cast<HWND>(SDL_GetPointerProperty(SDL_GetWindowProperties(window),
                                                     SDL_PROP_WINDOW_WIN32_HWND_POINTER,nullptr));
    RECT area{};
    if(!handle||!GetClientRect(handle,&area)||area.right<1||area.bottom<1)return;
    auto target=GetDC(handle);
    if(!target)return;
    const int w=area.right,h=area.bottom;
    auto dc=CreateCompatibleDC(target);
    auto image=CreateCompatibleBitmap(target,w,h);
    if(dc&&image) {
        auto old=SelectObject(dc,image);
        background(dc,w,h);
        lettering(dc,w,h,pad,senses,island);
        BitBlt(target,0,0,w,h,dc,0,0,SRCCOPY);
        SelectObject(dc,old);
    }
    if(image)DeleteObject(image);
    if(dc)DeleteDC(dc);
    ReleaseDC(handle,target);
}
} // namespace undertow
