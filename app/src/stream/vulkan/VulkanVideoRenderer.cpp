// Switch 2 video renderer, adapted from Moonlight-Switch's VulkanVideoRenderer (XITRIX), GPL-3.0,
// through the LunaNX Switch 2 port.

#ifdef __SWITCH2__

#include "VulkanVideoRenderer.hpp"

#include "video_quality_policy.hpp"
#include "nxnow_video_spirv.hpp"

#include <borealis.hpp>

#include <chrono>
#include <cstring>
#include <exception>
#include <utility>

using brls::Switch2VulkanContext;

namespace
{

// Push constants of video_fsh.glsl.
struct Params
{
    uint32_t plane[4];
    uint32_t extra[4];
    float region[4];
    float red[4];
    float green[4];
    float blue[4];
    float quality[4];
};
static_assert(sizeof(Params) == 112);

// The same matrices as DKVideoRenderer, as rows: R, G, B from (Y, U, V).
struct ColorMatrix
{
    float y, u_g, u_b, v_r, v_g;
};

ColorMatrix color_matrix(AVColorSpace color_space, bool full_range)
{
    if (color_space == AVCOL_SPC_BT709)
        return full_range ? ColorMatrix {1.0f, -0.1873f, 1.8556f, 1.5748f, -0.4681f}
                          : ColorMatrix {1.1644f, -0.2132f, 2.1124f, 1.7927f, -0.5329f};
    if (color_space == AVCOL_SPC_BT2020_NCL || color_space == AVCOL_SPC_BT2020_CL)
        return full_range ? ColorMatrix {1.0f, -0.1646f, 1.8814f, 1.4746f, -0.5714f}
                          : ColorMatrix {1.1644f, -0.1874f, 2.1418f, 1.6781f, -0.6505f};
    return full_range ? ColorMatrix {1.0f, -0.3441f, 1.7720f, 1.4020f, -0.7141f}
                      : ColorMatrix {1.1644f, -0.3917f, 2.0172f, 1.5960f, -0.8129f};
}

VkShaderModule make_shader(Switch2VulkanContext& ctx, const uint32_t* code, size_t size)
{
    VkShaderModuleCreateInfo info {};
    info.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
    info.codeSize = size;
    info.pCode = code;
    VkShaderModule result = VK_NULL_HANDLE;
    ctx.check(vkCreateShaderModule(ctx.device, &info, nullptr, &result), "video shader");
    return result;
}

uint64_t now_ms()
{
    return static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count());
}

// The same rule as DKVideoRenderer: the stream's range flag, or a JPEG pixel format.
bool frame_full_range(const AVFrame* frame)
{
    return frame && (frame->color_range == AVCOL_RANGE_JPEG ||
                     (frame->color_range == AVCOL_RANGE_UNSPECIFIED && frame->format == AV_PIX_FMT_YUVJ420P));
}

bool supported_format(int format)
{
    return format == AV_PIX_FMT_YUV420P || format == AV_PIX_FMT_YUVJ420P || format == AV_PIX_FMT_NV12;
}

} // namespace

VulkanVideoRenderer::VulkanVideoRenderer(std::string image_quality_mode)
    : image_quality_mode_(std::move(image_quality_mode))
{
}

