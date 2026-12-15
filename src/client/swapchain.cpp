#include "device.hpp"
#include "telemetry.hpp"
#include <algorithm>
#include <limits>
#include <iostream>

namespace undertow {
void Renderer::Impl::initDescriptors() {
    auto makeSampler=[&](VkFilter filter,VkSamplerAddressMode mode,VkSampler& dst) {
        VkSamplerCreateInfo s{VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO};
        s.addressModeU=s.addressModeV=s.addressModeW=mode;
        s.minFilter=s.magFilter=filter;
        s.mipmapMode=filter==VK_FILTER_LINEAR?VK_SAMPLER_MIPMAP_MODE_LINEAR:VK_SAMPLER_MIPMAP_MODE_NEAREST;
        if(mode==VK_SAMPLER_ADDRESS_MODE_REPEAT) {
            s.maxLod=VK_LOD_CLAMP_NONE;
            s.anisotropyEnable=anisotropic;
            s.maxAnisotropy=std::min(8.f,properties.limits.maxSamplerAnisotropy);
        }
        check(vkCreateSampler(device,&s,nullptr,&dst),"Create sampler");
    };
    makeSampler(VK_FILTER_LINEAR,VK_SAMPLER_ADDRESS_MODE_REPEAT,repeat);
    makeSampler(VK_FILTER_LINEAR,VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,clamp);
    makeSampler(VK_FILTER_NEAREST,VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,nearest);
    std::array<VkDescriptorSetLayoutBinding,22> bindings{};
    bindings[0]={0,VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,1,VK_SHADER_STAGE_VERTEX_BIT|VK_SHADER_STAGE_FRAGMENT_BIT,nullptr};
    for(uint32_t n=1;n<bindings.size();n++)
        bindings[n]={n,n<5||n>=8?VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE:VK_DESCRIPTOR_TYPE_SAMPLER,1,VK_SHADER_STAGE_FRAGMENT_BIT,nullptr};
    // The tidal mesh and its pixel normals sample the same depth field.
    for(int i:{6,17})bindings[i].stageFlags|=VK_SHADER_STAGE_VERTEX_BIT;
    for(uint32_t n:{20u,21u})
        bindings[n]={n,VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,1,VK_SHADER_STAGE_VERTEX_BIT,nullptr};
    VkDescriptorSetLayoutCreateInfo ds{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
    ds.bindingCount=static_cast<uint32_t>(bindings.size());ds.pBindings=bindings.data();
    check(vkCreateDescriptorSetLayout(device,&ds,nullptr,&setLayout),"Create descriptor layout");
    VkPushConstantRange range{VK_SHADER_STAGE_VERTEX_BIT|VK_SHADER_STAGE_FRAGMENT_BIT,0,sizeof(DrawData)};
    VkPipelineLayoutCreateInfo pc{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
    pc.setLayoutCount=1;pc.pSetLayouts=&setLayout;pc.pushConstantRangeCount=1;pc.pPushConstantRanges=&range;
    check(vkCreatePipelineLayout(device,&pc,nullptr,&layout),"Pipeline layout");
    constexpr uint32_t count=2;
    VkDescriptorPoolSize counts[]={{VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,count},{VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE,count*16},
                                   {VK_DESCRIPTOR_TYPE_SAMPLER,count*3},{VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,count*2}};
    VkDescriptorPoolCreateInfo dp{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};
    dp.maxSets=count;dp.poolSizeCount=4;dp.pPoolSizes=counts;
    check(vkCreateDescriptorPool(device,&dp,nullptr,&descriptorPool),"Descriptor pool");
    VkPipelineCacheCreateInfo ci{VK_STRUCTURE_TYPE_PIPELINE_CACHE_CREATE_INFO};
    check(vkCreatePipelineCache(device,&ci,nullptr,&cache),"Pipeline cache");
}
void Renderer::Impl::initSlots() {
    fixedSun=image({sunSize.width/2,sunSize.height},depthFormat,
                   VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT|VK_IMAGE_USAGE_TRANSFER_SRC_BIT);
    for(auto& frame:slots) {
        VkCommandPoolCreateInfo pc{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};
        pc.queueFamilyIndex=family;pc.flags=VK_COMMAND_POOL_CREATE_TRANSIENT_BIT;
        check(vkCreateCommandPool(device,&pc,nullptr,&frame.pool),"Frame pool");
        VkCommandBufferAllocateInfo ca{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
        ca.commandPool=frame.pool;ca.commandBufferCount=1;ca.level=VK_COMMAND_BUFFER_LEVEL_PRIMARY;
        check(vkAllocateCommandBuffers(device,&ca,&frame.cmd),"Frame command buffer");
        VkFenceCreateInfo fc{VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};fc.flags=VK_FENCE_CREATE_SIGNALED_BIT;
        check(vkCreateFence(device,&fc,nullptr,&frame.fence),"Frame fence");
        VkSemaphoreCreateInfo sc{VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
        if(window)check(vkCreateSemaphore(device,&sc,nullptr,&frame.available),"Acquire semaphore");
        VkDescriptorSetAllocateInfo da{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
        da.descriptorPool=descriptorPool;da.descriptorSetCount=1;da.pSetLayouts=&setLayout;
        check(vkAllocateDescriptorSets(device,&da,&frame.descriptor),"Descriptor set");
        frame.constants=buffer(sizeof(FrameData),VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT,true);
        frame.forest=buffer((footing.land?woodland::capacity:1)*sizeof(woodland::Planted),
                            VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,true);
        if(multiDraw)frame.batches=buffer(8192*sizeof(VkDrawIndexedIndirectCommand),
                                          VK_BUFFER_USAGE_INDIRECT_BUFFER_BIT,true);
        frame.overlay=buffer(maxUiVertices*sizeof(UiVertex),VK_BUFFER_USAGE_VERTEX_BUFFER_BIT,true);
        frame.shadow=image(sunSize,depthFormat,VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT|
                           VK_IMAGE_USAGE_SAMPLED_BIT|VK_IMAGE_USAGE_TRANSFER_DST_BIT);
    }
}
void Renderer::Impl::writeDescriptors(FrameSlot& slot) {
    const VkDescriptorBufferInfo ubo{slot.constants.buffer,0,sizeof(FrameData)};
    const VkImageView views[]={slot.shadow.view,slot.reflection.view,noise.view,atlas.view,
                               slot.sceneColor.view,slot.depth.view,albedo.view,detail.view,horizon.view,
                               slot.bed.view,slot.bedDepth.view,slots[&slot==&slots[0]?1:0].history.view,slot.history.view,shore.view,lampData.view,skyField.view};
    const VkSampler samplers[]={repeat,clamp,nearest};
    VkDescriptorImageInfo ii[std::size(views)+std::size(samplers)]{};
    const VkDescriptorBufferInfo storage[]={{slot.forest.buffer,0,slot.forest.size},{grips.buffer,0,grips.size}};
    VkWriteDescriptorSet writes[std::size(ii)+1+std::size(storage)]{};
    for(std::uint32_t i=0;i<std::size(writes);i++) {
        auto& w=writes[i];w.sType=VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        w.dstSet=slot.descriptor;w.dstBinding=i;w.descriptorCount=1;
        if(i==0) {w.descriptorType=VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;w.pBufferInfo=&ubo;}
        else if(i>=20) {w.descriptorType=VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;w.pBufferInfo=&storage[i-20];}
        else {
            auto& desc=ii[i-1];
            if(i<5||i>=8) {
                w.descriptorType=VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE;desc.imageView=views[i<5?i-1:i-4];
                desc.imageLayout=VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
            } else {w.descriptorType=VK_DESCRIPTOR_TYPE_SAMPLER;desc.sampler=samplers[i-5];}
            w.pImageInfo=&desc;
        }
    }
    vkUpdateDescriptorSets(device,uint32_t(std::size(writes)),writes,0,nullptr);
}
void Renderer::Impl::releaseChain() {
    for(auto& slot:slots) {
        destroy(slot.depth);destroy(slot.reflection);destroy(slot.mirrorDepth);destroy(slot.readback);
        destroy(slot.history);
        destroy(slot.sceneColor);destroy(slot.bed);destroy(slot.bedDepth);
    }
    for(auto& i:images) {
        if(i.memory)destroy(i); // Offscreen colour attachment owned by this renderer.
        else if(i.view)vkDestroyImageView(device,i.view,nullptr);
        if(i.ready) vkDestroySemaphore(device,i.ready,nullptr);
    }
    images.clear();
    if(chain) vkDestroySwapchainKHR(device,chain,nullptr);
    chain={};
}

#ifndef UNDERTOW_NO_WINDOW
bool Renderer::Impl::rebuildSurface() {
    int width=0,height=0;
    SDL_GetWindowSizeInPixels(window,&width,&height);
    if(width<=0 || height<=0 || (SDL_GetWindowFlags(window)&SDL_WINDOW_MINIMIZED)) return false;
    VkSurfaceCapabilitiesKHR caps;
    check(vkGetPhysicalDeviceSurfaceCapabilitiesKHR(physical,surface,&caps),"Surface capabilities");
    size=caps.currentExtent;
    if(size.width==UINT32_MAX){
        size={std::clamp(uint32_t(width),caps.minImageExtent.width,caps.maxImageExtent.width),
              std::clamp(uint32_t(height),caps.minImageExtent.height,caps.maxImageExtent.height)};
    }
    if(!size.width || !size.height) return false;
    check(vkDeviceWaitIdle(device),"Refresh swapchain");
    releaseChain();
    std::uint32_t count=0;
    check(vkGetPhysicalDeviceSurfaceFormatsKHR(physical,surface,&count,nullptr),"Surface formats");
    std::vector<VkSurfaceFormatKHR> formats(count);
    check(vkGetPhysicalDeviceSurfaceFormatsKHR(physical,surface,&count,formats.data()),"Read formats");
    auto selected=std::find_if(formats.begin(),formats.end(),[](const auto& fmt) {
        return (fmt.format==VK_FORMAT_B8G8R8A8_UNORM || fmt.format==VK_FORMAT_R8G8B8A8_UNORM)
            && fmt.colorSpace==VK_COLOR_SPACE_SRGB_NONLINEAR_KHR;
    });
    if(selected==formats.end()) throw std::runtime_error("The window requires an SDR 8-bit UNORM presentation mode");
    format=selected->format;
    check(vkGetPhysicalDeviceSurfacePresentModesKHR(physical,surface,&count,nullptr),"Present modes");
    std::vector<VkPresentModeKHR> presentModes(count);
    check(vkGetPhysicalDeviceSurfacePresentModesKHR(physical,surface,&count,presentModes.data()),"Read present modes");
    auto has=[&](VkPresentModeKHR m){return std::find(presentModes.begin(),presentModes.end(),m)!=presentModes.end();};
    // Keep only the latest waiting frame when the display supports it.
    // FIFO remains the tear-free fallback. Immediate requires explicit opt-in.
    auto present=VK_PRESENT_MODE_FIFO_KHR;
    if(!vsync && has(VK_PRESENT_MODE_IMMEDIATE_KHR))present=VK_PRESENT_MODE_IMMEDIATE_KHR;
    else if(has(VK_PRESENT_MODE_MAILBOX_KHR))present=VK_PRESENT_MODE_MAILBOX_KHR;
    VkSwapchainCreateInfoKHR ci{VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR};
    ci.surface=surface;ci.minImageCount=std::max(3u,caps.minImageCount);
    if(caps.maxImageCount) ci.minImageCount=std::min(ci.minImageCount,caps.maxImageCount);
    ci.imageFormat=format;ci.imageColorSpace=selected->colorSpace;ci.imageExtent=size;
    ci.imageArrayLayers=1;ci.imageUsage=VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT|VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
    if((caps.supportedUsageFlags&ci.imageUsage)!=ci.imageUsage) throw std::runtime_error("This surface cannot be captured");
    ci.imageSharingMode=VK_SHARING_MODE_EXCLUSIVE;ci.preTransform=caps.currentTransform;
    ci.compositeAlpha=VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;ci.presentMode=present;ci.clipped=VK_TRUE;
    check(vkCreateSwapchainKHR(device,&ci,nullptr,&chain),"Create swapchain");
    check(vkGetSwapchainImagesKHR(device,chain,&count,nullptr),"Swapchain size");
    std::vector<VkImage> handles(count);
    check(vkGetSwapchainImagesKHR(device,chain,&count,handles.data()),"Read swapchain");
    images.resize(count);
    for (std::size_t j=0;j<count;j++) {
        auto& img=images[j];img.image=handles[j];img.view=imageView(img.image,format);
        VkSemaphoreCreateInfo s{VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
        check(vkCreateSemaphore(device,&s,nullptr,&img.ready),"Present semaphore");
    }
    const char* name=present==VK_PRESENT_MODE_FIFO_KHR?"FIFO":
                     present==VK_PRESENT_MODE_MAILBOX_KHR?"mailbox":"immediate";
    if(report)report->presentMode=name;
    std::cout<<"Surface "<<size.width<<" x "<<size.height<<" / "<<images.size()<<" buffers, "<<name<<std::endl;
    return true;
}
#endif

bool Renderer::Impl::rebuild() {
    const auto prev=format;
#ifndef UNDERTOW_NO_WINDOW
    if(window) {
        if(!rebuildSurface())return false;
    } else
#endif
    {
        // A fixed-size colour target per frame slot. Its fence guarantees
        // the previous use is complete before discard, just like depth.
        format=VK_FORMAT_R8G8B8A8_UNORM;
        images.resize(slots.size());
        for(auto& target:images)
            static_cast<Image&>(target)=image(size,format,VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT|VK_IMAGE_USAGE_TRANSFER_SRC_BIT);
        std::cout<<"Offscreen "<<size.width<<" x "<<size.height<<std::endl;
    }
    // The upper two thirds hold the water/quay reflection at half size.
    // A quarter-size deck view uses the lower left. Align to whole texels.
    const VkExtent2D mirror{2*((size.width+3)/4),3*((size.height+3)/4)};
    for(auto& slot:slots) {
        constexpr auto readable=VK_IMAGE_USAGE_TRANSFER_SRC_BIT|VK_IMAGE_USAGE_SAMPLED_BIT;
        constexpr auto snapshot=VK_IMAGE_USAGE_TRANSFER_DST_BIT|VK_IMAGE_USAGE_SAMPLED_BIT;
        slot.bed=image(size,hdrFormat,snapshot);
        slot.bedDepth=image(size,depthFormat,snapshot);
        slot.depth=image(size,depthFormat,VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT|readable);
        slot.sceneColor=image(size,hdrFormat,VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT|readable);
        slot.reflection=image(mirror,hdrFormat,VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT|VK_IMAGE_USAGE_SAMPLED_BIT);
        slot.mirrorDepth=image(mirror,depthFormat,VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT);
        slot.history=image(size,hdrFormat,VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT|VK_IMAGE_USAGE_SAMPLED_BIT);
    }
    for(auto& slot:slots)writeDescriptors(slot);
    historyValid=false;
    if(prev!=format || !pipes[Terrain]) makePipelines();
    changed=false;return true;
}
Renderer::Impl::~Impl() {
    if(device) {
        vkDeviceWaitIdle(device);
        releaseChain();
        for(auto pipe:pipes) if(pipe) vkDestroyPipeline(device,pipe,nullptr);
        for(auto& slot:slots) {
            destroy(slot.forest);destroy(slot.constants);destroy(slot.overlay);destroy(slot.batches);destroy(slot.shadow);
            if(slot.timestamps)vkDestroyQueryPool(device,slot.timestamps,nullptr);
            if(slot.fence) vkDestroyFence(device,slot.fence,nullptr);
            if(slot.available) vkDestroySemaphore(device,slot.available,nullptr);
            if(slot.pool) vkDestroyCommandPool(device,slot.pool,nullptr);
        }
        if(immediatePool) vkDestroyCommandPool(device,immediatePool,nullptr);
        if(cache) vkDestroyPipelineCache(device,cache,nullptr);
        if(descriptorPool) vkDestroyDescriptorPool(device,descriptorPool,nullptr);
        if(layout) vkDestroyPipelineLayout(device,layout,nullptr);
        if(setLayout) vkDestroyDescriptorSetLayout(device,setLayout,nullptr);
        for(auto s:{repeat,clamp,nearest}) if(s) vkDestroySampler(device,s,nullptr);
        destroy(fixedSun);destroy(albedo);destroy(detail);destroy(horizon);destroy(shore);destroy(lampData);destroy(skyField);
        destroy(noise);destroy(atlas);destroy(vertices);destroy(indices);destroy(grips);
        vkDestroyDevice(device,nullptr);
    }
#ifndef UNDERTOW_NO_WINDOW
    if(surface) SDL_Vulkan_DestroySurface(instance,surface,nullptr);
#endif
    if(instance) vkDestroyInstance(instance,nullptr);
}
} // namespace undertow
