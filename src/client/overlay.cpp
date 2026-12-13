#include "overlay.hpp"
#include <Windows.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <stdexcept>
#include <numbers>

namespace undertow {
using glm::vec2;
using glm::vec4;

Overlay::Overlay():atlas(side*side,0) {
    // Rasterize a local system face once. No text work on the GPU until requested.
    BITMAPINFO info{};
    auto& h=info.bmiHeader;
    h.biSize=sizeof h;h.biWidth=side;h.biHeight=-side;
    h.biPlanes=1;h.biBitCount=32;h.biCompression=BI_RGB;
    HDC dc=CreateCompatibleDC(nullptr);
    void* bits{};
    HBITMAP dib=CreateDIBSection(dc,&info,DIB_RGB_COLORS,&bits,nullptr,0);
    HFONT font=CreateFontW(-44,0,0,0,FW_SEMIBOLD,FALSE,FALSE,FALSE,DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,ANTIALIASED_QUALITY,DEFAULT_PITCH,L"Segoe UI");
    if(!dc || !dib || !font) {
        if(font) DeleteObject(font);
        if(dib) DeleteObject(dib);
        if(dc) DeleteDC(dc);
        throw std::runtime_error("Windows font atlas unavailable");
    }
    auto prevBitmap=SelectObject(dc,dib),prevFont=SelectObject(dc,font);
    PatBlt(dc,0,0,side,side,BLACKNESS);SetBkMode(dc,TRANSPARENT);SetTextColor(dc,RGB(255,255,255));
    for(int c=32;c<127;c++) {
        const int x=8+((c-32)%14)*70,y=8+((c-32)/14)*68;
        const auto letter=static_cast<wchar_t>(c);
        SIZE size{};
        GetTextExtentPoint32W(dc,&letter,1,&size);
        TextOutW(dc,x,y,&letter,1);
        glyphs[c]={vec2(x-2,y-2)/float(side),vec2(x+size.cx+2,y+size.cy+2)/float(side),float(size.cx)};
    }
    GdiFlush();
    for(std::size_t i=0;i<atlas.size();i++) atlas[i]=static_cast<std::uint8_t*>(bits)[4*i+1];
    for(int y=0;y<4;y++)for(int x=0;x<4;x++) atlas[x+y*side]=255;
    SelectObject(dc,prevFont);SelectObject(dc,prevBitmap);
    DeleteObject(font);DeleteObject(dib);DeleteDC(dc);
    verts.reserve(4096);
}

void Overlay::quad(vec2 a,vec2 b,vec4 col,vec2 uv0,vec2 uv1){
    const UiVertex tl{a,uv0,col},tr{{b.x,a.y},{uv1.x,uv0.y},col},br{b,uv1,col},bl{{a.x,b.y},{uv0.x,uv1.y},col};
    verts.insert(verts.end(),{tl,tr,br,tl,br,bl});
}
void Overlay::line(vec2 p,vec2 q,vec4 c,float w){
    auto d=q-p;if(glm::dot(d,d)<.0001f)return;
    auto k=glm::normalize(vec2(-d.y,d.x))*w*.5f;
    UiVertex a{p+k,{},c},b{q+k,{},c},cc{q-k,{},c},e{p-k,{},c};
    verts.insert(verts.end(),{a,b,cc,a,cc,e});
}
void Overlay::arc(vec2 c,float r,float from,float to,vec4 col,float weight){
    int count=std::max(2,int(std::abs(to-from)*r*.46f));
    auto pos=[&](float t){return c+r*vec2(std::cos(t),std::sin(t));};
    auto last=pos(from);
    for(int i=1;i<=count;++i){
        auto next=pos(std::lerp(from,to,float(i)/count));line(last,next,col,weight);last=next;
    }
}
void Overlay::text(std::string_view str,vec2 p,float size,vec4 color,float align,float tracking) {
    const float scale=size/44.f;
    float width=0;
    for(unsigned char c:str) width+=glyphs[c<127?c:'?'].advance*scale+tracking;
    p.x=std::round(p.x-(width-tracking)*align);p.y=std::round(p.y-.65f*size);
    for(unsigned char ch:str) {
        const auto& g=glyphs[ch<127?ch:'?'];
        const auto a=p-vec2(2*scale),b=a+(g.b-g.a)*(float(side)*scale);
        if(ch!=' ') {
            const vec2 drop(0,1.3f);
            quad(a+drop,b+drop,{.01f,.04f,.045f,color.a*.86f},g.a,g.b);
            quad(a,b,color,g.a,g.b);
        }
        p.x+=g.advance*scale+tracking;
    }
}
const std::vector<UiVertex>& Overlay::draw(const View& v,int width,int height) {
    verts.clear();
    // During play, H off means absolutely no screen-space artwork, even for pickups.
    const auto& m=v.match;
    const bool result=m.phase==Phase::Result;
    const bool waiting=!v.connected||m.phase==Phase::Waiting;
    if(!v.hud && !v.help && !v.debug && !waiting && !result) return verts;
    const auto& me=m.players[v.seat];
    const bool synth=me.role==Role::Cyborg;
    const float s=std::clamp(std::min(width/1280.f,height/720.f),.78f,2.5f);
    constexpr vec4 white{.97f,.985f,.95f,1}, aqua{.63f,.965f,.96f,.98f}, amber{1,.762f,.45f,.98f};
    const auto color=synth?aqua:amber;
    const vec2 middle(width*.5f,height*.5f);
    auto msg=[&](std::string_view str,float y,float size,vec4 col, float track=0.f){
        text(str,{middle.x,y},s*size,col,.5f,track*s);
    };
    constexpr float pi=std::numbers::pi_v<float>;
    char buf[128];
    if(v.help) {
        quad({0,0},{width,height},{.01,.045,.057,.82});
        float top=middle.y-167*s;
        msg("H U N T E R S   W A K E",top,16,color,2);
        msg("Tide Station",top+39*s,34,white);
        const std::array<std::pair<const char*,const char*>,7> lines{{
            {"W A S D","Move   /   Shift to run   /   Ctrl to crouch"},
            {"SPACE","Jump"},{"E   /   Q","Gather a cell   /   Place shelter"},
            {"CYBORG","Hold left mouse on your rival to tag"},
            {"ALIEN","Get close enough to touch your rival"},
            {"H   /   F3","Toggle senses   /   Frame statistics"},
            {"ESC","Release the mouse   /   Press again to exit"}}};
        float y=top+96*s;
        for(auto [key,action]:lines) {
            text(key,{middle.x-105*s,y},13*s,color,1,.7f*s);
            text(action,{middle.x-85*s,y},16*s,white,0);y+=29*s;
        }
        msg("F1    Return to play",y+19*s,14,color);
    } else if (waiting||result) {
        quad({0,0},{width,height},{.009,.036,.047,result?.46f:.25f});
        msg(result?"T I D E   S T A T I O N":"H U N T E R S   W A K E",middle.y-55*s,13,color,1.8f);
        if(result) {
            msg(m.winner<0?"Time expired":m.winner==v.seat?"You won the hunt":"Your rival won",middle.y-10*s,36,white);
            std::snprintf(buf,sizeof buf,"Round %u     /     %u   -   %u",m.round,unsigned(m.score[v.seat]),unsigned(m.score[1-v.seat]));
            msg(buf,middle.y+33*s,16,white);
            msg(me.ready?"Waiting for your rival":"ENTER    Swap roles and play again",middle.y+77*s,16,color);
        } else {
            msg(v.status.empty()?"Connecting":v.status,middle.y-5*s,v.failed?19.f:24.f,white);
            msg(v.failed?"ESC    Close":"Tide Station",middle.y+41*s,15,color);
        }
    } else if(v.hud) {
        auto total=(m.remaining+tickRate-1)/tickRate;
        const bool prep=m.phase==Phase::Prepare;
        std::snprintf(buf,sizeof buf,"%s    %02u:%02u",prep?"PREPARE":"HUNT",total/60,total%60);
        msg(buf,37*s,14,color,1.85f);
        if(synth){
            quad(middle-vec2(1.45f*s),middle+vec2(1.45f*s),white);
            if(me.focus>0) arc(middle,17*s,-pi/2,me.focus*2*pi-pi/2,aqua,2*s);
            for(int i:{-1,1}) line({middle.x+i*79*s,37*s},{middle.x+i*92*s,37*s},aqua,s);
        } else {
            const float breath=s*(50+2*std::sin(v.seconds*2.2f));
            for(float a:{0.f,pi}) arc(middle,breath,a-.32f,a+.32f,{1,.67,.30,.58},1.2f*s);
            for(int i=-2;i<=2;i++) {
                const vec2 p{middle.x+i*10*s,(18+i*i*1.3f)*s};
                arc(p,1.5f*s,0,2*pi,amber,1.5f*s);
            }
        }
        const char* hint=nullptr;
        if(me.carrying) hint=v.placeable?"Q    Place shelter":"Find open ground";
        else if(v.nearby&&!me.deployed) hint="E    Gather cell";
        else if(me.splashing) hint="Splashing";
        if(hint) msg(hint,float(height)-61*s,16,white);
    }
    if(v.debug) {
        std::snprintf(buf,sizeof buf,"%3.0f fps    %.2f ms    tick %u    %.2f m",v.avgHz,v.frameMs,m.tick,v.correction);
        text(buf,{20*s,22*s},14*s,white,0);
    }
    return verts;
}
} // namespace undertow