void VulkanVideoRenderer::initialize()
{
    auto& ctx = *Switch2VulkanContext::current();
    // Image quality mode of the session, as DKVideoRenderer uses it.
    const auto tuning = nxnow::video::ResolveQualityTuning(image_quality_mode_);
    denoise_ = tuning.denoise_strength;
    sharpen_ = tuning.sharpen_strength;

    VkDescriptorSetLayoutBinding bindings[] {
        {0, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr},
        {1, VK_DESCRIPTOR_TYPE_UNIFORM_TEXEL_BUFFER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr},
        {2, VK_DESCRIPTOR_TYPE_UNIFORM_TEXEL_BUFFER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr},
    };
    VkDescriptorSetLayoutCreateInfo descriptor_info {};
    descriptor_info.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
    descriptor_info.bindingCount = ctx.texelBufferSampling ? 3 : 1;
    descriptor_info.pBindings = bindings;
    ctx.check(vkCreateDescriptorSetLayout(ctx.device, &descriptor_info, nullptr, &descriptors_),
              "video descriptors");

    VkPushConstantRange constants {VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(Params)};
    VkPipelineLayoutCreateInfo layout_info {};
    layout_info.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
    layout_info.setLayoutCount = 1;
    layout_info.pSetLayouts = &descriptors_;
    layout_info.pushConstantRangeCount = 1;
    layout_info.pPushConstantRanges = &constants;
    ctx.check(vkCreatePipelineLayout(ctx.device, &layout_info, nullptr, &layout_), "video layout");

    VkDescriptorPoolSize sizes[] {{VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 2},
                                  {VK_DESCRIPTOR_TYPE_UNIFORM_TEXEL_BUFFER, 4}};
    VkDescriptorPoolCreateInfo pool_info {};
    pool_info.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
    pool_info.maxSets = 2;
    pool_info.poolSizeCount = ctx.texelBufferSampling ? 2 : 1;
    pool_info.pPoolSizes = sizes;
    ctx.check(vkCreateDescriptorPool(ctx.device, &pool_info, nullptr, &pool_), "video pool");
    VkDescriptorSetLayout layouts[] {descriptors_, descriptors_};
    VkDescriptorSetAllocateInfo allocation {};
    allocation.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
    allocation.descriptorPool = pool_;
    allocation.descriptorSetCount = sets_.size();
    allocation.pSetLayouts = layouts;
    ctx.check(vkAllocateDescriptorSets(ctx.device, &allocation, sets_.data()), "video sets");

    const VkShaderModule vert = make_shader(ctx, nxnow_video_vsh, sizeof(nxnow_video_vsh));
    const VkShaderModule frag = make_shader(ctx, nxnow_video_fsh, sizeof(nxnow_video_fsh));
    VkPipelineShaderStageCreateInfo stages[2] {};
    for (auto& stage : stages) {
        stage.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
        stage.pName = "main";
    }
    stages[0].stage = VK_SHADER_STAGE_VERTEX_BIT;
    stages[0].module = vert;
    stages[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT;
    stages[1].module = frag;
    VkPipelineVertexInputStateCreateInfo vertex {};
    vertex.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;
    VkPipelineInputAssemblyStateCreateInfo assembly {};
    assembly.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
    assembly.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
    VkPipelineViewportStateCreateInfo viewport {};
    viewport.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
    viewport.viewportCount = viewport.scissorCount = 1;
    VkPipelineRasterizationStateCreateInfo raster {};
    raster.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
    raster.polygonMode = VK_POLYGON_MODE_FILL;
    raster.lineWidth = 1;
    VkPipelineMultisampleStateCreateInfo msaa {};
    msaa.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
    msaa.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
    VkPipelineDepthStencilStateCreateInfo depth {};
    depth.sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO;
    VkPipelineColorBlendAttachmentState color {};
    color.colorWriteMask = 15;
    VkPipelineColorBlendStateCreateInfo blend {};
    blend.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
    blend.attachmentCount = 1;
    blend.pAttachments = &color;
    VkDynamicState dynamic_states[] {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR};
    VkPipelineDynamicStateCreateInfo dynamic {};
    dynamic.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO;
    dynamic.dynamicStateCount = 2;
    dynamic.pDynamicStates = dynamic_states;
    VkGraphicsPipelineCreateInfo info {};
    info.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
    info.stageCount = 2;
    info.pStages = stages;
    info.pVertexInputState = &vertex;
    info.pInputAssemblyState = &assembly;
    info.pViewportState = &viewport;
    info.pRasterizationState = &raster;
    info.pMultisampleState = &msaa;
    info.pDepthStencilState = &depth;
    info.pColorBlendState = &blend;
    info.pDynamicState = &dynamic;
    info.layout = layout_;
    info.renderPass = ctx.renderPass;
    const VkResult rc = vkCreateGraphicsPipelines(ctx.device, VK_NULL_HANDLE, 1, &info, nullptr, &pipeline_);
    if (rc == VK_SUCCESS && ctx.texelBufferSampling) {
        const VkShaderModule texel = make_shader(ctx, nxnow_video_texel_fsh, sizeof(nxnow_video_texel_fsh));
        stages[1].module = texel;
        const VkResult texel_rc =
            vkCreateGraphicsPipelines(ctx.device, VK_NULL_HANDLE, 1, &info, nullptr, &texel_pipeline_);
        vkDestroyShaderModule(ctx.device, texel, nullptr);
        if (texel_rc != VK_SUCCESS) {
            texel_pipeline_ = VK_NULL_HANDLE;
            brls::Logger::warning("Vulkan video: texel pipeline failed rc={}, storage sampling kept",
                                  static_cast<int>(texel_rc));
        }
    }
    vkDestroyShaderModule(ctx.device, vert, nullptr);
    vkDestroyShaderModule(ctx.device, frag, nullptr);
    ctx.check(rc, "video pipeline");
}

VulkanVideoRenderer::~VulkanVideoRenderer()
{
    auto* ctx = Switch2VulkanContext::current();
    if (!ctx)
        return;
    std::lock_guard<std::mutex> lock(ctx->queueMutex);
    vkDeviceWaitIdle(ctx->device);
    for (auto& upload : uploads_)
        ctx->destroyBuffer(upload);
    if (texel_pipeline_)
        vkDestroyPipeline(ctx->device, texel_pipeline_, nullptr);
    if (pipeline_)
        vkDestroyPipeline(ctx->device, pipeline_, nullptr);
    if (layout_)
        vkDestroyPipelineLayout(ctx->device, layout_, nullptr);
    if (pool_)
        vkDestroyDescriptorPool(ctx->device, pool_, nullptr);
    if (descriptors_)
        vkDestroyDescriptorSetLayout(ctx->device, descriptors_, nullptr);
}

void VulkanVideoRenderer::draw(NVGcontext*, int width, int height, AVFrame* frame, int)
{
    record(width, height, frame, 0, false);
}

void VulkanVideoRenderer::drawLatest(NVGcontext*, int width, int height, AVFrame* frame, int,
                                     uint64_t generation)
{
    record(width, height, frame, generation, true);
}

void VulkanVideoRenderer::record(int width, int height, AVFrame* frame, uint64_t generation,
                                 bool known_generation)
{
    auto* context = Switch2VulkanContext::current();
    if (!context || !frame || failed_ || width <= 0 || height <= 0)
        return;
    auto& ctx = *context;
    const int format = frame->format;
    if (!supported_format(format) || frame->width < 2 || frame->height < 2) {
        brls::Logger::error("Vulkan video: unsupported frame format={} size={}x{}", format, frame->width,
                            frame->height);
        failed_ = true;
        return;
    }
    try {
        if (!pipeline_)
            initialize();
    } catch (const std::exception& error) {
        brls::Logger::error("Vulkan video: initialization failed: {}", error.what());
        failed_ = true;
        return;
    }

    const uint64_t before = now_ms();
    Params params {};
    params.extra[2] = frame->width;
    params.extra[3] = frame->height;
    const bool nv12 = format == AV_PIX_FMT_NV12;

    // Planes are copied tightly packed: luma, then U and V (or interleaved UV).
    const uint32_t luma_bytes = static_cast<uint32_t>(frame->width) * frame->height;
    const VkDeviceSize bytes = (VkDeviceSize(luma_bytes) + luma_bytes / 2 + 3) & ~VkDeviceSize(3);
    const uint32_t slot = ctx.frameIndex;
    auto& upload = uploads_[slot];
    if (upload.size < bytes) {
        try {
            ctx.destroyBuffer(upload);
            VkBufferUsageFlags usage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT;
            if (ctx.texelBufferSampling)
                usage |= VK_BUFFER_USAGE_UNIFORM_TEXEL_BUFFER_BIT;
            upload = ctx.createBuffer(bytes, usage);
        } catch (const std::exception& error) {
            brls::Logger::error("Vulkan video: upload buffer failed: {}", error.what());
            upload = {};
            failed_ = true;
            return;
        }
        uploaded_[slot] = false;
    }
    const int count = nv12 ? 2 : 3;
    // The same frame is shown again while no newer one is decoded: copy it once per slot.
    const bool copy = !known_generation || !uploaded_[slot] || uploaded_generation_[slot] != generation;
    uint32_t offset = 0;
    for (int i = 0; i < count; ++i) {
        const int plane_width = i && !nv12 ? frame->width / 2 : frame->width;
        const int plane_height = i ? frame->height / 2 : frame->height;
        if (!frame->data[i] || frame->linesize[i] < plane_width) {
            brls::Logger::error("Vulkan video: invalid plane {}", i);
            failed_ = true;
            return;
        }
        if (copy) {
            auto* destination = static_cast<uint8_t*>(upload.mapped) + offset;
            for (int row = 0; row < plane_height; ++row)
                std::memcpy(destination + size_t(row) * plane_width,
                            frame->data[i] + ptrdiff_t(row) * frame->linesize[i], plane_width);
        }
        if (i < 2) {
            params.plane[i * 2] = offset;
            params.plane[i * 2 + 1] = plane_width;
        } else {
            params.extra[0] = offset;
            params.extra[1] = plane_width;
        }
        offset += plane_width * plane_height;
    }
    uploaded_[slot] = true;
    uploaded_generation_[slot] = generation;

    // Letterbox exactly as DKVideoRenderer, from the view size.
    const float frame_aspect = static_cast<float>(frame->height) / frame->width;
    const float screen_aspect = static_cast<float>(height) / width;
    if (frame_aspect > screen_aspect) {
        const float multiplier = frame_aspect / screen_aspect;
        params.region[0] = 0.5f - 0.5f / multiplier;
        params.region[2] = multiplier;
        params.region[3] = 1.0f;
    } else {
        const float multiplier = screen_aspect / frame_aspect;
        params.region[1] = 0.5f - 0.5f / multiplier;
        params.region[2] = 1.0f;
        params.region[3] = multiplier;
    }

    const bool full_range = frame_full_range(frame);
    const ColorMatrix m = color_matrix(frame->colorspace, full_range);
    params.red[0] = params.green[0] = params.blue[0] = m.y;
    params.red[2] = m.v_r;
    params.green[1] = m.u_g;
    params.green[2] = m.v_g;
    params.blue[1] = m.u_b;
    params.red[3] = nv12 ? 0.0f : 1.0f;
    params.green[3] = full_range ? 0.0f : 16.0f / 255.0f;

    params.quality[0] = 1.0f / frame->width;
    params.quality[1] = 1.0f / frame->height;
    params.quality[2] = denoise_;
    params.quality[3] = sharpen_;

    VkBufferView luma_view = upload.luma, chroma_view = upload.chroma;
    const bool texel = texel_pipeline_ && luma_view && chroma_view;
    VkDescriptorBufferInfo descriptor {upload.buffer, 0, bytes};
    VkWriteDescriptorSet writes[3] {};
    for (auto& write : writes) {
        write.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        write.dstSet = sets_[slot];
        write.descriptorCount = 1;
    }
    writes[0].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
    writes[0].pBufferInfo = &descriptor;
    if (texel) {
        for (unsigned i = 1; i < 3; ++i) {
            writes[i].dstBinding = i;
            writes[i].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_TEXEL_BUFFER;
        }
        writes[1].pTexelBufferView = &luma_view;
        writes[2].pTexelBufferView = &chroma_view;
    }
    vkUpdateDescriptorSets(ctx.device, texel ? 3 : 1, writes, 0, nullptr);
    ctx.videoSource(false, texel);
    if (!logged_source_) {
        logged_source_ = true;
        brls::Logger::info("Vulkan video renderer: {}x{} {} sampling={} denoise={} sharpen={}", frame->width,
                           frame->height, nv12 ? "NV12" : "YUV420P", texel ? "texel-buffer" : "storage-buffer",
                           denoise_, sharpen_);
    }

    VkViewport viewport {0, 0, float(ctx.extent.width), float(ctx.extent.height), 0, 1};
    VkRect2D scissor {{0, 0}, ctx.extent};
    vkCmdSetViewport(ctx.command(), 0, 1, &viewport);
    vkCmdSetScissor(ctx.command(), 0, 1, &scissor);
    vkCmdBindPipeline(ctx.command(), VK_PIPELINE_BIND_POINT_GRAPHICS, texel ? texel_pipeline_ : pipeline_);
    vkCmdBindDescriptorSets(ctx.command(), VK_PIPELINE_BIND_POINT_GRAPHICS, layout_, 0, 1, &sets_[slot], 0,
                            nullptr);
    vkCmdPushConstants(ctx.command(), layout_, VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(params), &params);
    vkCmdDraw(ctx.command(), 3, 1, 0, 0);

    const uint64_t now = now_ms();
    if (!progress_.rendered_frames)
        progress_.measurement_start_timestamp = before;
    ++progress_.rendered_frames;
    progress_.total_render_time += now - before;
    const uint64_t elapsed = now - progress_.measurement_start_timestamp;
    if (elapsed >= 1000) {
        stats_ = progress_;
        stats_.rendered_fps = float(progress_.rendered_frames) * 1000 / elapsed;
        stats_.rendering_time = float(progress_.total_render_time) / progress_.rendered_frames;
        progress_ = {};
    }
}

int VulkanVideoRenderer::getFrameColorspace(const AVFrame* frame)
{
    if (!frame)
        return COLORSPACE_REC_601;
    switch (frame->colorspace) {
    case AVCOL_SPC_BT709:
        return COLORSPACE_REC_709;
    case AVCOL_SPC_BT2020_NCL:
    case AVCOL_SPC_BT2020_CL:
        return COLORSPACE_REC_2020;
    default:
        return COLORSPACE_REC_601;
    }
}

bool VulkanVideoRenderer::isFrameFullRange(const AVFrame* frame)
{
    return frame_full_range(frame);
}

#endif
