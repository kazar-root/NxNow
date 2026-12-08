// Switch 2 video renderer, adapted from Moonlight-Switch's VulkanVideoRenderer (XITRIX), GPL-3.0,
// through the LunaNX Switch 2 port.

#pragma once

#ifdef __SWITCH2__

#include "../IVideoRenderer.hpp"

#include <borealis/platforms/switch/switch2_vulkan.hpp>

#include <array>
#include <cstdint>
#include <string>

// Draws software-decoded frames (YUV 4:2:0 or NV12) into Borealis's Vulkan render pass,
// before NanoVG draws the interface on top, as DKVideoRenderer does with deko3d on Switch.
class VulkanVideoRenderer : public IVideoRenderer {
public:
    explicit VulkanVideoRenderer(std::string image_quality_mode);
    ~VulkanVideoRenderer() override;

    void draw(NVGcontext* vg, int width, int height, AVFrame* frame, int imageFormat) override;
    void drawLatest(NVGcontext* vg, int width, int height, AVFrame* frame,
                    int imageFormat, uint64_t generation) override;
    VideoRenderStats* video_render_stats() override { return &stats_; }
    int getFrameColorspace(const AVFrame* frame) override;
    bool isFrameFullRange(const AVFrame* frame) override;

private:
    void initialize();
    void record(int width, int height, AVFrame* frame, uint64_t generation, bool known_generation);

    std::string image_quality_mode_;
    VkDescriptorSetLayout descriptors_ = VK_NULL_HANDLE;
    VkDescriptorPool pool_ = VK_NULL_HANDLE;
    VkPipelineLayout layout_ = VK_NULL_HANDLE;
    VkPipeline pipeline_ = VK_NULL_HANDLE;
    VkPipeline texel_pipeline_ = VK_NULL_HANDLE;
    bool failed_ = false;
    float denoise_ = 0.0f;
    float sharpen_ = 0.0f;
    // One upload buffer per Borealis frame slot: a slot is reused only after its fence.
    std::array<VkDescriptorSet, 2> sets_ {};
    std::array<brls::Switch2VkBuffer, 2> uploads_ {};
    std::array<uint64_t, 2> uploaded_generation_ {};
    std::array<bool, 2> uploaded_ {};
    VideoRenderStats stats_ {}, progress_ {};
    bool logged_source_ = false;
};

#endif
