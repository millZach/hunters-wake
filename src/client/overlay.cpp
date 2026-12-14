#include "overlay.hpp"
#ifdef _WIN32
#include <Windows.h>
#else
#include <fstream>
#define STB_TRUETYPE_IMPLEMENTATION
#include <stb_truetype.h>
#endif
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <stdexcept>
#include <numbers>

namespace undertow {
using glm::vec2;
using glm::vec4;

// Below the seven glyph rows in the same atlas. A single quad shades the
// clock without drawing a hard panel over the sky. See prototype/senses-clock.
static constexpr int shadeY=512,shadeW=256,shadeH=64;

Overlay::Overlay():atlas(side*side,0) {
    // Rasterize a local system face once. No text work on the GPU until requested.
#ifdef _WIN32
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
    SelectObject(dc,prevFont);SelectObject(dc,prevBitmap);
    DeleteObject(font);DeleteObject(dib);DeleteDC(dc);
#else
    // Offscreen Linux builds have no window system. Rasterize only a
    // system-installed TTF, with the same atlas layout as the desktop.
    for(const auto file:{"/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
                         "/usr/share/fonts/truetype/liberation2/LiberationSans-Regular.ttf",
                         "/usr/share/fonts/dejavu-sans-fonts/DejaVuSans.ttf"}) {
        std::ifstream in(file,std::ios::binary|std::ios::ate);
        if(!in||in.tellg()<=0||in.tellg()>8388608)continue;
        std::vector<unsigned char> data(static_cast<std::size_t>(in.tellg()));
        in.seekg(0);
        if(!in.read(reinterpret_cast<char*>(data.data()),data.size()))continue;
        stbtt_fontinfo face{};
        if(!stbtt_InitFont(&face,data.data(),0))continue;
        int ascent{},descent{},gap{};
        stbtt_GetFontVMetrics(&face,&ascent,&descent,&gap);
        const float scale=stbtt_ScaleForPixelHeight(&face,48);
        for(int c=32;c<127;c++) {
            const int x=8+((c-32)%14)*70,y=8+((c-32)/14)*68;
            int a{},left{},top{},right{},bottom{};
            stbtt_GetCodepointHMetrics(&face,c,&a,nullptr);
            stbtt_GetCodepointBitmapBox(&face,c,scale,scale,&left,&top,&right,&bottom);
            const int origin=y+int(std::round(ascent*scale));
            if(left<-8||right>61||top+origin<y-8||bottom+origin>y+59)
                throw std::runtime_error("System font exceeds text atlas");
            stbtt_MakeCodepointBitmap(&face,&atlas[(origin+top)*side+x+left],
                                      right-left,bottom-top,side,scale,scale,c);
            const float advance=std::round(a*scale);
            glyphs[c]={vec2(x-2,y-2)/float(side),vec2(x+advance+2,y+50)/float(side),advance};
        }
        break;
    }
#endif
    for(int y=0;y<4;y++)for(int x=0;x<4;x++)atlas[x+y*side]=255;
    for(int y=0;y<shadeH;y++)for(int x=0;x<shadeW;x++){
        const float dx=(2*x+1.f)/shadeW-1.f,dy=(2*y+1.f)/shadeH-1.f;
        const float fade=1.f-glm::smoothstep(0.f,1.f,dx*dx+dy*dy);
        atlas[x+(shadeY+y)*side]=static_cast<std::uint8_t>(255*fade+.5f);
    }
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
    if(!glyphs['A'].advance)throw std::runtime_error("Text capture requires a system font. Install fonts-dejavu-core.");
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
const std::vector<UiVertex>& Overlay::draw(const View& v,int width,int height,bool contested) {
    verts.clear();
    // Captions are a separate opt-in. The default view has no interface.
    const auto& m=v.match;
    const bool result=m.phase==Phase::Result;
    const bool waiting=!v.connected||m.phase==Phase::Waiting;
    const bool caption=v.captions && v.cue.sound && m.tick<v.cue.until && !v.help && !result && !waiting;
    if(!v.hud && !v.help && !v.debug && !waiting && !result && !caption)return verts;
    const auto& me=m.players[v.seat];
    const bool synth=me.role==Role::Cyborg;
    const float base=std::clamp(std::min(width/1280.f,height/720.f),.74f,2.5f);
    const float s=std::min({width/410.f,height/272.f,base*((waiting||result)?1.f:v.hudScale)});
    constexpr vec4 white{.97f,.985f,.95f,1}, aqua{.63f,.965f,.96f,.98f}, amber{1,.762f,.45f,.98f};
    const auto color=synth?aqua:amber;
    const vec2 middle(width*.5f,height*.5f);
    auto msg=[&](std::string_view str,float y,float size,vec4 col, float track=0.f){
        if(v.hud && !v.help && !result && !waiting && v.contrast) {
            float half=std::min(float(width)*.5f, (size*.31f+track*.5f)*str.size()*s+13*s);
            quad({middle.x-half,y-size*.92f*s},{middle.x+half,y+size*.9f*s},{.006,.023,.027,.82f});
        }
        text(str,{middle.x,y},s*size,col,.5f,track*s);
    };
    constexpr float pi=std::numbers::pi_v<float>;
    char buf[128];
    if(v.help) {
        const float u=std::min({width/620.f,height/555.f,std::clamp(std::min(width/1110.f,height/685.f),.86f,2.7f)});
        const float left=std::min(width*.066f,86*u),top=middle.y-222*u;
        const float panel=std::min(float(width),left+493*u);
        const vec4 tint{.008,.042,.057,v.contrast?.97f:.88f};
        quad({0,0},{panel,height},tint);
        for(int i=0;i<4 && panel<width;++i) {
            const float dx=(width-panel)/4,fade=1.f-float(i)/4;
            quad({panel+dx*i,0},{panel+dx*(i+1),height},{tint.x,tint.y,tint.z,tint.a*fade*fade});
            const auto begin=verts.size()-6;
            for(int j : {1,2,4})verts[begin+j].color.a=tint.a*(fade-.25f)*(fade-.25f);
        }
        auto row=[&](std::string_view label,float x,float y,float size,vec4 tone,float space=0.f) {
            text(label,{left+x*u,top+y*u},size*u,tone,0,space*u);
        };
        const char* clock=v.failed?"OFFLINE":waiting?"WAITING":v.paused?"PRACTICE PAUSED":
                          v.practice?"PRACTICE":result?"ROUND OVER":"DUEL LIVE";
        std::snprintf(buf,sizeof buf,"TIDE STATION    /    %s    /    %02u",clock,m.round);
        row(buf,0,0,14,color,1.9f);
        row(v.options?"Options":synth?"Kestrel":"Mantle",0,53,42,white);
        if(!v.options) {
            if(synth) {
                row(v.pad?"Hold RT to track your rival.":"Hold left mouse to track your rival.",0,102,19,white);
                row("Stay on target for 1.15 seconds. Cover breaks the track.",0,130,16,white);
            } else {
                row(v.pad?"RT to strike. LT to pulse.":"Left click to strike. Right click to pulse.",0,102,19,white);
                row("Face your rival up close. Pulse breaks tracking and delays a strike.",0,130,16,white);
            }
            line({left,top+158*u},{left+52*u,top+158*u},color,2*u);
            const auto movement=v.pad?"Left stick":v.keys[0]+" "+v.keys[2]+" "+v.keys[1]+" "+v.keys[3];
            const auto run=v.pad?"LB to run, B to crouch":v.keys[4]+" to run, "+v.keys[5]+" to crouch";
            const std::array<std::pair<std::string,std::string>,5> rows{{
                {movement,run},{v.pad?"A":v.keys[6],"Jump or vault low cargo"},
                {v.pad?"X":v.keys[7],"Take cell or fit seals at shelter"},
                {v.pad?"Y":v.keys[8],"Build shelter or set footstep lure"},
                {v.pad?"Back":v.keys[9],"Toggle senses"}}};
            float y=189;
            for(auto& [a,b]:rows) {
                row(a,0,y,16,color,.4f);
                row(b,117,y,b.size()>37?15.f:17.f,white);y+=31;
            }
            row(synth?"Sprint sideways to dodge. Shelter recalls you once.":
                      "Water slows you less. Shelter recalls you once.",0,353,16,white);
            if(hasLure(me) || me.spare==Spare::Seals)
                row("Seals use the spare cell for 8 s of quiet wading.",0,379,16,white);
            else if(m.phase==Phase::Prepare)
                row(v.pad?"Both built? D-pad up to start early.":"Both built? Enter to start early.",0,379,16,white);
            else row("At timeout the longer hold wins. Tags break ties.",0,379,16,white);
            row("After 45 s, earn 7 s alone on the upper beacon to win.",0,405,16,white);
        } else {
            static const char* names[]{"Look speed","Vertical field of view","Sound","Senses size","High contrast",
                                       "Invert vertical look","Keyboard","Sound captions","Restore defaults"};
            static const char* binds[]{"Forward","Back","Left","Right","Run","Crouch","Jump","Gather","Build","Senses"};
            for(int i=0;i<9;++i) {
                const bool selected=i==v.option;
                const float y=106+31.75f*i;
                if(selected)line({left-11*u,top+(y-10)*u},{left-11*u,top+(y+11)*u},color,2*u);
                row(names[i],0,y,18,selected?color:white);
                switch(i) {
                    case 0:std::snprintf(buf,sizeof buf,"%.1fx",v.sensitivity);break;
                    case 1:std::snprintf(buf,sizeof buf,"%.0f degrees",v.fov);break;
                    case 2:std::snprintf(buf,sizeof buf,"%.0f%%",100*v.volume);break;
                    case 3:std::snprintf(buf,sizeof buf,"%.0f%%",100*v.hudScale);break;
                    case 4:std::snprintf(buf,sizeof buf,"%s",v.contrast?"On":"Off");break;
                    case 5:std::snprintf(buf,sizeof buf,"%s",v.invert?"On":"Off");break;
                    case 6:std::snprintf(buf,sizeof buf,"%s   /   %s",binds[v.rebind],
                                         v.binding?"Press a key":v.keys[v.rebind].c_str());break;
                    case 7:std::snprintf(buf,sizeof buf,"%s",v.captions?"On":"Off");break;
                    default:std::snprintf(buf,sizeof buf,"%s",v.pad?"A":"Enter");break;
                }
                row(buf,236,y,17,selected?color:white);
            }
            const char* note=v.settingsFailed?"Could not save. Changes apply for this session.":
                v.binding?"Press a new key or Esc to cancel.":
                v.option==6?"Left and right select an action. Enter to bind.":
                v.option==7?"Show nearby sounds even with senses off.":
                v.pad?"D-pad to select and adjust":"Up and down to select. Left and right to adjust.";
            row(note,0,394,15,white);
        }
        const char* back=v.pad?(v.paused?"START    Resume":"START    Return"):
                               (v.paused?"F1    Resume":"F1    Return");
        row(back,0,448,15,color);
        row(v.pad?(v.options?"Y    Guide":"Y    Options"):(v.options?"TAB    Guide":"TAB    Options"),150,448,15,color);
    } else if(result) {
        // Keep the contact and reaction visible first. Ready input is
        // accepted immediately, including during the transition.
        const float alpha=me.ready?1.f:glm::smoothstep(.71f,.99f,v.finishAge);
        if(alpha<=0)return verts;
        const float u=std::min({width/522.f,height/323.f,base*std::min(1.25f,v.hudScale)});
        const float left=std::min(80*u,width*.062f);
        const float y=height-std::min(height*.125f,86*u)+8*u*(1-alpha);
        auto ink=[&](vec4 tone){tone.a*=alpha;return tone;};
        const auto begin=verts.size();
        quad({0,y-344*u},{width,height},ink({.005f,.034f,.041f,v.contrast?.988f:.925f}));
        for(int k:{0,1,3})verts[begin+k].color.a=0;
        if(v.contrast)quad({0,y-201*u},{width,height},ink({.003f,.014f,.019f,.69f}));
        line({left,y-163*u},{left+34*u,y-163*u},ink(color),2*u);
        std::snprintf(buf,sizeof buf,"ROUND %02u    /    %s",m.round,synth?"KESTREL":"MANTLE");
        text(buf,{left+47*u,y-163*u},14*u,ink(color),0,1.93f*u);
        const bool win=m.winner==v.seat;
        const auto headline=m.winner<0?"Time expired":win?"You won the hunt":"Your rival won";
        text(headline,{left,y-114*u},45*u,ink(white),0);
        const char* cause=m.outcome==Outcome::Beacon?"Beacon control":m.outcome==Outcome::Recall?"Tag lead":
                          m.winner<0?"Level at the bell":m.players[m.winner].role==Role::Alien?"Contact":"Focus";
        const auto us=m.score[v.seat],them=m.score[1-v.seat];
        const char* state=us==them?"Tied":us>them?"You lead":"You trail";
        char elapsed[24];
        const auto seconds=m.huntElapsed/tickRate;
        if(seconds<60)
            std::snprintf(elapsed,sizeof elapsed,"%.2f s",double(m.huntElapsed)/tickRate);
        else
            std::snprintf(elapsed,sizeof elapsed,"%um %02us",seconds/60,seconds%60);
        std::snprintf(buf,sizeof buf,"%s     /     %s     /     %s %u - %u",cause,elapsed,state,
                      unsigned(us),unsigned(them));
        text(buf,{left,y-62*u},19*u,ink(white),0);
        if(me.ready)text("Waiting for your rival",{left,y},18*u,ink(color),0);
        else {
            const float w=(v.pad?36.f:77.f)*u;
            const auto tint=ink(color);
            line({left,y-16*u},{left+w,y-16*u},tint,1.15f*u);
            line({left,y+16*u},{left+w,y+16*u},tint,1.15f*u);
            for(float x:{left,left+w})line({x,y-16*u},{x,y+16*u},tint,1.15f*u);
            text(v.pad?"A":"ENTER",{left+w*.5f,y},15*u,tint,.5f,.57f*u);
            text("Swap roles and play again",{left+w+16*u,y},18*u,tint,0);
        }
    } else if(waiting) {
        quad({0,0},{width,height},{.009,.036,.047,.25f});
        msg("H U N T E R S   W A K E",middle.y-55*s,13,color,1.8f);
        msg(v.status.empty()?"Connecting":v.status,middle.y-5*s,v.failed?19.f:24.f,white);
        msg(v.failed?"ESC    Close":"Tide Station",middle.y+41*s,15,color);
    } else if(v.hud) {
        auto total=(m.remaining+tickRate-1)/tickRate;
        const bool prep=m.phase==Phase::Prepare;
        std::snprintf(buf,sizeof buf,"%s    %02u:%02u",prep?"PREPARE":beaconActive(m)?"BEACON":"HUNT",total/60,total%60);
        if(!v.contrast) {
            const vec2 center(middle.x,37*s),span=vec2(169,36)*s;
            quad(center-span,center+span,{.008f,.032f,.04f,.46f},
                 vec2(0,shadeY)/float(side),vec2(shadeW,shadeY+shadeH)/float(side));
        }
        msg(buf,37*s,18,color,1.2f);
        if(synth){
            quad(middle-vec2(1.45f*s),middle+vec2(1.45f*s),white);
            if(me.focus>0) arc(middle,17*s,-pi/2,me.focus*2*pi-pi/2,aqua,2*s);
            for(int i:{-1,1}) line({middle.x+i*86*s,37*s},{middle.x+i*99*s,37*s},aqua,s);
        } else {
            const float breath=s*(50+2*std::sin(v.seconds*2.2f));
            const float tracked=m.players[1-v.seat].focus;
            for(float a:{0.f,pi}) {
                arc(middle,breath,a-.36f,a+.36f,{.064,.042,.018,.79},4.f*s);
                arc(middle,breath,a-.36f,a+.36f,amber,(v.contrast?3.1f:2.f)*s);
                if(tracked>.0f) arc(middle,breath-6*s,a-.7f*tracked,a+.7f*tracked,white,2.4f*s);
            }
            for(int i=-2;i<=2;i++) {
                const vec2 p{middle.x+i*10*s,(18+i*i*1.3f)*s};
                arc(p,1.5f*s,0,2*pi,amber,1.5f*s);
            }
        }
        const char* hint=nullptr;
        const auto& rival=m.players[1-v.seat];
        if(me.escape||rival.escape)hint=me.escape?"Recalled   /   Break away":"Rival recalled";
        else if(!synth && rival.focus>0) {
            if(!caption || v.cue.hint!=View::Cue::Hint::Tracking)hint="Tracked";
        } else if(!synth && recovering(me)) {
            if(!veiled(me))hint="Recovering";
            else if(!caption || v.cue.hint!=View::Cue::Hint::Pulse)hint="Pulsing";
        }
        else if(beaconActive(m)) {
            // Do not display a completed hold while the last tick is still
            // contestable, even with the larger accessible text size.
            auto tenths=[](int ticks){return (10*ticks/tickRate)*.1;};
            std::snprintf(buf,sizeof buf,"%s    You %.1f    Rival %.1f",
                          contested?"Contested":"First to 7 s",tenths(m.control[v.seat]),tenths(m.control[1-v.seat]));
            hint=buf;
        } else if(me.vault)hint=nullptr;
        else if(v.canFit) {
            const auto fit=v.pad?"X":v.keys[7].c_str();
            if(prep)std::snprintf(buf,sizeof buf,"%s    Fit tide seals or save cell for lure",fit);
            else std::snprintf(buf,sizeof buf,"%s    Fit tide seals       %s    Set lure",fit,v.pad?"Y":v.keys[8].c_str());
            hint=buf;
        } else if(hasLure(me) && !prep) {
            std::snprintf(buf,sizeof buf,"%s    Set footstep lure",v.pad?"Y":v.keys[8].c_str());
            hint=me.grounded?buf:nullptr;
        } else if(me.carrying && !hasLure(me)) {
            std::snprintf(buf,sizeof buf,"%s    Place shelter",v.pad?"Y":v.keys[8].c_str());
            hint=v.placeable?buf:"Find open ground";
        } else if(v.nearby) {
            std::snprintf(buf,sizeof buf,"%s    %s",v.pad?"X":v.keys[7].c_str(),
                          me.deployed||me.recalled?"Take spare cell":"Gather cell");hint=buf;
        } else if(hasLure(me) && prep && !me.ready)hint="Face your shelter to fit seals or keep the lure";
        else if(me.seals && !prep) {
            std::snprintf(buf,sizeof buf,"Quiet wading    %.1f s",((me.seals+5)/6)*.1);
            hint=buf;
        } else if(prep && me.deployed && rival.deployed) {
            hint=me.ready?"Ready    /    Waiting for rival":v.pad?"D-pad up    Ready to hunt":"Enter    Ready to hunt";
        } else if(prep && !me.deployed)hint="Find a glowing cell";
        else if(!synth && me.pulse) {
            std::snprintf(buf,sizeof buf,"Pulse    %.1f s",me.pulse*dt);hint=buf;
        } else if(synth && me.burst) {
            std::snprintf(buf,sizeof buf,"Dodge    %.1f s",me.burst*dt);hint=buf;
        } else if(me.lure)hint="Lure active";
        else if(me.splashing)hint="Splashing";
        if(hint)msg(hint,float(height)-61*s,18,white);
    }
    if(caption) {
        const float size=19.f*s;
        const float y=height-(v.hud?105.f:54.f)*s;
        const auto& cue=v.cue;
        std::snprintf(buf,sizeof buf,"%s%s%s",cue.sound,cue.direction?"    /    ":"",cue.direction?cue.direction:"");
        float half=13.f*s;
        for(const unsigned char ch:std::string_view(buf))half+=glyphs[ch].advance*size/88.f;
        const float alpha=glm::smoothstep(0.f,8.f,float(cue.until-m.tick));
        quad({middle.x-half,y-16.f*s},{middle.x+half,y+16.f*s},
             {.005f,.016f,.021f,(v.contrast?.978f:.76f)*alpha});
        text(buf,{middle.x,y},size,{white.r,white.g,white.b,alpha},.5f);
    }
    if(v.debug) {
        std::snprintf(buf,sizeof buf,"%3.0f fps    %.2f ms    tick %u    %.2f m",v.avgHz,v.frameMs,m.tick,v.correction);
        text(buf,{20*s,22*s},14*s,white,0);
    }
    return verts;
}
} // namespace undertow
