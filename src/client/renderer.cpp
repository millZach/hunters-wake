#include "device.hpp"
#include "undertow/field.hpp"
#include "motion.hpp"
#include "tracks.hpp"
#include "gear.hpp"
#include "telemetry.hpp"
#include <glm/gtc/matrix_transform.hpp>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <iostream>
#include <fstream>
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include <stb_image_write.h>

namespace undertow {
namespace {
using glm::vec3;
using glm::vec4;
using glm::mat4;
constexpr auto colorTarget=VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
constexpr auto depthTarget=VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL;
constexpr auto sampleTarget=VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
constexpr auto colorAspect=VK_IMAGE_ASPECT_COLOR_BIT;
constexpr auto depthAspect=VK_IMAGE_ASPECT_DEPTH_BIT;
constexpr auto discard=VK_IMAGE_LAYOUT_UNDEFINED;
mat4 moveTo(vec3 p) {return glm::translate(mat4(1),p);}
// Positive grip is a fraction of a loose fist. Anchor precise interactions
// to the neutral authored digits before the fingers arrive on a surface.
float fingerFlex(const PoseFrame& v,int i) {
    const auto& p=v.match.players[i];
    const bool alien=p.role==Role::Alien;
    if(alien) {
        if(const float grip=gear::grasp(v,i);grip<0.f)return grip;
    }
    const float speed=std::hypot(p.velocity.x,p.velocity.z);
    const float run=glm::smoothstep(1.38f,6.42f,speed);
    const float relax=.203f+.042f*std::sin(v.seconds*(alien?1.84f:2.17f));
    const float check=motion::sample(motion::reform,escapeWindow*dt-v.hands[i].protectedFor).a;
    const float intent=std::max({.73f*check,(alien?.61f:1.f)*v.tracing,alien?0.f:(i==v.seat?v.localAim:v.remoteAim),
        glm::smoothstep(.04f,.69f,v.contactReach),
        p.vault?1.f:0.f,glm::smoothstep(0.f,.31f,
            std::max({v.hands[i].collect,v.hands[i].place,v.hands[i].drop}))});
    return std::lerp(relax,.95f,run)*(1.f-intent);
}
FrameData uniforms(const View& view,VkExtent2D wh,glm::vec2 jitter) {
    FrameData f{};
    const auto& m=view.match;
    const auto& self=m.players[view.seat];
    const auto& other=m.players[1-view.seat];
    const float x=std::sin(view.yaw),z=-std::cos(view.yaw),c=std::cos(view.pitch);
    const vec3 direction{x*c,std::sin(view.pitch),z*c},up{0,1,0};
    const bool aerial=m.wild&&view.eye.y>92.f;
    const float nearZ=aerial?.64f:.045f,farZ=aerial?2050.f:m.wild?1090.f:392.f;
    auto proj=glm::perspectiveRH_ZO(glm::radians(view.lensAngle()),float(wh.width)/float(wh.height),nearZ,farZ);
    proj[1][1]*=-1;
    proj[2][0]-=2*jitter.x/float(wh.width);
    proj[2][1]-=2*jitter.y/float(wh.height);
    f.viewProj=proj*glm::lookAtRH(view.eye,view.eye+direction,up);
    f.invViewProj=glm::inverse(f.viewProj);
    const auto plane=std::max(.006f,m.water);
    f.mirrorProj=f.viewProj*glm::scale(moveTo({0,plane*2,0}),vec3(1,-1,1));
    const vec3 light=glm::normalize(m.wild?vec3(-.81f,.549f,.33f):vec3(-.66f,.86f,.47f));
    const vec3 center=m.wild?glm::round(view.eye/8.f)*8.f:vec3(2,0,-2);
    auto sun=glm::orthoRH_ZO(-32.f,32.f,-32.f,32.f,1.f,147.f);
    sun[1][1]*=-1;
    f.sunProj=sun*glm::lookAtRH(center+light*86.f,center,up);
    // Snap the centre of the near cascade in light space. Its 6.84 mm
    // texels stay stationary on surfaces while the hunter moves or looks.
    constexpr float half=7.f,step=half*2.f/2048.f;
    const auto lightView=glm::lookAtRH(center+light*86.f,center,up);
    const auto offset=glm::round(glm::vec2(lightView*vec4(view.eye,1))/step)*step;
    auto close=glm::orthoRH_ZO(offset.x-half,offset.x+half,offset.y-half,offset.y+half,1.f,147.f);
    close[1][1]*=-1;close[3][1]*=-1;
    f.closeSun=close*lightView;
    f.eyeTime=vec4(view.eye,view.seconds);
    if(view.focusDistance>0.f) {
        // Thin lens with a 24 mm sensor height. Each portrait chooses
        // its own aperture, giving a pixel radius per relative defocus.
        const float focal=.012f/std::tan(.5f*glm::radians(view.lensAngle()));
        const float radius=wh.height*focal*focal/(.048f*view.fNumber*(view.focusDistance-focal));
        f.lens={view.focusDistance,radius,0,0};
    } else f.lens=vec4(0);
    f.lens.z=std::abs(proj[1][1])*wh.height*.5f;
    f.lens.w=nearZ;
    f.field=vec4(float(m.roster.rook),float(m.roster.sail),concealment(other),float(m.wild));
    f.hunterState={concealment(self),self.pack.hit/23.f,self.pack.wound/84.f,view.magnification};
    f.screen=vec4(float(wh.width),float(wh.height),m.water,plane);
    f.sun=vec4(light,m.wild?.18f+1.31f*rainfall(m):1.f);
    // Positive while the veil is up, negative while the gills recover.
    // Relative time anchors both ends of the pulse to the simulation.
    auto veil=[](const Hunter& hunter){
        const auto age=veilCycle-hunter.pulse;
        if(veiled(hunter))return float(veilDuration-age)/veilDuration;
        return recovering(hunter)?-float(veilDuration+veilRecovery-age)/veilRecovery:0.f;
    };
    f.state=vec4(view.hunt,self.role==Role::Alien?1.f:0.f,view.feedback,veil(other));
    f.flow=vec4(other.velocity.x,other.velocity.z,other.feet.y,other.grounded?1.f:0.f);
    f.localFlow=vec4(self.velocity.x,self.velocity.z,self.feet.y,self.grounded?1.f:0.f);
    f.localPosition=vec4(xyz(self.feet),view.body?1.f:0.f);
    f.interaction=vec4(view.focusLight,veil(self),
                       float(self.escape)/escapeWindow,float(other.escape)/escapeWindow);
    f.grip.x=fingerFlex(view,1-view.seat);
    f.grip.y=fingerFlex(view,view.seat);
    f.echoA=vec4(view.recall[0].origin,view.recall[0].age);
    f.echoB=vec4(view.recall[1].origin,view.recall[1].age);
    if(const auto& trace=view.recall[1-view.seat].posture) {
        const auto& v=trace->match.players[1-view.seat].velocity;
        f.grip.z=fingerFlex(*trace,1-view.seat);
        f.grip.w=gear::transfer(*trace,1-view.seat);
        f.departure=vec4(v.x,v.z,trace->seconds,0);
    } else f.departure=vec4(0);
    f.contact=vec4(xyz(other.feet),other.active && view.showRemote?1.f-f.field.z:0.f);
    f.coverA=vec4(xyz(self.shelter),self.deployed?1.f:0.f);
    f.coverB=vec4(xyz(other.shelter),other.deployed?1.f:0.f);
    return f;
}
// Resolve gaze in the animated head's local space. Nothing here changes
// targeting, visibility, input or either player's view direction.
vec4 hunterExpression(const View& v,const World& world,const FrameData& f,int i) {
    const auto& m=v.match;
    const float aim=i==v.seat?v.localAim:v.remoteAim;
    if(!v.body&&v.showRemote&&v.glance!=0.f&&i!=v.seat) {
        const auto& subject=m.players[i];
        const auto model=glm::rotate(moveTo(xyz(subject.feet)),-subject.yaw,vec3(0,1,0));
        const auto head=model*f.bones[4];
        const auto center=subject.role==Role::Cyborg?vec4(0,1.634f,-.146f,1):vec4(0,1.681f,-.311f,1);
        const auto eyes=vec3(head*center);
        auto local=glm::transpose(glm::mat3(head))*glm::normalize(v.eye-eyes);
        return {std::clamp(local.x,-.64f,.64f),std::clamp(local.y,-.23f,.23f),.19f,-.35f};
    }
    if(!v.body||!v.showRemote)return {0,0,0,-aim};
    const auto& k=m.players[i];
    const auto& a=m.players[1-i];
    if(!k.active||!a.active)return {};
    const float impact=m.outcome==Outcome::Contact && m.winner==1-i?
        (1-.46f*glm::smoothstep(.056f,.29f,v.finishAge)+.29f*glm::smoothstep(.31f,.65f,v.finishAge)):0.f;
    auto eyes=[](const Hunter& p) {
        auto point=bodyOrigin(p);
        point.y+=p.crouched?eyeLow:eyeStanding;
        return point;
    };
    const auto from=eyes(k),to=eyes(a);
    auto d=xyz(to)-xyz(from);
    const float dist=length(d);
    vec4 face{0,0,0,impact>0?impact:-aim};
    if(dist>16.f||dist<.12f||(veiled(a)&&v.contactReach<.05f))return face;
    const float c=std::cos(k.yaw),s=std::sin(k.yaw);
    const auto& head=f.bones[(i==v.seat?jointCount:0)+4];
    auto local=glm::transpose(glm::mat3(head))*vec3(c*d.x+s*d.z,d.y,-s*d.x+c*d.z)/dist;
    if(local.z>-.59f||!lineOfSight(world,m,from,to))return face;
    const float attention=glm::smoothstep(.59f,.88f,-local.z)*(1-glm::smoothstep(8.f,16.f,dist));
    face.x=attention*std::clamp(local.x,-.46f,.46f);
    face.y=attention*std::clamp(local.y,-.28f,.28f);
    face.z=attention*std::max(.25f*(1-glm::smoothstep(1.5f,5.f,dist)),v.contactReach);
    return face;
}
void beginPass(VkCommandBuffer cmd,VkExtent2D extent,const Image* depth,VkImageView color={},bool resume=false) {
    if(depth && !resume) changeImage(cmd,depth->image,depthAspect,discard,depthTarget);
    VkRenderingAttachmentInfo c{VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO};
    c.imageView=color;c.imageLayout=colorTarget;
    c.loadOp=resume?VK_ATTACHMENT_LOAD_OP_LOAD:VK_ATTACHMENT_LOAD_OP_CLEAR;c.storeOp=VK_ATTACHMENT_STORE_OP_STORE;
    c.clearValue.color={{.31f,.46f,.54f,1.f}};
    VkRenderingAttachmentInfo d{VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO};
    d.imageView=depth?depth->view:VK_NULL_HANDLE;d.imageLayout=depthTarget;
    d.loadOp=resume?VK_ATTACHMENT_LOAD_OP_LOAD:VK_ATTACHMENT_LOAD_OP_CLEAR;
    d.storeOp=VK_ATTACHMENT_STORE_OP_STORE;
    d.clearValue.depthStencil={1,0};
    VkRenderingInfo info{VK_STRUCTURE_TYPE_RENDERING_INFO};
    info.renderArea={{0,0},extent};info.layerCount=1;
    if(color){info.colorAttachmentCount=1;info.pColorAttachments=&c;}
    if(depth)info.pDepthAttachment=&d;
    vkCmdBeginRendering(cmd,&info);
    const VkViewport vp{0,0,float(extent.width),float(extent.height),0,1};
    vkCmdSetViewport(cmd,0,1,&vp);vkCmdSetScissor(cmd,0,1,&info.renderArea);
}
}

void Renderer::Impl::timings(FrameSlot& slot) {
    if(!slot.timestampReady)return;
    slot.timestampReady=false;
    std::array<std::uint64_t,timestampCount> t{};
    const auto result=vkGetQueryPoolResults(device,slot.timestamps,0,timestampCount,sizeof t,t.data(),
                                           sizeof(t.front()),VK_QUERY_RESULT_64_BIT);
    if(result==VK_NOT_READY)return;
    check(result,"Read GPU timestamps");
    if(!slot.measure)return;
    const auto mask=UINT64_MAX>>(64-timestampBits);
    const auto cost=[&](std::size_t a,std::size_t b) {
        return float(((t[b]-t[a])&mask)*double(properties.limits.timestampPeriod)*1e-6);
    };
    report->gpu[0].push_back(cost(0,5));
    for(std::size_t i=1;i<report->gpu.size();++i)report->gpu[i].push_back(cost(i-1,i));
    // Queries 6 and 7 subdivide the same opaque pass. Preserve the total
    // and its original endpoints for comparisons with previous captures.
    report->opaque[0].push_back(cost(2,6));
    report->opaque[1].push_back(cost(6,7));
    report->opaque[2].push_back(cost(7,3));
}
void Renderer::Impl::record(FrameSlot& slot,PresentImage& target,const View& v,bool capture) {
    // Sample the same rotated grid in motion and at rest. A cut never inherits
    // the last viewpoint, even when several inspections share one swapchain.
    const bool cut=!historyValid || v.cameraCut || historyRound!=v.match.round || glm::distance(v.eye,lastEye)>1.25f;
    if(cut)frameNumber=0;
    constexpr glm::vec2 pattern[]={{-.375f,-.125f},{.125f,-.375f},{.375f,.125f},{-.125f,.375f}};
    const auto k=v.still?std::min(frameNumber,3u):frameNumber%4;
    const auto jitter=v.temporal?pattern[k]:glm::vec2(0);
    auto frame=uniforms(v,size,jitter);
    // At most one fresh lift per hunter. Empty slots are inactive even
    // when a hunter walks away or a snapshot is first joined mid-round.
    for(std::size_t i=0;i<pickups.size();++i) {
        const int seat=v.match.pickupOwner[i];
        if(seat<0 || !v.returning[i] || v.match.water<pickups[i].y+.087f)continue;
        auto& wave=frame.wells[seat];
        const float age=View::liftCycle-v.returning[i]-View::liftStart;
        if(age>0.f && (wave.w==0 || age<wave.w))wave=vec4(xyz(pickups[i]),age);
    }
    float signal=0.f;
    if(beaconActive(v.match)||v.match.outcome==Outcome::Beacon) {
        signal=1.f;
        for(const auto& p:v.match.players)if(onBeacon(footing,p))
            signal=signal>1.f?4.f:p.role==Role::Cyborg?2.f:3.f;
    }
    frame.beacon=vec4(xyz(footing.beacon),signal);
    const int kestrel=v.match.players[0].role==Role::Cyborg?0:1;
    frame.control=vec4(float(v.match.control[kestrel])/beaconGoal,
                       float(v.match.control[1-kestrel])/beaconGoal,
                       gear::transfer(v,v.seat),gear::transfer(v,1-v.seat));
    const float stillWeight=frameNumber<4?float(frameNumber)/float(frameNumber+1):1.f;
    const float weight=cut||!v.temporal?0.f:(v.still?stillWeight:.8f);
    frame.previousViewProj=lastViewProj;
    frame.temporal={weight,v.still?1.f:0.f,v.temporal?1.f:0.f,float(k)};
    lastViewProj=frame.viewProj;
    lastEye=v.eye;historyRound=v.match.round;++frameNumber;
    animate(frame.bones,bind,v,footing);
    frame.hearth=vec4(0);
    std::array<woodland::AnimalPose,herdSize> animals;
    frame.paws.fill(vec4(0));
    if(footing.land) {
        std::array<float,2> nearest{25.f,25.f};
        for(unsigned den=0;den<herdSize;++den) {
            const auto& b=v.match.field.bears[den];
            const float range=glm::distance(xyz(b.feet)+vec3(0,.74f,0),v.eye);
            if(b.claimed||range>192.f)continue;
            using woodland::AnimalModel;
            const auto model=isGloam(den)?AnimalModel::Gloam:
                v.shorebearStudy?AnimalModel::Shorebear:AnimalModel::Ratchet;
            woodland::animal(*footing.land,b,model,v.seconds,animals[den]);
            const int next=nearest[0]>nearest[1]?0:1;
            if(!b.health||range>=nearest[next])continue;
            nearest[next]=range;
            auto* paw=frame.paws.data()+5*next;
            std::copy_n(animals[den].paws.begin(),4,paw);
            paw[4]=vec4(std::cos(b.yaw),std::sin(b.yaw),b.feet.x,b.feet.z);
        }
        const int north=v.eye.z<0.f;
        auto p=xyz(footing.land->camps[north]);
        if(glm::distance(p,v.eye)<85.f) {
            const bool shell=v.match.players[north].role==Role::Alien;
            frame.hearth=vec4(p+vec3(north?1.36f:-1.36f,1.32f,north?.28f:-.28f),shell?2.f:1.f);
        }
    }
    frame.kestrel=hunterExpression(v,footing,frame,kestrel);
    frame.mantle=hunterExpression(v,footing,frame,1-kestrel);
    frame.touch=vec4(0);
    // Anchor soft ground shadows to the same skinned toes as the visible
    // models. A lifted foot loses its contact independently of its partner.
    for(int local=0;local<2;++local) {
        const auto& p=v.match.players[local?v.seat:1-v.seat];
        const bool shown=local?v.body:v.showRemote&&p.active;
        const auto yaw=local&&!v.observer&&!p.vault?v.yaw:bodyYaw(p);
        const auto base=local&&!v.observer?
            v.eye-vec3(0,std::lerp(eyeStanding,eyeLow,v.localLow),0):xyz(bodyOrigin(p));
        const auto model=glm::rotate(moveTo(base),-yaw,vec3(0,1,0));
        const bool alien=p.role==Role::Alien;
        // Show the same brief discharge on both ends of a confirmed
        // touch. Reaching, being almost in range and recalling are distinct.
        if(alien && shown && v.match.outcome==Outcome::Contact && v.finishAge<.245f) {
            const auto joint=local*jointCount+(v.contactSide>0?12:8);
            auto tip=frame.bones[joint]*vec4(.344f*v.contactSide,.370f,-.130f,1);
            if(local && !v.observer)tip.z+=bodyShift(p,v.localLow);
            frame.touch=vec4(vec3(model*tip),.245f-v.finishAge);
        }
        frame.footAxis[2*local]=std::cos(yaw);
        frame.footAxis[2*local+1]=std::sin(yaw);
        for(int s=0;s<2;++s) {
            const int joint=s?20:16;
            auto rest=vec4(bind[int(p.role)][joint].x,0,alien?-.112f:-.036f,1);
            auto foot=model*frame.bones[local*jointCount+joint]*rest;
            foot.w=shown?(alien?.133f:.086f):0.f;
            frame.soles[2*local+s]=foot;
        }
    }
    std::memcpy(slot.constants.host,&frame,sizeof frame);
    const auto& overlay=ui.draw(v,size.width,size.height,signal==4.f,&footing);
    if(overlay.size()>maxUiVertices) throw std::runtime_error("Overlay vertex budget exceeded");
    if(!overlay.empty()) std::memcpy(slot.overlay.host,overlay.data(),overlay.size()*sizeof(UiVertex));
    const VkCommandBuffer cmd=slot.cmd;
    VkCommandBufferBeginInfo begin{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
    begin.flags=VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    check(vkBeginCommandBuffer(cmd,&begin),"Begin frame");
    if(slot.timestamps) {
        vkCmdResetQueryPool(cmd,slot.timestamps,0,timestampCount);
        vkCmdWriteTimestamp(cmd,VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,slot.timestamps,0);
        slot.measure=framesSeen++>=6;
    }
    const auto stamp=[&](unsigned k){
        if(slot.timestamps)vkCmdWriteTimestamp(cmd,VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT,slot.timestamps,k);
    };
    vkCmdBindDescriptorSets(cmd,VK_PIPELINE_BIND_POINT_GRAPHICS,layout,0,1,&slot.descriptor,0,nullptr);
    const VkDeviceSize offset=0;
    vkCmdBindVertexBuffers(cmd,0,1,&vertices.buffer,&offset);
    vkCmdBindIndexBuffer(cmd,indices.buffer,0,VK_INDEX_TYPE_UINT32);
    auto pipeline=[&](Pipeline p){vkCmdBindPipeline(cmd,VK_PIPELINE_BIND_POINT_GRAPHICS,pipes[p]);};
    auto push=[&](const DrawData& d){
        vkCmdPushConstants(cmd,layout,VK_SHADER_STAGE_VERTEX_BIT|VK_SHADER_STAGE_FRAGMENT_BIT,0,sizeof(d),&d);
    };
    const auto upper=frame.viewProj*glm::scale(moveTo({0,2*frame.beacon.y,0}),vec3(1,-1,1));
    Draw mimic{};
    DrawData mimicPose{};
    VkDeviceSize batchOffset=0;
    std::uint32_t planted=0;
    const float focal=.5f*float(size.height)/std::tan(glm::radians(v.lensAngle())*.5f);
    // At island distances, bolts and individual strands can be smaller
    // than one pixel. The long lens and a higher resolution automatically
    // bring the district and its props back to full detail sooner.
    const auto stationEdge=glm::max(glm::abs(v.eye-vec3(-15,4,-2))-vec3(53,24,34),vec3(0));
    const float districtRange=glm::length(stationEdge);
    const bool distant=footing.land && districtRange>std::max(67.f,1.53f*focal*Visibility::districtCell);
    const float propRange=std::max(26.f,1.62f*focal*Visibility::propCell);
    auto geometry=[&](Pipeline pass,bool nearTile=false,bool deck=false,TideRows rows=TideRows{}){
        pipeline(pass);
        const float mirror=nearTile?2.f:deck?3.f:pass==Reflected?1.f:0.f;
        const auto& matrix=nearTile?frame.closeSun:pass==Sun?frame.sunProj:
                           deck?upper:pass==Reflected?frame.mirrorProj:frame.viewProj;
        const Frustum frustum(matrix,rows);
        std::uint32_t submitted=0;
        const auto issue=[&](Draw range){
            vkCmdDrawIndexed(cmd,range.count,1,range.first,0,0);
            submitted+=range.count/3;
        };
        // The visibility lists retain index order. Batch them without
        // sharing host memory between frames or adding a submission.
        auto batch=[&](std::span<const Draw> ranges) {
            using Command=VkDrawIndexedIndirectCommand;
            const VkDeviceSize bytes=ranges.size()*sizeof(Command);
            if(!multiDraw||ranges.size()<8||ranges.size()>properties.limits.maxDrawIndirectCount||
               batchOffset+bytes>slot.batches.size) {
                for(auto r:ranges)issue(r);
                return;
            }
            auto* dst=reinterpret_cast<Command*>(static_cast<std::byte*>(slot.batches.host)+batchOffset);
            for(const auto& r:ranges) {
                *dst++={r.count,1,r.first,0,0};
                submitted+=r.count/3;
            }
            vkCmdDrawIndexedIndirect(cmd,slot.batches.buffer,batchOffset,
                                     std::uint32_t(ranges.size()),sizeof(Command));
            batchOffset+=bytes;
        };
        auto draw=[&](Asset a,const mat4& model,float speed=0.f,float cycle=0.f,vec4 coat={},vec4 limb={}) {
            const int rig=rigIndex(a);
            const float material=(a==Orison || (a>=Orrery&&a<=Corolla))?float(Prism):
                (a==Undertide||a==Nacre||a==Ravel)?float(Spur):
                a>=RatchetBody&&a<=RatchetBR?.25f:
                a>=GloamBody&&a<=GloamBR?.375f:
                a>=BearBody&&a<=BearBR?.5f:a==Rainbreak?.75f:a==Wood?.875f:a==Bower?.625f:
                a>=Fir0B?0.f:float(a);
            const DrawData d{model,{mirror,rig<0?material:float(rig+1),speed,cycle},coat,limb};
            if(rig<0) {
                push(d);
                Draw range=a==Cover && speed<.5f?visibility.steelCover:draws[a];
                if(auto farRange=visibility.distantProps[a];farRange.count) {
                    const auto at=a==HallSteps?vec3(-36,2.16f,6.6f):vec3(model[3]);
                    if(glm::distance(at,v.eye)>propRange+(a==HallSteps?18.f:3.f))
                        range=farRange;
                }
                issue(range);
                return;
            }
            const auto role=rig+2*int(a==RookBody||a==SailBody);
            if(pass!=Terrain) {
                push(d);
                issue((pass==Sun&&!nearTile?visibility.silhouette:visibility.midDetail)[role]);
                return;
            }
            // Push after each bind. On lavapipe a depth-only draw could
            // leave the next fragment shader reading the station's asset
            // ID, losing the iris, cloth grain and shell highlights.
            const auto hunterPass=[&](Pipeline p){pipeline(p);push(d);};
            if(speed<0 && !v.observer) {
                const auto local=std::span(frame.bones).subspan<jointCount,jointCount>();
                visibility.firstPerson[role].collect(visibleBody,matrix*model,local);
                // Reject hidden layers of cloth and shell before shading
                // them. The depth and colour passes share the collar cut.
                if(clipWater) {
                    hunterPass(HandDepth);batch(visibleBody);
                }
                hunterPass(clipWater?Hands:Terrain);
                batch(visibleBody);
            } else {
                // Use projected size, so a narrow field of view or a higher
                // output resolution buys back detail at the same distance.
                const vec3 at=vec3(model[3])+vec3(0,.94f,0);
                const float nearSide=glm::distance(v.eye,at)-1.03f;
                const bool echo=speed>1.5f;
                auto range=draws[a];
                if(nearSide>std::max(8.5f,1.27f*focal*Visibility::mediumCell))range=visibility.midDetail[role];
                else if(nearSide>std::max(3.85f,1.27f*focal*Visibility::nearCell))range=visibility.nearDetail[role];
                if(rig==1 && speed>=0.f && !echo && frame.field.z>.001f) {
                    // Save one transform for the concealed rival. The
                    // material needs the scene behind it, including foliage.
                    mimic=range;
                    mimicPose=d;
                    return;
                }
                if(!echo && range.first==draws[a].first) {
                    hunterPass(BodyDepth);issue(range);
                }
                hunterPass(echo?Terrain:Actor);
                issue(range);
            }
        };
        auto actor=[&](Role r){return hunterBodies[int(r)+2*int(v.match.roster.original(r))];};
        std::array<mat4,2> carrier{};
        std::array<bool,2> equipped{};
        const auto& other=v.match.players[1-v.seat];
        if(other.active&&v.showRemote&&(pass==Terrain||frame.field.z<.42f)) {
            auto model=glm::rotate(moveTo(xyz(bodyOrigin(other))),-bodyYaw(other),vec3(0,1,0));

            const auto asset=actor(other.role);
            if(frustum.sees(xyz(other.feet)+vec3(0,.95f,0),vec3(1.52f,1.42f,1.52f))) {
                draw(asset,model,v.remoteSpeed,v.stride);
                carrier[1-v.seat]=model;equipped[1-v.seat]=true;
            }
            const auto& echo=v.recall[1-v.seat];
            if(echo.posture && echo.age<.51f && pass==Terrain) {
                const auto origin=glm::rotate(moveTo(echo.origin),-echo.yaw,vec3(0,1,0));
                draw(asset,origin,2.f,echo.age/.51f);
            }
        }
        if(v.body) {
            const auto& me=v.match.players[v.seat];
            auto feet=v.eye-vec3(0,std::lerp(eyeStanding,eyeLow,v.localLow),0);
            if(v.observer)feet=xyz(bodyOrigin(me));
            auto model=glm::rotate(moveTo(feet),-(v.observer||me.vault?bodyYaw(me):v.yaw),vec3(0,1,0));
            if(pass==Terrain&&!v.observer)model=glm::translate(model,vec3(0,0,bodyShift(me,v.localLow)));
            if(pass!=Reflected || frustum.sees(feet+vec3(0,1,0),vec3(1.01f,1.14f,1.01f))) {
                draw(actor(me.role),model,v.observer?-2.f:-1.f,v.localStride);
                carrier[v.seat]=model;equipped[v.seat]=true;
            }
        }
        if(pass==Terrain)stamp(6);
        if(pass==Terrain && !distant && visibility.occluders.count) {
            push({mat4(1),{mirror,float(Station),0.f,0.f}});
            pipeline(Prime);
            issue(visibility.occluders);
        }
        if(pass!=Sun)pipeline(pass==Reflected?MirrorScenery:Scenery);
        for(int i=0;i<2;++i)if(equipped[i]) {
            const auto first=frame.bones.data()+(i==v.seat?jointCount:0);
            gear::carried(v,i,bind[int(v.match.players[i].role)],first,carrier[i],draw);
        }
        if(footing.land) {
            const auto& island=*footing.land;
            if(frustum.sees({-36.f,2.16f,6.6f},{18.f,4.11f,3.f}))
                draw(HallSteps,mat4(1));
            for(int j=0;j<2;++j) {
                auto at=xyz(island.camps[j]);
                if(frustum.sees(at+vec3(0,1.56f,0),vec3(2.61f,1.91f,2.46f)))
                    draw(v.match.players[j].role==Role::Alien?Bower:Camp,glm::rotate(moveTo(at),j?3.14159265f:0.f,vec3(0,1,0)));
            }
            for(unsigned den=0;den<herdSize;++den) {
                const auto& b=v.match.field.bears[den];
                const bool cat=isGloam(den);
                auto center=xyz(b.feet)+vec3(0,.74f,0);
                if(!animals[den].count ||
                   !frustum.sees(center,cat?vec3(2.38f):vec3(1.89f,1.51f,1.89f)))continue;
                const auto coat=cat?v.coats[den-outerDens]:vec4(0);
                animals[den].submit([&](Asset a,const mat4& model,float bend,float toe,vec4 limb) {
                    draw(a,model,bend,toe,coat,limb);
                });
            }
            for(int j=0;j<2;++j) {
                for(const auto& b:v.match.field.walls[j])if(b.active&&
                    frustum.sees(xyz(b.at)+vec3(0,.82f,0),vec3(1.47f,1.f,.73f)))
                    draw(Rainbreak,moveTo(xyz(b.at)));
                for(const auto& r:v.match.field.rings[j])if(r.active&&
                    frustum.sees(xyz(r.at),vec3(1.12f))) {
                    auto t=moveTo(xyz(r.at)+vec3(0,.053f,0));
                    const auto n=xyz(r.at);
                    const auto dx=island.elevation(n.x+.6f,n.z)-island.elevation(n.x-.6f,n.z);
                    const auto dz=island.elevation(n.x,n.z+.6f)-island.elevation(n.x,n.z-.6f);
                    t=glm::rotate(t,std::atan2(dx,1.2f),vec3(0,0,1));
                    t=glm::rotate(t,-std::atan2(dz,1.2f),vec3(1,0,0));
                    draw(Ring,t);
                }
            }
            for(std::size_t j=0;j<island.caches.size();++j) {
                if(v.match.field.collected(unsigned(j)))continue;
                const auto& cache=island.caches[j];
                auto at=xyz(cache.feet);
                if(glm::distance(at,v.eye)>83.f || !frustum.sees(at+vec3(0,.5f,0),vec3(.95f)))continue;
                auto pose=moveTo(at);
                if(cache.type==Material::Wood) {
                    const float dx=island.elevation(at.x+.54f,at.z)-island.elevation(at.x-.54f,at.z);
                    const float dz=island.elevation(at.x,at.z+.54f)-island.elevation(at.x,at.z-.54f);
                    pose=glm::rotate(pose,std::atan2(dx,1.08f),vec3(0,0,1));
                    pose=glm::rotate(pose,-std::atan2(dz,1.08f),vec3(1,0,0));
                }
                draw(Asset(Wood+int(cache.type)),glm::rotate(pose,float(j)*2.39996f,vec3(0,1,0)));
            }
        }
        for(std::size_t i=0;i<v.match.pickupOwner.size();++i) {
            const auto p=xyz(pickups[i]);
            if(frustum.sees(p+vec3(0,.57f,0),vec3(.68f,.84f,.68f)))gear::supply(v,i,p,draw);
        }
        for(int i=0;i<2;++i) {
            const auto& p=v.match.players[i];
            if(p.deployed&&frustum.sees(xyz(p.shelter)+vec3(0,.825f,0),vec3(1.21f,.83f,.39f)))
                gear::shelter(p,1.f-v.hands[i].place,draw);
            if(p.lure) {
                auto point=xyz(p.lureOrigin);
                point.y=std::max(point.y,v.match.water-.035f+.018f*std::sin(v.seconds*3.31f));
                if(frustum.sees(point,vec3(.37f)))gear::decoy(p,point,draw);
            }
        }
        if(!footing.land && (v.match.phase==Phase::Prepare || v.match.phase==Phase::Waiting)) {
            // The last three warning chimes precede the gate folding into the deck.
            const float t=v.match.phase==Phase::Waiting?1.f:glm::smoothstep(0.f,.52f,v.match.remaining*dt);
            auto arm=[&](float x,float w,float h) {
                draw(Barrier,glm::scale(moveTo({x,h,-2.f}),vec3(w/5.7f,std::max(t,.002f),1)));
            };
            arm(-13,4,0);arm(-7.92f,5.78f,0);arm(-2.5f,5.02f,0);arm(1.87f,3.74f,0);
            arm(7.52f,5.27f,0);arm(12.6f,3.41f,0);arm(18,6,0);
            arm(1.73f,5.74f,3.6f);
        }
        push({mat4(1),{mirror,float(Station),0.f,0.f}});
        if(pass==Sun&&!nearTile) {
            batch(windCasters);
        } else {
            const float floor=deck?frame.beacon.y:pass==Reflected?frame.screen.w:-1e9f;
            visibility.collect(visible,frustum,v.eye,floor);
            // Rigid casters need only their positions. Keep moving foliage
            // in the masked pipeline in both light and camera space.
            visibility.surfaces(visibleStation,visible,frustum,floor,distant);
            if(pass==Sun)pipeline(SolidSun);
            batch(visibleStation.solid);
            if(pass==Terrain)stamp(7);
            if(!visibleStation.leaves.empty()) {
                pipeline(pass==Sun?Sun:pass==Reflected?MirrorFoliage:Foliage);
                batch(visibleStation.leaves);
            }
        }
        if(const auto& island=footing.land) {
            // Each in-flight slot owns its plant transforms until its fence
            // signals. Shadow, reflection and primary draws use disjoint runs.
            const bool overview=v.eye.y>92.f;
            stands.collect(*island,frustum,v.eye,pass==Reflected,pass==Sun,overview);
            for(const bool leaves:{false,true}) {
                if(leaves)pipeline(pass==Sun?Sun:pass==Reflected?MirrorFoliage:Foliage);
                else pipeline(pass==Sun?SolidSun:pass==Reflected?MirrorScenery:Scenery);
                push({mat4(1),{mirror,-1.f,0.f,0.f}});
                for(int a=Fir0B;a<=Scree;++a) {
                    if(woodland::Stands::foliage(Asset(a))!=leaves)continue;
                    const auto& instances=stands.lists[a-Fir0B];
                    const auto count=std::uint32_t(instances.size());
                    if(!count)continue;
                    if(planted+count>woodland::capacity)throw std::runtime_error("Tree instance budget exceeded");
                    std::memcpy(static_cast<woodland::Planted*>(slot.forest.host)+planted,
                                instances.data(),count*sizeof(woodland::Planted));
                    const auto range=draws[a];
                    vkCmdDrawIndexed(cmd,range.count,count,range.first,0,planted);
                    submitted+=range.count/3*count;
                    planted+=count;
                }
            }
        }
        if(report) {
            auto& samples=report->triangles[pass==Sun?0:pass==Reflected?1:2];
            if(nearTile||deck)samples.back()+=float(submitted);
            else samples.push_back(float(submitted));
        }
        if(pass!=Sun) {pipeline(Sky);vkCmdDraw(cmd,3,1,0,0);}
    };
    // The distant cascade never moves. Draw its opaque station depth once
    // and reuse it across both in-flight frames and any window resizes.
    // The near tile follows the viewer and is always drawn from scratch.
    constexpr auto source=VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,dest=VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
    if(!fixedSunReady || (footing.land && cachedSun!=frame.sunProj)) {
        cachedSun=frame.sunProj;
        const Frustum farTile(frame.sunProj);
        visibility.collectSun(windCasters,farTile,false);
        beginPass(cmd,fixedSun.extent,&fixedSun);
        pipeline(SolidSun);
        push({mat4(1),{0.f,float(Station),0.f,0.f}});
        for(const auto& part:windCasters)vkCmdDrawIndexed(cmd,part.count,1,part.first,0,0);
        vkCmdEndRendering(cmd);
        changeImage(cmd,fixedSun.image,depthAspect,depthTarget,source);
        visibility.collectSun(windCasters,farTile,true);
        fixedSunReady=true;
    }
    changeImage(cmd,slot.shadow.image,depthAspect,discard,dest);
    VkImageCopy tileCopy{};
    tileCopy.srcSubresource=tileCopy.dstSubresource={depthAspect,0,0,1};
    tileCopy.extent={fixedSun.extent.width,fixedSun.extent.height,1};
    vkCmdCopyImage(cmd,fixedSun.image,source,slot.shadow.image,dest,1,&tileCopy);
    changeImage(cmd,slot.shadow.image,depthAspect,dest,depthTarget);
    beginPass(cmd,slot.shadow.extent,&slot.shadow,{},true);
    VkClearAttachment clear{};
    clear.aspectMask=depthAspect;
    clear.clearValue.depthStencil={1.f,0};
    const VkClearRect nearRect{{{int(fixedSun.extent.width),0},fixedSun.extent},0,1};
    vkCmdClearAttachments(cmd,1,&clear,1,&nearRect);
    for(int i=0;i<2;++i) {
        const VkViewport tile{float(i*fixedSun.extent.width),0,float(fixedSun.extent.width),
                              float(fixedSun.extent.height),0.f,1.f};
        vkCmdSetViewport(cmd,0,1,&tile);
        geometry(Sun,i==1);
    }
    vkCmdEndRendering(cmd);
    stamp(1);
    changeImage(cmd,slot.shadow.image,depthAspect,depthTarget,sampleTarget);
    changeImage(cmd,slot.reflection.image,colorAspect,discard,colorTarget);
    beginPass(cmd,slot.mirrorDepth.extent,&slot.mirrorDepth,slot.reflection.view);
    const float width=float(slot.reflection.extent.width),height=float(slot.reflection.extent.height/3);
    const VkViewport tide{0,0,width,2*height,0,1};
    vkCmdSetViewport(cmd,0,1,&tide);
    auto rows=tideRows(frame.invViewProj,v.eye,footing,frame.screen.z);
    if(rows.bottom>rows.top) {
        // Round outwards and include the edge of the filter footprint.
        const int h=int(2*height);
        const int first=std::max(0,int(std::floor(h*rows.top))-2);
        const int end=std::min(h,int(std::ceil(h*rows.bottom))+2);
        const VkRect2D band{{0,first},{uint32_t(width),uint32_t(end-first)}};
        vkCmdSetScissor(cmd,0,1,&band);
        geometry(Reflected,false,false,{float(first)/h,float(end)/h});
    } else if(report)report->triangles[1].push_back(0);
    const float deck=frame.beacon.y;
    const Frustum mainView(frame.viewProj);
    const bool pool=v.eye.x<-36.f && mainView.sees({-50.69f,deck,6.6f},{5.04f,.056f,4.08f});
    if(v.eye.y>deck && (pool || mainView.sees({2,deck,-2},{13.1f,.056f,4.1f}))) {
        const VkViewport landing{0,2*height,width*.5f,height,0,1};
        vkCmdSetViewport(cmd,0,1,&landing);
        const VkRect2D tile{{0,int(2*height)},{uint32_t(width*.5f),uint32_t(height)}};
        vkCmdSetScissor(cmd,0,1,&tile);
        geometry(Reflected,false,true);
    }
    vkCmdEndRendering(cmd);
    stamp(2);
    changeImage(cmd,slot.reflection.image,colorAspect,colorTarget,sampleTarget);
    changeImage(cmd,slot.sceneColor.image,colorAspect,discard,colorTarget);
    beginPass(cmd,size,&slot.depth,slot.sceneColor.view);
    geometry(Terrain);
    vkCmdEndRendering(cmd);
    stamp(3);
    // Preserve the opaque color and depth. A refracted sample must not read
    // a target while the water pass is writing to it.
    auto preserve=[&](const Image& src,const Image& copy,VkImageAspectFlags aspect,VkImageLayout attachment) {
        constexpr auto from=VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,to=VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
        changeImage(cmd,src.image,aspect,attachment,from);
        changeImage(cmd,copy.image,aspect,discard,to);
        VkImageCopy region{};
        region.srcSubresource=region.dstSubresource={aspect,0,0,1};
        region.extent={size.width,size.height,1};
        vkCmdCopyImage(cmd,src.image,from,copy.image,to,1,&region);
        changeImage(cmd,copy.image,aspect,to,sampleTarget);
        changeImage(cmd,src.image,aspect,from,attachment);
    };
    preserve(slot.sceneColor,slot.bed,colorAspect,colorTarget);
    preserve(slot.depth,slot.bedDepth,depthAspect,depthTarget);
    beginPass(cmd,size,&slot.depth,slot.sceneColor.view,true);
    const unsigned tiles=footing.land?256:160;
    pipeline(Water);vkCmdDraw(cmd,2*(tiles+1),tiles,0,0);
    // The tributary follows a sloping bed well above the tide. Its
    // refraction reads the same untouched terrain as the tidal plane.
    if(tributary.count && mainView.sees({-56.f,45.f,72.f},{101.f,49.f,26.f})) {
        pipeline(Stream);
        push({mat4(1),{0.f,float(Station),0.f,0.f}});
        vkCmdDrawIndexed(cmd,tributary.count,1,tributary.first,0,0);
        if(report)report->triangles[2].back()+=float(tributary.count/3);
    }
    if(tributary.count&&mainView.sees({-136.f,65.f,73.f},{23.f,28.f,16.f})) {
        pipeline(Falls);
        for(unsigned i=0;i<cascade::drops.size();++i) {
            const auto& d=cascade::drops[i];
            const auto a=xyz(d.lip),b=xyz(d.foot);
            if(!mainView.sees(.5f*(a+b),vec3(10,.5f*(a.y-b.y)+4.f,d.half+6)))continue;
            mat4 spout(1);
            spout[0]=vec4(a,d.half);spout[1]=vec4(b,d.split);
            const float range=std::min(glm::distance(v.eye,a),glm::distance(v.eye,b));
            const float proximity=1.f-glm::smoothstep(29.f,58.f,range);
            push({spout,{float(i),proximity,0,0}});
            // 66 x 28 connected cells. The extra 6,144 filaments and
            // 2,176 fragments fade out before dropping the near draw.
            vkCmdDraw(cmd,6*(66*28+5232+(proximity>0.f?8320:0)),1,0,0);
        }
    }
    if(!breakers.empty()&&v.eye.y<56.f&&std::max(std::abs(v.eye.x),std::abs(v.eye.z))>24.f) {
        bool active=false;
        for(unsigned i=0;i<breakers.size();++i) {
            const auto& b=breakers[i];
            const vec3 at{b.center.x,v.match.water,b.center.y};
            const vec3 d=v.eye-at;
            if(glm::dot(d,d)>56.f*56.f||!mainView.sees(at,vec3(4,3,4)))continue;
            if(!active) {pipeline(Falls);active=true;}
            mat4 burst(1);
            burst[0]=vec4(at,b.steepness);
            burst[1]=vec4(b.inward.x,0,b.inward.y,0);
            push({burst,{float(i+8),0,0,0}});
            vkCmdDraw(cmd,6*224,1,0,0);
        }
    }
    if(mimic.count) {
        // Writing the depth silhouette first prevents internal layers
        // from revealing the camouflaged hunter through overlapping skin.
        push(mimicPose);
        pipeline(BodyDepth);
        vkCmdDrawIndexed(cmd,mimic.count,1,mimic.first,0,0);
        pipeline(Mimic);
        vkCmdDrawIndexed(cmd,mimic.count,1,mimic.first,0,0);
        if(report)report->triangles[2].back()+=2.f*float(mimic.count/3);
    }
    pipeline(Rain);vkCmdDraw(cmd,6*(24200+4*64),1,0,0);
    vkCmdEndRendering(cmd);
    stamp(4);
    changeImage(cmd,slot.sceneColor.image,colorAspect,colorTarget,sampleTarget);
    changeImage(cmd,slot.depth.image,depthAspect,depthTarget,sampleTarget);
    // Two in-flight slots share the histories on the graphics queue. Wait
    // for the last frame's read before rendering into this slot again.
    if(!historyValid)changeImage(cmd,slots[1-cursor].history.image,colorAspect,discard,sampleTarget);
    changeImage(cmd,slot.history.image,colorAspect,historyValid?sampleTarget:discard,colorTarget);
    beginPass(cmd,size,nullptr,slot.history.view);
    pipeline(Temporal);vkCmdDraw(cmd,3,1,0,0);
    vkCmdEndRendering(cmd);
    changeImage(cmd,slot.history.image,colorAspect,colorTarget,sampleTarget);
    historyValid=true;
    changeImage(cmd,target.image,colorAspect,discard,colorTarget);
    beginPass(cmd,size,nullptr,target.view);
    pipeline(Resolve);vkCmdDraw(cmd,3,1,0,0);
    if(!overlay.empty()){
        pipeline(Hud);
        vkCmdBindVertexBuffers(cmd,0,1,&slot.overlay.buffer,&offset);
        vkCmdDraw(cmd,uint32_t(overlay.size()),1,0,0);
    }
    vkCmdEndRendering(cmd);
    stamp(5);
    if(capture) {
        if(!slot.readback.buffer) slot.readback=buffer(VkDeviceSize(size.width)*size.height*4,VK_BUFFER_USAGE_TRANSFER_DST_BIT,true);
        changeImage(cmd,target.image,colorAspect,colorTarget,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
        VkBufferImageCopy region{};
        region.imageExtent={size.width,size.height,1};
        region.imageSubresource={colorAspect,0,0,1};
        vkCmdCopyImageToBuffer(cmd,target.image,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,slot.readback.buffer,1,&region);
    }
    if(chain)changeImage(cmd,target.image,colorAspect,capture?VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL:colorTarget,
                         VK_IMAGE_LAYOUT_PRESENT_SRC_KHR);
    check(vkEndCommandBuffer(cmd),"End frame");
}
void Renderer::Impl::saveFrame(FrameSlot& slot,const std::filesystem::path& path) {
    check(vkWaitForFences(device,1,&slot.fence,VK_TRUE,UINT64_MAX),"Wait for screenshot");
    // Copy once before permuting channels or filtering PNG scanlines. Both
    // involve repeated reads that are expensive in mapped upload memory.
    if(writing.valid())writing.get();
    std::vector<std::uint8_t> copy(slot.readback.size);
    std::memcpy(copy.data(),slot.readback.host,copy.size());
    writing=std::async(std::launch::async,[path,bytes=std::move(copy),extent=size,swap=format==VK_FORMAT_B8G8R8A8_UNORM]() mutable {
        if(swap)for(std::size_t i=0;i<bytes.size();i+=4)std::swap(bytes[i],bytes[i+2]);
        if(path.has_parent_path())std::filesystem::create_directories(path.parent_path());
        std::ofstream out(path,std::ios::binary);
        auto write=[](void* file,void* data,int n) {
            static_cast<std::ofstream*>(file)->write(static_cast<const char*>(data),n);
        };
        const int ok=stbi_write_png_to_func(write,&out,int(extent.width),int(extent.height),4,
                                            bytes.data(),int(extent.width)*4);
        out.close();
        if(!ok || !out)throw std::runtime_error("Could not save screenshot");
        imageReport(path.filename().string(),bytes,extent.width,extent.height);
        std::cout<<"Captured "<<path.filename().string()<<std::endl;
    });
}
bool Renderer::Impl::frame(const View& v,const std::filesystem::path& path) {
    using Clock=Telemetry::Clock;
    const auto sample=[&]{return report?Clock::now():Clock::time_point{};};
    const auto before=sample();
    if(changed&&!rebuild()) return false;
    auto& s=slots[cursor];
    check(vkWaitForFences(device,1,&s.fence,VK_TRUE,UINT64_MAX),"Frame fence");
    timings(s);
    auto imageIndex=std::uint32_t(cursor);
    if(chain) {
        auto result=vkAcquireNextImageKHR(device,chain,UINT64_MAX,s.available,VK_NULL_HANDLE,&imageIndex);
        if(result==VK_ERROR_OUT_OF_DATE_KHR){changed=true;return false;}
        if(result==VK_SUBOPTIMAL_KHR) changed=true;
        else check(result,"Acquire swapchain image");
    }
    const auto ready=sample();
    auto& target=images[imageIndex];
    check(vkResetCommandPool(device,s.pool,0),"Reset frame pool");
    record(s,target,v,!path.empty());
    const auto recorded=sample();
    check(vkResetFences(device,1,&s.fence),"Reset frame fence");
    VkPipelineStageFlags wait=VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    VkSubmitInfo submit{VK_STRUCTURE_TYPE_SUBMIT_INFO};
    if(chain) {
        submit.waitSemaphoreCount=1;submit.pWaitSemaphores=&s.available;submit.pWaitDstStageMask=&wait;
        submit.signalSemaphoreCount=1;submit.pSignalSemaphores=&target.ready;
    }
    submit.commandBufferCount=1;submit.pCommandBuffers=&s.cmd;
    check(vkQueueSubmit(queue,1,&submit,s.fence),"Queue frame");
    const auto submitted=sample();
    s.timestampReady=bool(s.timestamps);
    if(chain) {
        VkPresentInfoKHR p{VK_STRUCTURE_TYPE_PRESENT_INFO_KHR};
        p.waitSemaphoreCount=1;p.pWaitSemaphores=&target.ready;p.swapchainCount=1;
        p.pSwapchains=&chain;p.pImageIndices=&imageIndex;
        auto result=vkQueuePresentKHR(queue,&p);
        if(result==VK_ERROR_OUT_OF_DATE_KHR || result==VK_SUBOPTIMAL_KHR) changed=true;
        else check(result,"Present frame");
    }
    if(report) {
        using Millis=std::chrono::duration<float,std::milli>;
        report->finished=Clock::now();
        report->pending.tick=v.match.tick;
        report->pending.acquire=Millis(ready-before).count();
        report->pending.record=Millis(recorded-ready).count();
        report->pending.submit=Millis(submitted-recorded).count();
        report->pending.present=Millis(report->finished-submitted).count();
    }
    if(!path.empty()) saveFrame(s,path);
    cursor=(cursor+1)%slots.size();
    return true;
}
Renderer::Renderer(SDL_Window* window,const std::filesystem::path& data,const Scene& scene,const World& world,bool vsync,Telemetry* report,
                   int offscreenWidth,int offscreenHeight)
:impl(std::make_unique<Impl>()) {
    if(!window) {
        if(offscreenWidth<=0||offscreenHeight<=0)throw std::invalid_argument("Missing offscreen resolution");
        impl->size={std::uint32_t(offscreenWidth),std::uint32_t(offscreenHeight)};
    }
    impl->report=report;
    impl->pickups=world.pickups;
    impl->footing=world;
    impl->init(window,data,scene,vsync);
}
Renderer::~Renderer()=default;
void Renderer::finishCaptures(){
    if(impl->writing.valid())impl->writing.get();
    for(auto& s:impl->slots)if(s.timestampReady) {
        check(vkWaitForFences(impl->device,1,&s.fence,VK_TRUE,UINT64_MAX),"Final timings");
        impl->timings(s);
    }
}
void Renderer::resize(){
#ifndef UNDERTOW_NO_WINDOW
    if(!impl->window)return;
    int width=0,height=0;
    SDL_GetWindowSizeInPixels(impl->window,&width,&height);
    if(width!=int(impl->size.width)||height!=int(impl->size.height))impl->changed=true;
#endif
}
bool Renderer::present(const View& view,const std::filesystem::path& path){return impl->frame(view,path);}
std::string Renderer::deviceName() const {return impl->properties.deviceName;}
} // namespace undertow
