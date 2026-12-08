#pragma once

#include <chrono>
#include <cstdint>
#include <optional>
#include <utility>

namespace nxnow::webrtc
{

class DecodeRecoveryState
{
public:
    using Generation = uint64_t;
    using Clock = std::chrono::steady_clock;

    // If no IDR answers the keyframe request, waiting for one would freeze
    // the picture for the rest of the session (a still sign-in page sends
    // only small P-frames). Hold the last good picture this long at most,
    // then resume on P-frames.
    static constexpr std::chrono::milliseconds kMaximumIdrWait {1000};
#if defined(__SWITCH__)
    // The Switch versions keep waiting for an IDR, as they always have.
    static constexpr bool kResumesWithoutIdr = false;
#else
    static constexpr bool kResumesWithoutIdr = true;
#endif

    enum class Picture
    {
        Predicted,
        // Every slice intra, but not an IDR: a recovery point the server may
        // send instead of one.
        Intra,
        Idr,
    };

    enum class Completion
    {
        Accepted,
        Stale,
        Failed,
    };

    void require_resync(Clock::time_point now = Clock::now())
    {
        ++generation_;
        waiting_for_idr_ = true;
        reset_pending_ = true;
        keyframe_pending_ = true;
        resync_started_at_ = now;
    }

    std::optional<Generation> admit(Picture picture, Clock::time_point now = Clock::now())
    {
        if (waiting_for_idr_) {
            if (!kResumesWithoutIdr && picture != Picture::Idr)
                return std::nullopt;
            if (picture == Picture::Predicted && now - resync_started_at_ < kMaximumIdrWait)
                return std::nullopt;
            if (picture != Picture::Idr) {
                // Keep the decoder's reference pictures: flushed, it would
                // have nothing to predict these frames from and show none.
                // A missing frame is concealed with the previous picture.
                reset_pending_ = false;
                if (picture == Picture::Predicted)
                    ++resumed_without_idr_;
            }
            waiting_for_idr_ = false;
            keyframe_pending_ = false;
        }
        return generation_;
    }

    std::optional<Generation> admit(bool idr, Clock::time_point now = Clock::now())
    {
        return admit(idr ? Picture::Idr : Picture::Predicted, now);
    }

    bool is_current(Generation generation) const
    {
        return generation == generation_;
    }

    Completion complete(Generation generation, bool success)
    {
        if (!is_current(generation))
            return Completion::Stale;
        if (!success) {
            require_resync();
            return Completion::Failed;
        }
        return Completion::Accepted;
    }

    bool waiting_for_idr() const
    {
        return waiting_for_idr_;
    }

    bool take_decoder_reset()
    {
        return std::exchange(reset_pending_, false);
    }

    bool take_keyframe_request()
    {
        return std::exchange(keyframe_pending_, false);
    }

    void defer_keyframe_request()
    {
        if (waiting_for_idr())
            keyframe_pending_ = true;
    }

    // When the current (or last) wait for an IDR began.
    Clock::time_point resync_started_at() const
    {
        return resync_started_at_;
    }

    // How many times the wait ended on a P-frame because no IDR came.
    uint64_t resumed_without_idr() const
    {
        return resumed_without_idr_;
    }

private:
    Generation generation_ = 0;
    bool waiting_for_idr_ = false;
    bool reset_pending_ = false;
    bool keyframe_pending_ = false;
    Clock::time_point resync_started_at_ {};
    uint64_t resumed_without_idr_ = 0;
};

}
