#pragma once

#include <string_view>

namespace nxnow::video
{

// The codecs GeForce NOW can stream. Phones and tablets pick one in the
// settings; the Switch versions always use H.264.
enum class VideoCodec
{
    H264,
    H265,
    AV1,
};

// The name stored in the settings and logged.
inline const char* VideoCodecName(VideoCodec codec)
{
    switch (codec) {
        case VideoCodec::AV1:
            return "AV1";
        case VideoCodec::H265:
            return "H265";
        case VideoCodec::H264:
            break;
    }
    return "H264";
}

// The name shown to the player.
inline const char* VideoCodecLabel(VideoCodec codec)
{
    switch (codec) {
        case VideoCodec::AV1:
            return "AV1";
        case VideoCodec::H265:
            return "H.265";
        case VideoCodec::H264:
            break;
    }
    return "H.264";
}

inline VideoCodec ParseVideoCodec(std::string_view name)
{
    if (name == "AV1")
        return VideoCodec::AV1;
    if (name == "H265")
        return VideoCodec::H265;
    return VideoCodec::H264;
}

// The order of the setting: AV1, then H.265, then H.264, then AV1 again.
inline VideoCodec NextVideoCodec(VideoCodec codec)
{
    switch (codec) {
        case VideoCodec::AV1:
            return VideoCodec::H265;
        case VideoCodec::H265:
            return VideoCodec::H264;
        case VideoCodec::H264:
            break;
    }
    return VideoCodec::AV1;
}

// The codec asked for, or the next one down that the device decodes with its
// video chip: AV1, then H.265, then H.264, which every device decodes.
template <typename DecodesInHardware>
VideoCodec ResolveVideoCodec(VideoCodec wanted, DecodesInHardware&& decodes_in_hardware)
{
    if (wanted == VideoCodec::AV1 && decodes_in_hardware(VideoCodec::AV1))
        return VideoCodec::AV1;
    if (wanted != VideoCodec::H264 && decodes_in_hardware(VideoCodec::H265))
        return VideoCodec::H265;
    return VideoCodec::H264;
}

} // namespace nxnow::video
