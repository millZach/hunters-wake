#pragma once
#include <future>
#include <volk.h>
#include "renderer.hpp"
#include "overlay.hpp"
#include "visibility.hpp"
#include "woodland.hpp"
#include "waterline.hpp"
#ifndef UNDERTOW_NO_WINDOW
#include <SDL3/SDL.h>
#include <SDL3/SDL_vulkan.h>
#endif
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
    glm::mat4 viewProj,mirrorProj,sunProj,closeSun,invViewProj,previousViewProj;
    glm::vec4 temporal;
    glm::vec4 eyeTime,screen,sun,state,contact,coverA,coverB,flow,localFlow,localPosition,interaction,beacon,echoA,echoB,kestrel,mantle,departure,lens,grip,control,touch,field,hearth,hunterState;
    std::array<glm::vec4,4> soles;
    glm::vec4 footAxis;
    std::array<glm::vec4,2> wells;
    std::array<glm::mat4,3*jointCount> bones;
    std::array<glm::vec4,10> paws;
};
struct alignas(16) DrawData {
    glm::mat4 model{1};
    glm::vec4 animation{};
    glm::vec4 coat{}; // local bark and moss colour, then blend
    glm::vec4 limb{}; // angle, shoulder travel in local YZ and stride lift
};
static_assert(sizeof(DrawData)==112 && sizeof(FrameData)==1056+192*jointCount);
inline constexpr unsigned timestampCount=8;
struct FrameSlot {
    VkCommandPool pool{};
    VkCommandBuffer cmd{};
    VkFence fence{};
    VkQueryPool timestamps{};
    bool timestampReady{},measure{};
    VkSemaphore available{};
    VkDescriptorSet descriptor{};
    Buffer constants,overlay,readback,batches,forest;
    Image depth,shadow,reflection,mirrorDepth,sceneColor,bed,bedDepth,history;
};
struct PresentImage : Image {
    VkSemaphore ready{};
};
enum Pipeline {
    Terrain, Actor, Hands, BodyDepth, HandDepth, Reflected, Scenery, MirrorScenery,
    Foliage, MirrorFoliage, Prime, Sun, SolidSun, Sky, Water, Stream, Falls, Mimic, Rain, Temporal, Resolve, Hud, PipelineCount
};

struct Renderer::Impl {
    static constexpr VkFormat hdrFormat=VK_FORMAT_R16G16B16A16_SFLOAT;
    static constexpr VkFormat depthFormat=VK_FORMAT_D32_SFLOAT;
    static constexpr int maxUiVertices=32768;
    static constexpr VkExtent2D sunSize{4096,2048};
    SDL_Window* window{};
    std::filesystem::path data;
    VkInstance instance{};
    VkSurfaceKHR surface{};
    VkPhysicalDevice physical{};
    VkPhysicalDeviceProperties properties{};
    VkPhysicalDeviceMemoryProperties memoryProperties{};
    VkDevice device{};
    std::uint32_t family{},timestampBits{},framesSeen{};
    Telemetry* report{};
    void timings(FrameSlot&);
    VkQueue queue{};
    VkSwapchainKHR chain{};
    VkExtent2D size{};
    VkFormat format{};
    std::vector<PresentImage> images;
    bool changed{true}, vsync{true};
    std::array<FrameSlot,2> slots{};
    std::size_t cursor{};
    std::uint32_t frameNumber{},historyRound{};
    glm::mat4 lastViewProj{1};
    glm::vec3 lastEye{};
    bool historyValid{};
    VkDescriptorSetLayout setLayout{};
    VkDescriptorPool descriptorPool{};
    VkPipelineLayout layout{};
    VkPipelineCache cache{};
    VkCommandPool immediatePool{};
    std::array<VkPipeline,PipelineCount> pipes{};
    VkSampler repeat{},clamp{},nearest{};
    Image noise,atlas,albedo,detail,horizon,shore,lampData,skyField;
    Image fixedSun;
    bool fixedSunReady{};
    glm::mat4 cachedSun{};
    woodland::Stands stands;
    std::vector<Waterline::Breaker> breakers;
    std::vector<Draw> windCasters;
    bool anisotropic{},multiDraw{},clipWater{};
    Buffer vertices,indices,grips;
    Visibility visibility;
    std::vector<std::uint32_t> visible;
    std::vector<Draw> visibleBody;
    Visibility::Surfaces visibleStation;
    std::array<Draw,AssetCount> draws{};
    Draw tributary{};
    std::array<Vec3,supplyCount> pickups{};
    std::array<BindPose,2> bind{};
    World footing;
    std::future<void> writing;
    Overlay ui;

    ~Impl();
    void init(SDL_Window*,const std::filesystem::path&,const Scene&,bool);
    void initDevice();
    void initDescriptors();
    void initSlots();
    bool rebuildSurface();
    bool rebuild();
    void releaseChain();
    std::uint32_t memoryType(std::uint32_t mask,VkMemoryPropertyFlags required) const;
    Buffer buffer(VkDeviceSize bytes,VkBufferUsageFlags usage,bool mapped);
    Image image(VkExtent2D wh,VkFormat fmt,VkImageUsageFlags usage,unsigned mips=1,unsigned layers=1);
    VkImageView imageView(VkImage handle,VkFormat fmt,unsigned mips=1,unsigned layers=1);
    Image tiles(std::span<const std::byte>,VkFormat);
    void loadSurfaces();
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
