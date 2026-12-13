#include "device.hpp"
#include <glm/gtc/matrix_transform.hpp>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <iostream>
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
FrameData uniforms(const View& view,VkExtent2D wh) {
    FrameData f{};
    const auto& m=view.match;
    const auto& self=m.players[view.seat];
    const auto& other=m.players[1-view.seat];
    const float x=std::sin(view.yaw),z=-std::cos(view.yaw),c=std::cos(view.pitch);
    const vec3 direction{x*c,std::sin(view.pitch),z*c},up{0,1,0};
    auto proj=glm::perspectiveRH_ZO(glm::radians(71.f),float(wh.width)/float(wh.height),.045f,392.f);
    proj[1][1]*=-1;
    f.viewProj=proj*glm::lookAtRH(view.eye,view.eye+direction,up);
    f.invViewProj=glm::inverse(f.viewProj);
    const auto plane=std::max(.006f,m.water);
    f.mirrorProj=f.viewProj*glm::scale(moveTo({0,plane*2,0}),vec3(1,-1,1));
    const vec3 light=glm::normalize(vec3(-.66f,.86f,.47f)),center(2,0,-2);
    auto sun=glm::orthoRH_ZO(-32.f,32.f,-32.f,32.f,1.f,147.f);
    sun[1][1]*=-1;
    f.sunProj=sun*glm::lookAtRH(center+light*86.f,center,up);
    f.eyeTime=vec4(view.eye,view.seconds);
    f.screen=vec4(float(wh.width),float(wh.height),m.water,plane);
    f.sun=vec4(light,1.f);
    f.state=vec4(view.hunt,self.role==Role::Alien?1.f:0.f,view.feedback,0.f);
    f.contact=vec4(xyz(other.feet),other.active && view.showRemote?1.f:0.f);
    f.coverA=vec4(xyz(self.shelter),self.deployed?1.f:0.f);
    f.coverB=vec4(xyz(other.shelter),other.deployed?1.f:0.f);
    return f;
}
void beginPass(VkCommandBuffer cmd,VkExtent2D extent,const Image* depth,VkImageView color={}) {
    if(depth) changeImage(cmd,depth->image,depthAspect,discard,depthTarget);
    VkRenderingAttachmentInfo c{VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO};
    c.imageView=color;c.imageLayout=colorTarget;
    c.loadOp=VK_ATTACHMENT_LOAD_OP_CLEAR;c.storeOp=VK_ATTACHMENT_STORE_OP_STORE;
    c.clearValue.color={{.31f,.46f,.54f,1.f}};
    VkRenderingAttachmentInfo d{VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO};
    d.imageView=depth?depth->view:VK_NULL_HANDLE;d.imageLayout=depthTarget;
    d.loadOp=VK_ATTACHMENT_LOAD_OP_CLEAR;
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

void Renderer::Impl::record(FrameSlot& slot,PresentImage& target,const View& v,bool capture) {
    const auto frame=uniforms(v,size);
    std::memcpy(slot.constants.host,&frame,sizeof frame);
    const auto& overlay=ui.draw(v,size.width,size.height);
    if(overlay.size()>maxUiVertices) throw std::runtime_error("Overlay vertex budget exceeded");
    if(!overlay.empty()) std::memcpy(slot.overlay.host,overlay.data(),overlay.size()*sizeof(UiVertex));
    const VkCommandBuffer cmd=slot.cmd;
    VkCommandBufferBeginInfo begin{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
    begin.flags=VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    check(vkBeginCommandBuffer(cmd,&begin),"Begin frame");
    vkCmdBindDescriptorSets(cmd,VK_PIPELINE_BIND_POINT_GRAPHICS,layout,0,1,&slot.descriptor,0,nullptr);
    const VkDeviceSize offset=0;
    vkCmdBindVertexBuffers(cmd,0,1,&vertices.buffer,&offset);
    vkCmdBindIndexBuffer(cmd,indices.buffer,0,VK_INDEX_TYPE_UINT32);
    auto pipeline=[&](Pipeline p){vkCmdBindPipeline(cmd,VK_PIPELINE_BIND_POINT_GRAPHICS,pipes[p]);};
    auto push=[&](const DrawData& d){
        vkCmdPushConstants(cmd,layout,VK_SHADER_STAGE_VERTEX_BIT|VK_SHADER_STAGE_FRAGMENT_BIT,0,sizeof(d),&d);
    };
    auto geometry=[&](Pipeline pass){
        pipeline(pass);
        const float mirror=pass==Reflected?1.f:0.f;
        auto draw=[&](Asset a,const mat4& model,float speed=0.f,float cycle=0.f) {
            DrawData d{model,{mirror,float(a),speed,cycle}};push(d);
            const auto& range=draws[a];
            vkCmdDrawIndexed(cmd,range.count,1,range.first,0,0);
        };
        const auto& other=v.match.players[1-v.seat];
        if(other.active&&v.showRemote) {
            auto model=glm::rotate(moveTo(xyz(other.feet)),-other.yaw,vec3(0,1,0));
            if(other.crouched) model=glm::scale(model,vec3(1,.67f,1));
            draw(other.role==Role::Cyborg?CyborgBody:AlienBody,model,v.remoteSpeed,v.stride);
        }
        for(std::size_t i=0;i<v.match.pickupOwner.size();i++){
            if(v.match.pickupOwner[i]>=0) continue;
            auto p=xyz(pickups[i]);
            p.y=std::max(p.y,v.match.water-.075f+.025f*std::sin(v.seconds*2.9f+float(i)));
            draw(Supply,glm::rotate(moveTo(p),float(i)*.9f+.26f,vec3(0,1,0)));
        }
        for(const auto& p:v.match.players) if(p.deployed) draw(Cover,moveTo(xyz(p.shelter)));
        if(v.match.phase==Phase::Prepare || v.match.phase==Phase::Waiting) {
            // The last three warning chimes precede the gate folding into the deck.
            const float t=v.match.phase==Phase::Waiting?1.f:glm::smoothstep(0.f,.52f,v.match.remaining*dt);
            auto arm=[&](float x,float w,float h) {
                draw(Barrier,glm::scale(moveTo({x,h,-2.f}),vec3(w/5.7f,std::max(t,.002f),1)));
            };
            arm(-13,4,0);arm(-7.92f,5.78f,0);arm(-2.5f,5.02f,0);arm(1.87f,3.74f,0);
            arm(7.52f,5.27f,0);arm(12.6f,3.41f,0);arm(18,6,0);
            arm(1.73f,5.74f,3.6f);
        }
        draw(Station,mat4(1));
        if(pass!=Sun) {pipeline(Sky);vkCmdDraw(cmd,3,1,0,0);}
    };
    beginPass(cmd,slot.shadow.extent,&slot.shadow);
    geometry(Sun);
    vkCmdEndRendering(cmd);
    changeImage(cmd,slot.shadow.image,depthAspect,depthTarget,sampleTarget);
    changeImage(cmd,slot.reflection.image,colorAspect,discard,colorTarget);
    beginPass(cmd,slot.mirrorDepth.extent,&slot.mirrorDepth,slot.reflection.view);
    geometry(Reflected);
    vkCmdEndRendering(cmd);
    changeImage(cmd,slot.reflection.image,colorAspect,colorTarget,sampleTarget);
    changeImage(cmd,slot.sceneColor.image,colorAspect,discard,colorTarget);
    beginPass(cmd,size,&slot.depth,slot.sceneColor.view);
    geometry(Terrain);
    pipeline(Water);vkCmdDraw(cmd,6,1,0,0);
    pipeline(Rain);vkCmdDraw(cmd,6*3700,1,0,0);
    vkCmdEndRendering(cmd);
    changeImage(cmd,slot.sceneColor.image,colorAspect,colorTarget,sampleTarget);
    changeImage(cmd,slot.depth.image,depthAspect,depthTarget,sampleTarget);
    changeImage(cmd,target.image,colorAspect,discard,colorTarget);
    beginPass(cmd,size,nullptr,target.view);
    pipeline(Resolve);vkCmdDraw(cmd,3,1,0,0);
    if(!overlay.empty()){
        pipeline(Hud);
        vkCmdBindVertexBuffers(cmd,0,1,&slot.overlay.buffer,&offset);
        vkCmdDraw(cmd,uint32_t(overlay.size()),1,0,0);
    }
    vkCmdEndRendering(cmd);
    if(capture) {
        if(!slot.readback.buffer) slot.readback=buffer(VkDeviceSize(size.width)*size.height*4,VK_BUFFER_USAGE_TRANSFER_DST_BIT,true);
        changeImage(cmd,target.image,colorAspect,colorTarget,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
        VkBufferImageCopy region{};
        region.imageExtent={size.width,size.height,1};
        region.imageSubresource={colorAspect,0,0,1};
        vkCmdCopyImageToBuffer(cmd,target.image,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,slot.readback.buffer,1,&region);
    }
    changeImage(cmd,target.image,colorAspect,capture?VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL:colorTarget,
                VK_IMAGE_LAYOUT_PRESENT_SRC_KHR);
    check(vkEndCommandBuffer(cmd),"End frame");
}
void Renderer::Impl::saveFrame(FrameSlot& slot,const std::filesystem::path& path) {
    check(vkWaitForFences(device,1,&slot.fence,VK_TRUE,UINT64_MAX),"Wait for screenshot");
    auto bytes=static_cast<std::uint8_t*>(slot.readback.host);
    if(format==VK_FORMAT_B8G8R8A8_UNORM)
        for(std::size_t i=0;i<slot.readback.size;i+=4) std::swap(bytes[i],bytes[i+2]);
    if(path.has_parent_path()) std::filesystem::create_directories(path.parent_path());
    if(!stbi_write_png(path.string().c_str(),int(size.width),int(size.height),4,bytes,int(size.width)*4))
        throw std::runtime_error("Could not save screenshot");
    std::cout<<"Captured "<<path.string()<<std::endl;
}
bool Renderer::Impl::frame(const View& v,const std::filesystem::path& path) {
    if(changed&&!rebuild()) return false;
    auto& s=slots[cursor];
    check(vkWaitForFences(device,1,&s.fence,VK_TRUE,UINT64_MAX),"Frame fence");
    std::uint32_t imageIndex=0;
    auto result=vkAcquireNextImageKHR(device,chain,UINT64_MAX,s.available,VK_NULL_HANDLE,&imageIndex);
    if(result==VK_ERROR_OUT_OF_DATE_KHR){changed=true;return false;}
    if(result==VK_SUBOPTIMAL_KHR) changed=true;
    else check(result,"Acquire swapchain image");
    auto& target=images[imageIndex];
    check(vkResetCommandPool(device,s.pool,0),"Reset frame pool");
    record(s,target,v,!path.empty());
    check(vkResetFences(device,1,&s.fence),"Reset frame fence");
    VkPipelineStageFlags wait=VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    VkSubmitInfo submit{VK_STRUCTURE_TYPE_SUBMIT_INFO};
    submit.waitSemaphoreCount=1;submit.pWaitSemaphores=&s.available;submit.pWaitDstStageMask=&wait;
    submit.commandBufferCount=1;submit.pCommandBuffers=&s.cmd;
    submit.signalSemaphoreCount=1;submit.pSignalSemaphores=&target.ready;
    check(vkQueueSubmit(queue,1,&submit,s.fence),"Queue frame");
    VkPresentInfoKHR p{VK_STRUCTURE_TYPE_PRESENT_INFO_KHR};
    p.waitSemaphoreCount=1;p.pWaitSemaphores=&target.ready;p.swapchainCount=1;
    p.pSwapchains=&chain;p.pImageIndices=&imageIndex;
    result=vkQueuePresentKHR(queue,&p);
    if(result==VK_ERROR_OUT_OF_DATE_KHR || result==VK_SUBOPTIMAL_KHR) changed=true;
    else check(result,"Present frame");
    if(!path.empty()) saveFrame(s,path);
    cursor=(cursor+1)%slots.size();
    return true;
}
Renderer::Renderer(SDL_Window* window,const std::filesystem::path& data,const Scene& scene,const World& world,bool vsync)
:impl(std::make_unique<Impl>()) {
    impl->pickups=world.pickups;
    impl->init(window,data,scene,vsync);
}
Renderer::~Renderer()=default;
void Renderer::resize(){
    int width=0,height=0;
    SDL_GetWindowSizeInPixels(impl->window,&width,&height);
    if(width!=int(impl->size.width)||height!=int(impl->size.height))impl->changed=true;
}
bool Renderer::present(const View& view,const std::filesystem::path& path){return impl->frame(view,path);}
std::string Renderer::deviceName() const {return impl->properties.deviceName;}
} // namespace undertow
