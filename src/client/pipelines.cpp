#include "device.hpp"
#include <fstream>
#include <cstring>

namespace undertow {
VkPipeline Renderer::Impl::makePipeline(Pipeline pass,const char* vert,const char* frag) {
    struct Modules {
        VkDevice device;
        VkShaderModule mods[2]{};
        ~Modules() {for(auto m:mods) if(m) vkDestroyShaderModule(device,m,nullptr);}
    } modules{device};
    VkPipelineShaderStageCreateInfo stages[2]{};
    auto shader=[&](int i, const char* name,VkShaderStageFlagBits type){
        auto path=data/(std::string(name)+".spv");
        std::ifstream in(path,std::ios::binary|std::ios::ate);
        const auto bytes=in.tellg();
        if(!in || bytes<=0 || bytes>8388608 || std::streamoff(bytes)%4)
            throw std::runtime_error("Cannot read shader "+path.string());
        std::vector<std::uint32_t> words(std::size_t(bytes)/4);
        in.seekg(0);in.read(reinterpret_cast<char*>(words.data()),bytes);
        if(!in || words.front()!=0x07230203u) throw std::runtime_error("Bad shader header in "+path.string());
        VkShaderModuleCreateInfo module{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};
        module.pCode=words.data();module.codeSize=std::size_t(bytes);
        check(vkCreateShaderModule(device,&module,nullptr,&modules.mods[i]),"SPIR-V module");
        auto& s=stages[i];s.sType=VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
        s.pName=name;s.module=modules.mods[i];s.stage=type;
    };
    shader(0,vert,VK_SHADER_STAGE_VERTEX_BIT);
    if(frag)shader(1,frag,VK_SHADER_STAGE_FRAGMENT_BIT);
    const bool sun=pass==Sun || pass==SolidSun;
    const bool mesh=pass==Terrain || pass==Actor || pass==Hands || pass==Reflected || pass==Scenery || pass==MirrorScenery ||
                    pass==Mimic || pass==Foliage || pass==MirrorFoliage || pass==Stream || sun || pass==Prime;
    const bool blended=pass==Rain || pass==Falls || pass==Mimic || pass==Hud;
    VkVertexInputBindingDescription binding{0,pass==Hud?uint32_t(sizeof(UiVertex)):uint32_t(sizeof(Vertex)),VK_VERTEX_INPUT_RATE_VERTEX};
    const VkVertexInputAttributeDescription geo[]={
        {0,0,VK_FORMAT_R32G32B32_SFLOAT,offsetof(Vertex,position)},
        {1,0,VK_FORMAT_R32G32B32_SFLOAT,offsetof(Vertex,normal)},
        {2,0,VK_FORMAT_R32_UINT,offsetof(Vertex,color)},
        {3,0,VK_FORMAT_R32_UINT,offsetof(Vertex,material)},
        {4,0,VK_FORMAT_R8G8B8A8_UINT,offsetof(Vertex,joints)},
        {5,0,VK_FORMAT_R8G8B8A8_UNORM,offsetof(Vertex,weights)},
        {6,0,VK_FORMAT_R16G16_UNORM,offsetof(Vertex,uv)}
    };
    const VkVertexInputAttributeDescription uiAttrs[]={
        {0,0,VK_FORMAT_R32G32_SFLOAT,offsetof(UiVertex,pos)},
        {1,0,VK_FORMAT_R32G32_SFLOAT,offsetof(UiVertex,uv)},
        {2,0,VK_FORMAT_R32G32B32A32_SFLOAT,offsetof(UiVertex,color)}
    };
    VkPipelineVertexInputStateCreateInfo vertex{VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
    if(mesh||pass==Hud) {
        vertex.vertexBindingDescriptionCount=1;vertex.pVertexBindingDescriptions=&binding;
        vertex.vertexAttributeDescriptionCount=pass==Hud?3:pass==SolidSun?1:7;
        vertex.pVertexAttributeDescriptions=pass==Hud?uiAttrs:geo;
    }
    VkPipelineInputAssemblyStateCreateInfo ia{VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO};
    ia.topology=pass==Water?VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP:VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
    VkPipelineViewportStateCreateInfo view{VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO};
    view.viewportCount=1;view.scissorCount=1;
    VkPipelineRasterizationStateCreateInfo r{VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO};
    r.polygonMode=VK_POLYGON_MODE_FILL;r.cullMode=VK_CULL_MODE_NONE;r.lineWidth=1;
    r.frontFace=VK_FRONT_FACE_COUNTER_CLOCKWISE;
    if(sun){r.depthBiasEnable=VK_TRUE;r.depthBiasConstantFactor=1.4f;r.depthBiasSlopeFactor=1.45f;}
    // Bias away by a few depth units. The normal LESS pass retains
    // first-wins ordering even for coplanar detail.
    if(pass==Prime){r.depthBiasEnable=VK_TRUE;r.depthBiasConstantFactor=4.f;}
    VkPipelineMultisampleStateCreateInfo samples{VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO};
    samples.rasterizationSamples=VK_SAMPLE_COUNT_1_BIT;
    VkPipelineDepthStencilStateCreateInfo depth{VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO};
    depth.depthTestEnable=pass!=Hud && pass!=Resolve && pass!=Temporal;
    depth.depthWriteEnable=mesh||pass==Water;
    depth.depthCompareOp=pass==Sky?VK_COMPARE_OP_LESS_OR_EQUAL:VK_COMPARE_OP_LESS;
    VkPipelineColorBlendAttachmentState attach{};
    attach.blendEnable=blended;
    attach.srcColorBlendFactor=VK_BLEND_FACTOR_SRC_ALPHA;
    attach.dstColorBlendFactor=VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
    attach.colorBlendOp=VK_BLEND_OP_ADD;
    attach.srcAlphaBlendFactor=VK_BLEND_FACTOR_ONE;
    attach.dstAlphaBlendFactor=VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
    // In spray use the spare alpha channel to attenuate contact shading
    // of the rock behind the water, before temporal reconstruction.
    if(pass==Falls)attach.srcAlphaBlendFactor=VK_BLEND_FACTOR_ZERO;
    attach.alphaBlendOp=VK_BLEND_OP_ADD;
    attach.colorWriteMask=pass==Prime?0:0xf;
    VkPipelineColorBlendStateCreateInfo blend{VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO};
    blend.attachmentCount=sun?0:1;blend.pAttachments=&attach;
    const VkDynamicState dyn[]={VK_DYNAMIC_STATE_VIEWPORT,VK_DYNAMIC_STATE_SCISSOR};
    VkPipelineDynamicStateCreateInfo dynamic{VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO};
    dynamic.dynamicStateCount=2;dynamic.pDynamicStates=dyn;
    VkPipelineRenderingCreateInfo targets{VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO};
    targets.colorAttachmentCount=sun?0:1;targets.pColorAttachmentFormats=pass==Hud||pass==Resolve?&format:&hdrFormat;
    targets.depthAttachmentFormat=depth.depthTestEnable?depthFormat:VK_FORMAT_UNDEFINED;
    VkGraphicsPipelineCreateInfo pc{VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO};
    pc.pNext=&targets;pc.layout=layout;pc.pStages=stages;pc.stageCount=frag?2:1;
    pc.pVertexInputState=&vertex;pc.pInputAssemblyState=&ia;pc.pViewportState=&view;
    pc.pRasterizationState=&r;pc.pMultisampleState=&samples;pc.pDepthStencilState=&depth;
    pc.pColorBlendState=&blend;pc.pDynamicState=&dynamic;
    VkPipeline result{};
    check(vkCreateGraphicsPipelines(device,cache,1,&pc,nullptr,&result),"Graphics pipeline");
    return result;
}

void Renderer::Impl::makePipelines() {
    for(auto& p:pipes) if(p){vkDestroyPipeline(device,p,nullptr);p={};}
    pipes[Sun]=makePipeline(Sun,"shadowVS","shadowPS");
    pipes[SolidSun]=makePipeline(SolidSun,"solidSunVS",nullptr);
    pipes[Terrain]=makePipeline(Terrain,"sceneVS","scenePS");
    pipes[Actor]=makePipeline(Actor,"sceneVS","actorPS");
    pipes[Mimic]=makePipeline(Mimic,"sceneVS","mimicPS");
    if(clipWater)pipes[Hands]=makePipeline(Hands,"handsVS","actorPS");
    pipes[BodyDepth]=makePipeline(Prime,"sceneVS",nullptr);
    if(clipWater)pipes[HandDepth]=makePipeline(Prime,"handsVS",nullptr);
    pipes[Prime]=makePipeline(Prime,"sceneryVS",nullptr);
    pipes[Scenery]=makePipeline(Scenery,"sceneryVS","sceneryPS");
    pipes[MirrorScenery]=clipWater?makePipeline(MirrorScenery,"clippedSceneryVS","clippedSceneryPS"):
                                    makePipeline(MirrorScenery,"sceneryVS","mirrorSceneryPS");
    pipes[Foliage]=makePipeline(Foliage,"sceneryVS","foliagePS");
    pipes[MirrorFoliage]=makePipeline(MirrorFoliage,"sceneryVS","mirrorFoliagePS");
    pipes[Reflected]=clipWater?makePipeline(Reflected,"clippedActorVS","clippedActorPS"):
                                makePipeline(Reflected,"sceneVS","mirrorPS");
    pipes[Sky]=makePipeline(Sky,"skyVS","skyPS");
    pipes[Water]=makePipeline(Water,"waterVS","waterPS");
    pipes[Stream]=makePipeline(Stream,"streamVS","streamPS");
    pipes[Falls]=makePipeline(Falls,"fallsVS","fallsPS");
    pipes[Rain]=makePipeline(Rain,"rainVS","rainPS");
    pipes[Temporal]=makePipeline(Temporal,"resolveVS","temporalPS");
    pipes[Resolve]=makePipeline(Resolve,"resolveVS","resolvePS");
    pipes[Hud]=makePipeline(Hud,"overlayVS","overlayPS");
}
} // namespace undertow
