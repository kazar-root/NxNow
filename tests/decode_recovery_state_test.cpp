#include "webrtc/decode_recovery_state.hpp"
#include "webrtc/h264_access_unit.hpp"

#include <cassert>
#include <cstdint>
#include <vector>

namespace
{

using State = nxnow::webrtc::DecodeRecoveryState;
using Picture = State::Picture;
using Completion = State::Completion;
using Clock = State::Clock;

void ResyncOrdering()
{
    const auto t0 = Clock::time_point {} + std::chrono::seconds(10);
    State state;
    assert(state.admit(false, t0));
    assert(!state.take_decoder_reset());
    assert(!state.take_keyframe_request());

    state.require_resync(t0);
    assert(state.waiting_for_idr());
    assert(!state.admit(false, t0));
    assert(state.take_keyframe_request());
    assert(!state.take_keyframe_request());
    state.defer_keyframe_request();
    assert(state.take_keyframe_request());

    const auto old_idr = state.admit(true, t0);
    assert(old_idr);
    assert(!state.waiting_for_idr());
    assert(state.admit(false, t0) == old_idr);
    state.defer_keyframe_request();
    assert(!state.take_keyframe_request());
    assert(state.take_decoder_reset());
    assert(!state.take_decoder_reset());

    state.require_resync(t0);
    assert(!state.is_current(*old_idr));
    assert(state.complete(*old_idr, true) == Completion::Stale);
    assert(state.waiting_for_idr());
    assert(!state.admit(false, t0));
    assert(state.take_keyframe_request());
    assert(state.take_decoder_reset());

    const auto new_idr = state.admit(true, t0);
    assert(new_idr && new_idr != old_idr);
    assert(state.admit(false, t0) == new_idr);
    assert(state.complete(*old_idr, false) == Completion::Stale);
    assert(state.is_current(*new_idr));
    assert(!state.take_decoder_reset());
    assert(!state.take_keyframe_request());
    assert(state.complete(*new_idr, true) == Completion::Accepted);
    assert(state.admit(false, t0) == new_idr);

    assert(state.complete(*new_idr, false) == Completion::Failed);
    assert(!state.is_current(*new_idr));
    assert(state.waiting_for_idr());
    assert(!state.admit(false));
    assert(state.take_decoder_reset());
    assert(state.take_keyframe_request());
    assert(state.complete(*new_idr, true) == Completion::Stale);
    assert(state.waiting_for_idr());

    const auto retry = state.admit(true);
    assert(retry && retry != new_idr);
    assert(state.admit(false) == retry);
    assert(state.complete(*retry, false) == Completion::Failed);
    assert(!state.admit(false));
    assert(state.take_keyframe_request());
    assert(state.resumed_without_idr() == 0);
}

// A still sign-in page: the server answers no keyframe request. The last
// good picture is held a moment, then P-frames resume on the same decoder.
void ResumesWithoutIdr()
{
    const auto t0 = Clock::time_point {} + std::chrono::seconds(10);
    const auto wait = State::kMaximumIdrWait;
    State state;
    const auto first = state.admit(Picture::Idr, t0);
    assert(first);

    state.require_resync(t0);
    assert(!state.admit(Picture::Predicted, t0 + wait - std::chrono::milliseconds(1)));
    assert(state.waiting_for_idr());
    assert(state.resumed_without_idr() == 0);

    const auto resumed = state.admit(Picture::Predicted, t0 + wait);
    assert(resumed && resumed != first);
    assert(!state.waiting_for_idr());
    assert(state.resumed_without_idr() == 1);
    // No flush: the decoder keeps the pictures these P-frames refer to.
    assert(!state.take_decoder_reset());
    assert(!state.take_keyframe_request());
    state.defer_keyframe_request();
    assert(!state.take_keyframe_request());
    assert(state.admit(Picture::Predicted, t0 + wait) == resumed);
    assert(state.complete(*resumed, true) == Completion::Accepted);

    // Each loss gets its own full wait, measured from its own resync.
    const auto t1 = t0 + std::chrono::seconds(5);
    state.require_resync(t1);
    assert(!state.admit(Picture::Predicted, t1 + std::chrono::milliseconds(100)));
    assert(state.admit(Picture::Predicted, t1 + wait));
    assert(state.resumed_without_idr() == 2);

    // An IDR within the wait still flushes, as before.
    const auto t2 = t1 + std::chrono::seconds(5);
    state.require_resync(t2);
    assert(state.admit(Picture::Idr, t2 + std::chrono::milliseconds(50)));
    assert(state.take_decoder_reset());
    assert(state.resumed_without_idr() == 2);
}

void IntraPictureEndsTheWait()
{
    const auto t0 = Clock::time_point {} + std::chrono::seconds(10);
    State state;
    state.require_resync(t0);
    const auto intra = state.admit(Picture::Intra, t0 + std::chrono::milliseconds(40));
    assert(intra);
    assert(!state.waiting_for_idr());
    assert(!state.take_decoder_reset());
    assert(!state.take_keyframe_request());
    assert(state.resumed_without_idr() == 0);
    assert(state.admit(Picture::Predicted, t0 + std::chrono::milliseconds(60)) == intra);
}

Picture Classify(const std::vector<uint8_t>& unit)
{
    return nxnow::webrtc::ClassifyH264AccessUnit(unit.data(), unit.size());
}

void ClassifiesAccessUnits()
{
    // first_mb_in_slice = 0 ("1"), slice_type = 7 ("0001000"): an I slice.
    const uint8_t i_slice_header = 0b10001000;
    // first_mb_in_slice = 0 ("1"), slice_type = 5 ("00110"): a P slice.
    const uint8_t p_slice_header = 0b10011000;

    assert(Classify({}) == Picture::Predicted);
    assert(Classify({0, 0, 0, 1, 0x65, 0x88, 0x80}) == Picture::Idr);
    // SPS, PPS then IDR, with three- and four-byte start codes.
    assert(Classify({0, 0, 0, 1, 0x67, 0x42, 0, 0, 1, 0x68, 0xce, 0, 0, 0, 1, 0x65, 0x88}) ==
           Picture::Idr);
    assert(Classify({0, 0, 0, 1, 0x41, p_slice_header, 0x10}) == Picture::Predicted);
    assert(Classify({0, 0, 0, 1, 0x41, i_slice_header, 0x10}) == Picture::Intra);
    // Two slices: both intra, or one of them predicted.
    assert(Classify({0, 0, 0, 1, 0x41, i_slice_header, 0x10,
                     0, 0, 0, 1, 0x41, 0x42, 0x3f}) == Picture::Intra);
    assert(Classify({0, 0, 0, 1, 0x41, i_slice_header, 0x10,
                     0, 0, 0, 1, 0x41, p_slice_header, 0x40}) == Picture::Predicted);
    // An SEI or an access unit delimiter alone is no picture.
    assert(Classify({0, 0, 0, 1, 0x09, 0xf0}) == Picture::Predicted);
    assert(Classify({0, 0, 0, 1, 0x06, 0x05, 0x01, 0x80}) == Picture::Predicted);
    // A truncated slice header is not taken for an intra picture.
    assert(Classify({0, 0, 0, 1, 0x41, 0x00}) == Picture::Predicted);
    // first_mb_in_slice = 4194303, then slice_type = 2 (I), written with two
    // emulation-prevention bytes. Read without removing them, slice_type
    // would come out as 770, a P slice.
    assert(Classify({0, 0, 0, 1, 0x41, 0x00, 0x00, 0x03, 0x02, 0x00, 0x00, 0x03, 0x03, 0x80}) ==
           Picture::Intra);
}

void ClassifiesH265AndAv1()
{
    using nxnow::video::VideoCodec;
    const auto h265 = [](const std::vector<uint8_t>& unit) {
        return nxnow::webrtc::ClassifyAccessUnit(VideoCodec::H265, unit.data(), unit.size());
    };
    const auto av1 = [](const std::vector<uint8_t>& unit) {
        return nxnow::webrtc::ClassifyAccessUnit(VideoCodec::AV1, unit.data(), unit.size());
    };

    // VPS, SPS, PPS then IDR_W_RADL (19); CRA (21); a trailing picture (1).
    assert(h265({0, 0, 0, 1, 0x40, 0x01, 0x0c, 0, 0, 0, 1, 0x42, 0x01, 0x01,
                 0, 0, 0, 1, 0x44, 0x01, 0xc1, 0, 0, 0, 1, 0x26, 0x01, 0xaf}) == Picture::Idr);
    assert(h265({0, 0, 0, 1, 0x2a, 0x01, 0xaf}) == Picture::Idr);
    assert(h265({0, 0, 0, 1, 0x02, 0x01, 0xd0}) == Picture::Predicted);
    assert(h265({}) == Picture::Predicted);

    // Temporal delimiter, sequence header, then a key frame (frame_type 0).
    assert(av1({0x12, 0x00, 0x0a, 0x03, 0x00, 0x00, 0x00, 0x32, 0x02, 0x10, 0xab}) == Picture::Idr);
    // A key frame without its sequence header ends a wait without a flush.
    assert(av1({0x12, 0x00, 0x32, 0x02, 0x10, 0xab}) == Picture::Intra);
    // An inter frame (frame_type 1), and a frame shown again.
    assert(av1({0x12, 0x00, 0x32, 0x02, 0x30, 0xab}) == Picture::Predicted);
    assert(av1({0x12, 0x00, 0x1a, 0x01, 0x80}) == Picture::Predicted);
    // A size running past the end is not read.
    assert(av1({0x12, 0x00, 0x32, 0x09, 0x10}) == Picture::Predicted);
    assert(av1({}) == Picture::Predicted);

    // H.264 still goes through its own classifier.
    assert(nxnow::webrtc::ClassifyAccessUnit(VideoCodec::H264, nullptr, 0) == Picture::Predicted);
}

} // namespace

int main()
{
    ResyncOrdering();
    ResumesWithoutIdr();
    IntraPictureEndsTheWait();
    ClassifiesAccessUnits();
    ClassifiesH265AndAv1();
}
