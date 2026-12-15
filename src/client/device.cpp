#include "device.hpp"
#include "lamp_field.hpp"
#include <algorithm>
#include <cstring>
#include <iostream>
#include <limits>
#include <random>
#include <fstream>
#include <bit>
#include "undertow/surfaces.hpp"

namespace undertow {
namespace {
struct Access {VkPipelineStageFlags2 stage; VkAccessFlags2 access;};
Access dependency(VkImageLayout layout) {
    switch(layout) {
    case VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL:
        return {VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
                VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT|VK_ACCESS_2_COLOR_ATTACHMENT_READ_BIT};
    case VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL:
        return {VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT|VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT,
                VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT|VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_READ_BIT};
    case VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL:
        return {VK_PIPELINE_STAGE_2_VERTEX_SHADER_BIT|VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT,
                VK_ACCESS_2_SHADER_SAMPLED_READ_BIT};
    case VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL:
        return {VK_PIPELINE_STAGE_2_TRANSFER_BIT,VK_ACCESS_2_TRANSFER_READ_BIT};
    case VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL:
        return {VK_PIPELINE_STAGE_2_TRANSFER_BIT,VK_ACCESS_2_TRANSFER_WRITE_BIT};
    case VK_IMAGE_LAYOUT_PRESENT_SRC_KHR:
    case VK_IMAGE_LAYOUT_UNDEFINED: return {VK_PIPELINE_STAGE_2_NONE,0};
    default: throw std::runtime_error("Unexpected image transition");
    }
}
}
void changeImage(VkCommandBuffer cmd,VkImage image,VkImageAspectFlags aspect,VkImageLayout before,VkImageLayout after) {
    const auto src=dependency(before),dst=dependency(after);
    VkImageMemoryBarrier2 barrier{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2};
    barrier.srcStageMask=src.stage;barrier.srcAccessMask=src.access;
    barrier.dstStageMask=dst.stage;barrier.dstAccessMask=dst.access;
    barrier.oldLayout=before;barrier.newLayout=after;
    barrier.srcQueueFamilyIndex=barrier.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED;
    barrier.image=image;barrier.subresourceRange={aspect,0,1,0,1};
    VkDependencyInfo info{VK_STRUCTURE_TYPE_DEPENDENCY_INFO};
    info.imageMemoryBarrierCount=1;info.pImageMemoryBarriers=&barrier;
    vkCmdPipelineBarrier2(cmd,&info);
}

void Renderer::Impl::initDevice() {
    check(volkInitialize(),"Vulkan loader");
    if (volkGetInstanceVersion()<VK_API_VERSION_1_3)
        throw std::runtime_error("Undertow needs a Vulkan 1.3 driver");
    std::uint32_t extCount{};
    const char* const* ext=nullptr;
#ifndef UNDERTOW_NO_WINDOW
    if(window) {
        ext=SDL_Vulkan_GetInstanceExtensions(&extCount);
        if(!ext)throw std::runtime_error(SDL_GetError());
    }
#endif
    VkApplicationInfo app{VK_STRUCTURE_TYPE_APPLICATION_INFO};
    app.pApplicationName="Hunters Wake";app.pEngineName="Undertow";
    app.apiVersion=VK_API_VERSION_1_3;app.applicationVersion=app.engineVersion=VK_MAKE_VERSION(0,1,0);
    VkInstanceCreateInfo ic{VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO};
    ic.pApplicationInfo=&app;ic.enabledExtensionCount=extCount;ic.ppEnabledExtensionNames=ext;
    check(vkCreateInstance(&ic,nullptr,&instance),"vkCreateInstance");
    volkLoadInstance(instance);
#ifndef UNDERTOW_NO_WINDOW
    if(window&&!SDL_Vulkan_CreateSurface(window,instance,nullptr,&surface))
        throw std::runtime_error(SDL_GetError());
#endif
    std::uint32_t n{};
    check(vkEnumeratePhysicalDevices(instance,&n,nullptr),"Enumerate GPUs");
    std::vector<VkPhysicalDevice> gpus(n);
    check(vkEnumeratePhysicalDevices(instance,&n,gpus.data()),"Read GPUs");
    int best=-1;
    for(auto gpu:gpus) {
        VkPhysicalDeviceProperties props;
        vkGetPhysicalDeviceProperties(gpu,&props);
        if(props.apiVersion<VK_API_VERSION_1_3) continue;
        VkPhysicalDeviceVulkan13Features f13{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES};
        VkPhysicalDeviceFeatures2 features{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2};
        features.pNext=&f13;
        vkGetPhysicalDeviceFeatures2(gpu,&features);
        if (!f13.dynamicRendering || !f13.synchronization2) continue;
        VkFormatProperties depthProps{};
        vkGetPhysicalDeviceFormatProperties(gpu,depthFormat,&depthProps);
        const auto need=VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT|VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT;
        if((depthProps.optimalTilingFeatures&need)!=need) continue;
        uint32_t families{};
        vkGetPhysicalDeviceQueueFamilyProperties(gpu,&families,nullptr);
        std::vector<VkQueueFamilyProperties> queues(families);
        vkGetPhysicalDeviceQueueFamilyProperties(gpu,&families,queues.data());
        for(std::uint32_t i=0;i<families;i++) {
            VkBool32 present=VK_TRUE;
            if(surface)check(vkGetPhysicalDeviceSurfaceSupportKHR(gpu,i,surface,&present),"Present capability");
            if(!present || !(queues[i].queueFlags&VK_QUEUE_GRAPHICS_BIT)) continue;
            int score=props.deviceType==VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU?3:
                props.deviceType==VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU?2:1;
            if(score>best) {best=score;physical=gpu;properties=props;family=i;
                timestampBits=queues[i].timestampValidBits;}
        }
    }
    if(!physical) throw std::runtime_error("No compatible Vulkan 1.3 graphics device found");
    vkGetPhysicalDeviceMemoryProperties(physical,&memoryProperties);
    float priority=1;
    VkDeviceQueueCreateInfo q{VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO};
    q.queueFamilyIndex=family;q.queueCount=1;q.pQueuePriorities=&priority;
    VkPhysicalDeviceVulkan13Features f13{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES};
    f13.synchronization2=VK_TRUE;f13.dynamicRendering=VK_TRUE;
    VkDeviceCreateInfo dc{VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO};
    const char* extensions[]={VK_KHR_SWAPCHAIN_EXTENSION_NAME};
    VkPhysicalDeviceFeatures available{},enabled{};
    vkGetPhysicalDeviceFeatures(physical,&available);
    enabled.samplerAnisotropy=available.samplerAnisotropy;
    anisotropic=enabled.samplerAnisotropy!=0;
    enabled.multiDrawIndirect=available.multiDrawIndirect;
    multiDraw=enabled.multiDrawIndirect!=0;
    enabled.shaderClipDistance=available.shaderClipDistance;
    clipWater=enabled.shaderClipDistance!=0;
    dc.pEnabledFeatures=&enabled;
    dc.pNext=&f13;dc.pQueueCreateInfos=&q;dc.queueCreateInfoCount=1;
    if(surface){dc.enabledExtensionCount=1;dc.ppEnabledExtensionNames=extensions;}
    check(vkCreateDevice(physical,&dc,nullptr,&device),"vkCreateDevice");
    volkLoadDevice(device);
    vkGetDeviceQueue(device,family,0,&queue);
    std::cout<<"Undertow / Vulkan "<<VK_VERSION_MAJOR(properties.apiVersion)<<"."
             <<VK_VERSION_MINOR(properties.apiVersion)<<" / "<<properties.deviceName<<std::endl;
    VkCommandPoolCreateInfo pc{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};
    pc.queueFamilyIndex=family;pc.flags=VK_COMMAND_POOL_CREATE_TRANSIENT_BIT;
    check(vkCreateCommandPool(device,&pc,nullptr,&immediatePool),"Upload pool");
}

std::uint32_t Renderer::Impl::memoryType(std::uint32_t mask,VkMemoryPropertyFlags flags) const {
    for(std::uint32_t i=0;i<memoryProperties.memoryTypeCount;i++) {
        if ((mask&(1u<<i)) && (memoryProperties.memoryTypes[i].propertyFlags&flags)==flags)
            return i;
    }
    throw std::runtime_error("Compatible Vulkan memory unavailable");
}
void Renderer::Impl::destroy(Buffer& b) {
    if(b.host) vkUnmapMemory(device,b.memory);
    if(b.buffer) vkDestroyBuffer(device,b.buffer,nullptr);
    if(b.memory) vkFreeMemory(device,b.memory,nullptr);
    b={};
}
void Renderer::Impl::destroy(Image& i) {
    if(i.view) vkDestroyImageView(device,i.view,nullptr);
    if(i.image) vkDestroyImage(device,i.image,nullptr);
    if(i.memory) vkFreeMemory(device,i.memory,nullptr);
    i={};
}
Buffer Renderer::Impl::buffer(VkDeviceSize bytes,VkBufferUsageFlags usage,bool mapped) {
    Buffer b{};b.size=bytes;
    VkBufferCreateInfo info{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};info.size=bytes;info.usage=usage;
    check(vkCreateBuffer(device,&info,nullptr,&b.buffer),"Buffer creation");
    try {
        VkMemoryRequirements r;vkGetBufferMemoryRequirements(device,b.buffer,&r);
        VkMemoryAllocateInfo alloc{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
        alloc.allocationSize=r.size;
        alloc.memoryTypeIndex=memoryType(r.memoryTypeBits,mapped?
            (VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT|VK_MEMORY_PROPERTY_HOST_COHERENT_BIT):VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
        // Upload memory is often write-combined. Use cacheable host memory
        // for readback when available, keeping the coherent fallback above.
        if(mapped && usage==VK_BUFFER_USAGE_TRANSFER_DST_BIT) {
            constexpr auto required=VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT|VK_MEMORY_PROPERTY_HOST_COHERENT_BIT|
                                    VK_MEMORY_PROPERTY_HOST_CACHED_BIT;
            for(std::uint32_t i=0;i<memoryProperties.memoryTypeCount;++i) {
                if((r.memoryTypeBits&(1u<<i)) && (memoryProperties.memoryTypes[i].propertyFlags&required)==required){
                    alloc.memoryTypeIndex=i;break;
                }
            }
        }
        check(vkAllocateMemory(device,&alloc,nullptr,&b.memory),"Buffer memory");
        check(vkBindBufferMemory(device,b.buffer,b.memory,0),"Bind buffer");
        if(mapped) check(vkMapMemory(device,b.memory,0,bytes,0,&b.host),"Map buffer");
    } catch(...) {destroy(b);throw;}
    return b;
}
VkImageView Renderer::Impl::imageView(VkImage handle,VkFormat fmt,unsigned mips,unsigned layers) {
    VkImageViewCreateInfo view{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
    view.image=handle;view.viewType=layers>1?VK_IMAGE_VIEW_TYPE_2D_ARRAY:VK_IMAGE_VIEW_TYPE_2D;view.format=fmt;
    const VkImageAspectFlags aspect=fmt==depthFormat?VK_IMAGE_ASPECT_DEPTH_BIT:VK_IMAGE_ASPECT_COLOR_BIT;
    view.subresourceRange={aspect,0,mips,0,layers};
    VkImageView result{};
    check(vkCreateImageView(device,&view,nullptr,&result),"Image view");
    return result;
}
Image Renderer::Impl::image(VkExtent2D size,VkFormat fmt,VkImageUsageFlags usage,unsigned mips,unsigned layers) {
    Image i{}; i.extent=size;i.format=fmt;
    VkImageCreateInfo desc{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
    desc.imageType=VK_IMAGE_TYPE_2D;desc.extent={size.width,size.height,1};
    desc.mipLevels=mips;desc.arrayLayers=layers;desc.format=fmt;desc.samples=VK_SAMPLE_COUNT_1_BIT;
    desc.tiling=VK_IMAGE_TILING_OPTIMAL;desc.usage=usage;
    check(vkCreateImage(device,&desc,nullptr,&i.image),"Image creation");
    try {
        VkMemoryRequirements r;vkGetImageMemoryRequirements(device,i.image,&r);
        VkMemoryAllocateInfo alloc{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
        alloc.allocationSize=r.size;
        alloc.memoryTypeIndex=memoryType(r.memoryTypeBits,VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
        check(vkAllocateMemory(device,&alloc,nullptr,&i.memory),"Image memory");
        check(vkBindImageMemory(device,i.image,i.memory,0),"Bind image");
        i.view=imageView(i.image,fmt,mips,layers);
    } catch(...) {destroy(i);throw;}
    return i;
}
VkCommandBuffer Renderer::Impl::beginUpload() {
    VkCommandBufferAllocateInfo a{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
    a.commandPool=immediatePool;a.level=VK_COMMAND_BUFFER_LEVEL_PRIMARY;a.commandBufferCount=1;
    VkCommandBuffer c{};
    check(vkAllocateCommandBuffers(device,&a,&c),"Upload commands");
    VkCommandBufferBeginInfo b{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
    b.flags=VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    check(vkBeginCommandBuffer(c,&b),"Begin upload");
    return c;
}
void Renderer::Impl::finishUpload(VkCommandBuffer cmd) {
    check(vkEndCommandBuffer(cmd),"End upload");
    VkSubmitInfo s{VK_STRUCTURE_TYPE_SUBMIT_INFO};s.commandBufferCount=1;s.pCommandBuffers=&cmd;
    check(vkQueueSubmit(queue,1,&s,VK_NULL_HANDLE),"Submit upload");
    check(vkQueueWaitIdle(queue),"Upload completion");
    vkFreeCommandBuffers(device,immediatePool,1,&cmd);
}
Buffer Renderer::Impl::upload(std::span<const std::byte> data,VkBufferUsageFlags usage) {
    Buffer s=buffer(data.size_bytes(),VK_BUFFER_USAGE_TRANSFER_SRC_BIT,true),out{};
    try {
        std::memcpy(s.host,data.data(),data.size_bytes());
        out=buffer(s.size,VK_BUFFER_USAGE_TRANSFER_DST_BIT|usage,false);
        auto cmd=beginUpload();
        VkBufferCopy region{0,0,s.size};
        vkCmdCopyBuffer(cmd,s.buffer,out.buffer,1,&region);
        VkMemoryBarrier2 memory{VK_STRUCTURE_TYPE_MEMORY_BARRIER_2};
        memory.srcStageMask=VK_PIPELINE_STAGE_2_COPY_BIT;
        memory.srcAccessMask=VK_ACCESS_2_TRANSFER_WRITE_BIT;
        memory.dstStageMask=VK_PIPELINE_STAGE_2_VERTEX_INPUT_BIT;
        memory.dstAccessMask=VK_ACCESS_2_VERTEX_ATTRIBUTE_READ_BIT|VK_ACCESS_2_INDEX_READ_BIT;
        if(usage&VK_BUFFER_USAGE_STORAGE_BUFFER_BIT) {
            memory.dstStageMask=VK_PIPELINE_STAGE_2_VERTEX_SHADER_BIT;
            memory.dstAccessMask=VK_ACCESS_2_SHADER_STORAGE_READ_BIT;
        }
        VkDependencyInfo dep{VK_STRUCTURE_TYPE_DEPENDENCY_INFO};
        dep.memoryBarrierCount=1;dep.pMemoryBarriers=&memory;
        vkCmdPipelineBarrier2(cmd,&dep);
        finishUpload(cmd);
    } catch(...) {destroy(s);destroy(out);throw;}
    destroy(s);return out;
}
Image Renderer::Impl::texture(std::span<const std::byte> data,VkExtent2D wh,VkFormat fmt) {
    Buffer b=buffer(data.size_bytes(),VK_BUFFER_USAGE_TRANSFER_SRC_BIT,true);Image out{};
    try {
        std::memcpy(b.host,data.data(),data.size_bytes());
        out=image(wh,fmt,VK_IMAGE_USAGE_TRANSFER_DST_BIT|VK_IMAGE_USAGE_SAMPLED_BIT);
        auto c=beginUpload();
        changeImage(c,out.image,VK_IMAGE_ASPECT_COLOR_BIT,VK_IMAGE_LAYOUT_UNDEFINED,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
        VkBufferImageCopy r{};r.imageSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1};
        r.imageExtent={wh.width,wh.height,1};
        vkCmdCopyBufferToImage(c,b.buffer,out.image,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,1,&r);
        changeImage(c,out.image,VK_IMAGE_ASPECT_COLOR_BIT,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
        finishUpload(c);
    } catch(...) {destroy(b);destroy(out);throw;}
    destroy(b);return out;
}

Image Renderer::Impl::tiles(std::span<const std::byte> source,VkFormat format) {
    using namespace surfaces;
    constexpr std::uint32_t levels=std::bit_width(side);
    Image dst{};
    Buffer staging=buffer(source.size(),VK_BUFFER_USAGE_TRANSFER_SRC_BIT,true);
    try {
        std::memcpy(staging.host,source.data(),source.size());
        dst=image({side,side},format,VK_IMAGE_USAGE_SAMPLED_BIT|VK_IMAGE_USAGE_TRANSFER_DST_BIT|
                  VK_IMAGE_USAGE_TRANSFER_SRC_BIT,levels,layers);
        auto c=beginUpload();
        auto transition=[&](unsigned first,unsigned count,VkImageLayout from,VkImageLayout to) {
            VkImageMemoryBarrier2 barrier{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2};
            const auto a=dependency(from),b=dependency(to);
            barrier.srcStageMask=a.stage;barrier.srcAccessMask=a.access;
            barrier.dstStageMask=b.stage;barrier.dstAccessMask=b.access;
            barrier.oldLayout=from;barrier.newLayout=to;
            barrier.srcQueueFamilyIndex=barrier.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED;
            barrier.image=dst.image;
            barrier.subresourceRange={VK_IMAGE_ASPECT_COLOR_BIT,first,count,0,layers};
            VkDependencyInfo info{VK_STRUCTURE_TYPE_DEPENDENCY_INFO};
            info.imageMemoryBarrierCount=1;info.pImageMemoryBarriers=&barrier;
            vkCmdPipelineBarrier2(c,&info);
        };
        constexpr auto write=VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
        constexpr auto read=VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
        constexpr auto sample=VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        transition(0,levels,VK_IMAGE_LAYOUT_UNDEFINED,write);
        VkBufferImageCopy copy{};
        copy.imageSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,layers};
        copy.imageExtent={side,side,1};
        vkCmdCopyBufferToImage(c,staging.buffer,dst.image,write,1,&copy);
        for(unsigned n=1;n<levels;++n) {
            transition(n-1,1,write,read);
            const int size=int(side>>n);
            VkImageBlit blit{};
            blit.srcSubresource={VK_IMAGE_ASPECT_COLOR_BIT,n-1,0,layers};
            blit.dstSubresource={VK_IMAGE_ASPECT_COLOR_BIT,n,0,layers};
            blit.srcOffsets[1]={2*size,2*size,1};
            blit.dstOffsets[1]={size,size,1};
            vkCmdBlitImage(c,dst.image,read,dst.image,write,1,&blit,VK_FILTER_LINEAR);
        }
        transition(0,levels-1,read,sample);
        transition(levels-1,1,write,sample);
        finishUpload(c);
    } catch (...) {destroy(staging);destroy(dst);throw;}
    destroy(staging);
    return dst;
}

void Renderer::Impl::loadSurfaces() {
    using namespace surfaces;
    std::ifstream input(data/"station.usf",std::ios::binary);
    auto id=header;
    auto read=[&](void* where,std::size_t bytes) {
        if(!input.read(static_cast<char*>(where),bytes))
            throw std::runtime_error("Missing or incomplete surface data. Rebuild undertow_materials.");
    };
    read(id.data(),sizeof(id));
    if(id!=header)throw std::runtime_error("Unexpected station.usf version");
    std::vector<std::byte> pixels(planeBytes);
    read(pixels.data(),planeBytes);
    albedo=tiles(pixels,VK_FORMAT_R8G8B8A8_SRGB);
    read(pixels.data(),planeBytes);
    detail=tiles(pixels,VK_FORMAT_R8G8B8A8_UNORM);
    pixels.resize(skyBytes);
    read(pixels.data(),skyBytes);
    horizon=texture(pixels,{panoramaW,panoramaH},VK_FORMAT_R16G16B16A16_SFLOAT);
    pixels.resize(skyFieldBytes);
    read(pixels.data(),skyFieldBytes);
    skyField=texture(pixels,{skyFieldW,skyFieldH},VK_FORMAT_R8G8B8A8_UNORM);
}

void Renderer::Impl::init(SDL_Window* win,const std::filesystem::path& root,const Scene& scene,bool sync) {
    window=win;data=root;vsync=sync;draws=scene.draws;bind=scene.bind;
    tributary=scene.tributary;
    initDevice();
    initDescriptors();
    vertices=upload(std::as_bytes(std::span(scene.vertices)),VK_BUFFER_USAGE_VERTEX_BUFFER_BIT);
    // Vulkan needs a nonempty descriptor even for a cast without shape keys.
    const Grip empty{};
    const auto poses=scene.grips.empty()?std::span(&empty,1):std::span(scene.grips);
    if(poses.size_bytes()>properties.limits.maxStorageBufferRange)
        throw std::runtime_error("Grip poses exceed the device storage buffer limit");
    grips=upload(std::as_bytes(poses),VK_BUFFER_USAGE_STORAGE_BUFFER_BIT);
    {
        const auto packed=visibility.partition(scene);
        indices=upload(std::as_bytes(std::span(packed)),VK_BUFFER_USAGE_INDEX_BUFFER_BIT);
    }
    std::vector<std::uint32_t> random(256*256);
    std::mt19937 generator(9842);
    for(auto& x:random) x=generator();
    noise=texture(std::as_bytes(std::span(random)),{256,256},VK_FORMAT_R8G8B8A8_UNORM);
    {
        Waterline mask(scene);
        if(footing.land)mask.addIsland([&](float x,float z){return footing.land->soil(x,z);},footing.land->plants);
        breakers=std::move(mask.breakers);
        const auto height=std::uint32_t(mask.pixels.size()/Waterline::side);
        shore=texture(std::as_bytes(std::span(mask.pixels)),{Waterline::side,height},VK_FORMAT_R8G8B8A8_UNORM);
    }
    {
        const LampField grid(scene);
        const auto height=static_cast<unsigned>(grid.data.size()/grid.width);
        lampData=texture(std::as_bytes(std::span(grid.data)),{grid.width,height},VK_FORMAT_R32G32B32A32_SFLOAT);
    }
    atlas=texture(std::as_bytes(std::span(ui.pixels())),{Overlay::side,Overlay::side},VK_FORMAT_R8_UNORM);
    loadSurfaces();
    initSlots();
    if(report && timestampBits) {
        VkQueryPoolCreateInfo info{VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO};
        info.queryType=VK_QUERY_TYPE_TIMESTAMP;info.queryCount=timestampCount;
        for(auto& slot:slots)
            check(vkCreateQueryPool(device,&info,nullptr,&slot.timestamps),"GPU timing pool");
    }
    rebuild();
}
} // namespace undertow
