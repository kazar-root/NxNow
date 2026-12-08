#pragma once

#include "decode_recovery_state.hpp"
#include "stream/video_codec_choice.hpp"

#include <cstddef>
#include <cstdint>

namespace nxnow::webrtc
{
namespace detail
{

// Reads the first Exp-Golomb values of a slice header. The few bytes it
// needs are copied without their emulation-prevention bytes (00 00 03).
class SliceHeaderBits
{
public:
    SliceHeaderBits(const uint8_t* data, size_t size)
    {
        int zeros = 0;
        for (size_t i = 0; i < size && size_ < sizeof(bytes_); ++i) {
            if (zeros >= 2 && data[i] == 3) {
                zeros = 0;
                continue;
            }
            bytes_[size_++] = data[i];
            zeros = data[i] == 0 ? zeros + 1 : 0;
        }
    }

    bool ReadUnsignedExpGolomb(uint32_t& value)
    {
        int leading_zeros = 0;
        for (;;) {
            int bit = 0;
            if (!ReadBit(bit))
                return false;
            if (bit)
                break;
            if (++leading_zeros > 31)
                return false;
        }
        uint32_t suffix = 0;
        for (int i = 0; i < leading_zeros; ++i) {
            int bit = 0;
            if (!ReadBit(bit))
                return false;
            suffix = (suffix << 1) | static_cast<uint32_t>(bit);
        }
        value = ((1u << leading_zeros) - 1u) + suffix;
        return true;
    }

private:
    bool ReadBit(int& bit)
    {
        if (position_ >= size_ * 8)
            return false;
        bit = (bytes_[position_ / 8] >> (7 - position_ % 8)) & 1;
        ++position_;
        return true;
    }

    uint8_t bytes_[16] {};
    size_t size_ = 0;
    size_t position_ = 0;
};

inline size_t NextStartCode(const uint8_t* data, size_t size, size_t from)
{
    for (size_t i = from; i + 2 < size; ++i) {
        if (data[i] == 0 && data[i + 1] == 0 && data[i + 2] == 1)
            return i;
    }
    return size;
}

} // namespace detail

// What an Annex B access unit can do for a decoder waiting to resynchronise:
// an IDR, a picture made only of intra slices, or a P-frame.
inline DecodeRecoveryState::Picture ClassifyH264AccessUnit(const uint8_t* data, size_t size)
{
    using Picture = DecodeRecoveryState::Picture;
    if (!data || size < 4)
        return Picture::Predicted;

    bool any_slice = false;
    bool all_intra = true;
    size_t start_code = detail::NextStartCode(data, size, 0);
    while (start_code < size) {
        const size_t nal = start_code + 3;
        size_t next = detail::NextStartCode(data, size, nal);
        size_t end = next;
        // A four-byte start code leaves its first zero at the end of this unit.
        if (end < size && end > nal && data[end - 1] == 0)
            --end;
        if (nal < end) {
            const int type = data[nal] & 0x1f;
            if (type == 5)
                return Picture::Idr;
            if (type == 1) {
                any_slice = true;
                detail::SliceHeaderBits bits(data + nal + 1, end - nal - 1);
                uint32_t first_mb = 0;
                uint32_t slice_type = 0;
                // slice_type 2 and 7 are I, 4 and 9 are SI.
                if (!bits.ReadUnsignedExpGolomb(first_mb) ||
                    !bits.ReadUnsignedExpGolomb(slice_type) ||
                    (slice_type % 5 != 2 && slice_type % 5 != 4)) {
                    all_intra = false;
                }
            }
        }
        start_code = next;
    }
    return any_slice && all_intra ? Picture::Intra : Picture::Predicted;
}

// H.265: a random access picture (BLA, IDR or CRA) lets a decoder start over.
inline DecodeRecoveryState::Picture ClassifyH265AccessUnit(const uint8_t* data, size_t size)
{
    using Picture = DecodeRecoveryState::Picture;
    if (!data || size < 5)
        return Picture::Predicted;

    size_t start_code = detail::NextStartCode(data, size, 0);
    while (start_code < size) {
        const size_t nal = start_code + 3;
        if (nal < size) {
            const int type = (data[nal] >> 1) & 0x3f;
            if (type >= 16 && type <= 23)
                return Picture::Idr;
        }
        start_code = detail::NextStartCode(data, size, nal);
    }
    return Picture::Predicted;
}

// AV1: a key frame. With its sequence header a decoder can start over on it;
// without one it still ends a wait, on the decoder as it is.
inline DecodeRecoveryState::Picture ClassifyAv1TemporalUnit(const uint8_t* data, size_t size)
{
    using Picture = DecodeRecoveryState::Picture;
    bool sequence_header = false;
    bool key_frame = false;
    size_t offset = 0;
    while (data && offset < size) {
        const uint8_t header = data[offset];
        if (header & 0x80)
            break;
        const int type = (header >> 3) & 0x0f;
        const bool has_extension = (header >> 2) & 1;
        const bool has_size = (header >> 1) & 1;
        size_t position = offset + 1 + (has_extension ? 1 : 0);
        if (position > size)
            break;

        size_t obu_size = size - position;
        if (has_size) {
            uint64_t value = 0;
            size_t length = 0;
            while (length < 8 && position + length < size) {
                const uint8_t byte = data[position + length];
                value |= static_cast<uint64_t>(byte & 0x7f) << (7 * length);
                ++length;
                if ((byte & 0x80) == 0)
                    break;
            }
            if (length == 0 || (data[position + length - 1] & 0x80) != 0)
                break;
            position += length;
            if (value > size - position)
                break;
            obu_size = static_cast<size_t>(value);
        }

        if (type == 1)
            sequence_header = true;
        // Frame header or frame: show_existing_frame (1 bit), frame_type (2).
        if ((type == 3 || type == 6) && obu_size > 0) {
            const uint8_t first = data[position];
            if ((first & 0x80) == 0 && ((first >> 5) & 0x03) == 0)
                key_frame = true;
        }
        offset = position + obu_size;
    }
    if (key_frame)
        return sequence_header ? Picture::Idr : Picture::Intra;
    return Picture::Predicted;
}

inline DecodeRecoveryState::Picture ClassifyAccessUnit(
    video::VideoCodec codec, const uint8_t* data, size_t size)
{
    switch (codec) {
        case video::VideoCodec::H265:
            return ClassifyH265AccessUnit(data, size);
        case video::VideoCodec::AV1:
            return ClassifyAv1TemporalUnit(data, size);
        case video::VideoCodec::H264:
            break;
    }
    return ClassifyH264AccessUnit(data, size);
}

} // namespace nxnow::webrtc
