#pragma once
#include <volk.h>
#include "renderer.hpp"
#include "overlay.hpp"
#include <SDL3/SDL.h>
#include <SDL3/SDL_vulkan.h>
#include <array>
#include <vector>
#include <stdexcept>

namespace undertow {
inline void check(VkResult result,const char* step) {
    if(result!=VK_SUCCESS)
        throw std::runtime_error(std::string(step)+" failed, Vulkan result "+std::to_string(result));
}
struct Buffer {
    VkBuffer buffer{};
    VkDeviceMemory memory{};
    void* host{};
    VkDeviceSize size{};
};
struct Image {
    VkImage image{};
    VkDeviceMemory memory{};
    VkImageView view{};
    VkExtent2D extent{};
    VkFormat format{};
};
struct alignas(16) FrameData {
    glm::mat4 viewProj,mirrorProj,sunProj,invViewProj;
    glm::vec4 eyeTime,screen,sun,state,contact,coverA,coverB;
};
struct alignas(16) DrawData {
    glm::mat4 model{1};
    glm::vec4 animation{};
};
static_assert(sizeof(DrawData)==80 && sizeof(FrameData)==368);
struct FrameSlot {
    VkCommandPool pool{};
    VkCommandBuffer cmd{};
    VkFence fence{};
    VkSemaphore available{};
    VkDescriptorSet descriptor{};
    Buffer constants,overlay,readback;
    Image depth,shadow,reflection,mirrorDepth,sceneColor;
};
struct PresentImage {
    VkImage image{};
    VkImageView view{};
    VkSemaphore ready{};
};
enum Pipeline { Terrain, Reflected, Sun, Sky, Water, Rain, Resolve, Hud, PipelineCount };

struct Renderer::Impl {
    static constexpr VkFormat depthFormat=VK_FORMAT_D32_SFLOAT;
    static constexpr int maxUiVertices=32768;
    static constexpr VkExtent2D sunSize{2048,2048};
    SDL_Window* window{};
    std::filesystem::path data;
    VkInstance instance{};
    VkSurfaceKHR surface{};
    VkPhysicalDevice physical{};
    VkPhysicalDeviceProperties properties{};
    VkPhysicalDeviceMemoryProperties memoryProperties{};
    VkDevice device{};
    std::uint32_t family{};
    VkQueue queue{};
    VkSwapchainKHR chain{};
    VkExtent2D size{};
    VkFormat format{};
    std::vector<PresentImage> images;
    bool changed{true}, vsync{true};
    std::array<FrameSlot,2> slots{};
    std::size_t cursor{};
    VkDescriptorSetLayout setLayout{};
    VkDescriptorPool descriptorPool{};
    VkPipelineLayout layout{};
    VkPipelineCache cache{};
    VkCommandPool immediatePool{};
    std::array<VkPipeline,PipelineCount> pipes{};
    VkSampler repeat{},clamp{},nearest{};
    Image noise,atlas;
    Buffer vertices,indices;
    std::array<Draw,AssetCount> draws{};
    std::array<Vec3,3> pickups{};
    Overlay ui;

    ~Impl();
    void init(SDL_Window*,const std::filesystem::path&,const Scene&,bool);
    void initDevice();
    void initDescriptors();
    void initSlots();
    bool rebuild();
    void releaseChain();
    std::uint32_t memoryType(std::uint32_t mask,VkMemoryPropertyFlags required) const;
    Buffer buffer(VkDeviceSize bytes,VkBufferUsageFlags usage,bool mapped);
    Image image(VkExtent2D wh,VkFormat fmt,VkImageUsageFlags usage);
    VkImageView imageView(VkImage handle,VkFormat fmt);
    VkCommandBuffer beginUpload();
    void finishUpload(VkCommandBuffer cmd);
    Buffer upload(std::span<const std::byte>,VkBufferUsageFlags);
    Image texture(std::span<const std::byte>,VkExtent2D,VkFormat);
    void destroy(Buffer&);
    void destroy(Image&);
    void writeDescriptors(FrameSlot&);
    void makePipelines();
    VkPipeline makePipeline(Pipeline,const char* vert,const char* frag);
    bool frame(const View&,const std::filesystem::path&);
    void record(FrameSlot&,PresentImage&,const View&,bool capture);
    void saveFrame(FrameSlot&,const std::filesystem::path&);
};
void changeImage(VkCommandBuffer,VkImage,VkImageAspectFlags,VkImageLayout before,VkImageLayout after);
} // namespace undertow
