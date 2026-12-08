#include "webrtc/nvst_sdp.hpp"

#include <cassert>
#include <string>

namespace
{

bool HasLine(const std::string& sdp, const std::string& line)
{
    return sdp.find(line + "\n") != std::string::npos;
}

bool HasAttribute(const std::string& sdp, const std::string& attribute)
{
    return sdp.find("a=" + attribute) != std::string::npos;
}

} // namespace

int main()
{
    nxnow::StreamSettings settings;
    settings.width = 1280;
    settings.height = 720;
    settings.fps = 60;
    settings.bitrate_kbps = 12000;
    settings.image_quality_mode = "Adaptive";

    const std::string answer =
        "v=0\r\n"
        "a=ice-ufrag:test-ufrag\r\n"
        "a=ice-pwd:test-password\r\n"
        "a=fingerprint:sha-256 AA:BB:CC\r\n";
    const std::string sdp = nxnow::webrtc::BuildNvstSdp(
        answer, settings, nxnow::webrtc::RiInputCapabilities {});

    for (const auto& line : {
        "a=video.maxFPS:60",
        // Starts at a quarter of the maximum (at least 5 Mbps) and climbs.
        "a=video.initialBitrateKbps:5000",
        "a=video.initialPeakBitrateKbps:5000",
        "a=vqos.bw.minimumBitrateKbps:5000",
        "a=vqos.bw.maximumBitrateKbps:12000",
        "a=vqos.dynamicStreamingMode:0",
        "a=vqos.drc.enable:0",
        "a=vqos.resControl.cpmRtc.featureMask:0",
        "a=vqos.resControl.cpmRtc.enable:0",
        "a=vqos.resControl.cpmRtc.minResolutionPercent:100",
        "a=vqos.resControl.cpmRtc.resolutionChangeHoldonMs:999999",
    }) {
        assert(HasLine(sdp, line));
    }

    // Paced packets, the server's bandwidth estimate, SDR.
    for (const auto& line : {
        "a=packetPacing.version:3",
        "a=packetPacing.mode:1",
        "a=video.framePacing.pid.minTargetFrameTimeUs:15833",
        "a=vqos.bw.enableBandwidthEstimation:1",
        "a=vqos.bw.peakBitrateKbps:12000",
        "a=vqos.dfc.enable:0",
        "a=vqos.grc.enable:0",
        "a=video.dx9EnableHdr:0",
        "a=vqos.adjustStreamingFpsDuringOutOfFocus:0",
    }) {
        assert(HasLine(sdp, line));
    }
    // Inside the video section, before the bitrate lines and the audio.
    assert(sdp.find("a=packetPacing.version:3") < sdp.find("a=video.maxNumReferenceFrames:4"));
    assert(sdp.find("a=packetPacing.version:3") > sdp.find("m=video"));
    assert(!HasLine(sdp, "a=video.dx9EnableHdr:1"));
    assert(HasAttribute(sdp, "video.adaptiveQuantization.spatialAQSetting:"));

    settings.bitrate_kbps = 20000;
    const std::string quality_sdp = nxnow::webrtc::BuildNvstSdp(
        answer, settings, nxnow::webrtc::RiInputCapabilities {});
    assert(HasLine(quality_sdp, "a=video.initialBitrateKbps:5000"));
    settings.bitrate_kbps = 40000;
    assert(HasLine(nxnow::webrtc::BuildNvstSdp(answer, settings, nxnow::webrtc::RiInputCapabilities {}),
                   "a=video.initialBitrateKbps:10000"));
    assert(HasLine(quality_sdp, "a=vqos.bw.maximumBitrateKbps:20000"));
    return 0;
}
