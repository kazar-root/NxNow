#include "webrtc_session.hpp"
#include "stream/audio/AudioRtpUtils.hpp"
#include "stream/DecodeQueuePolicy.hpp"
#include "stream_mode_policy.hpp"
#include "stream_thread_priority.hpp"
#include "stream/ffmpeg/AVFrameHolder.hpp"
#include "h264_access_unit.hpp"
#include "internal.hpp"

#include <jansson.h>
#include <algorithm>
#include <chrono>
#include <cstring>
#include <thread>

using namespace nxnow::webrtc::internal;


void WebRtcSession::start_decoder_worker() {
    if (decoder_running_.exchange(true))
        return;

    decoder_thread_ = std::thread(&WebRtcSession::decoder_loop, this);
    AppendStreamLog("DECODE worker_started");
}

void WebRtcSession::decoder_loop() {
#if defined(NXNOW_MOBILE)
    nxnow::RaiseStreamThreadPriority(nxnow::StreamThread::Video);
#endif
    for (;;) {
        DecodeUnit unit;
        bool reset_decoder = false;
        {
            std::unique_lock<std::mutex> lock(decoder_queue_mutex_);
            decoder_queue_cv_.wait(lock, [this] {
                return !decoder_running_.load(std::memory_order_acquire) || !decoder_queue_.empty();
            });
            if (!decoder_running_.load(std::memory_order_acquire))
                break;

            unit = std::move(decoder_queue_.front());
            decoder_queue_.pop_front();
            if (!decoder_recovery_.is_current(unit.generation)) {
                decoder_queue_drops_++;
                recycle_decode_buffer_locked(std::move(unit.data));
                continue;
            }
            reset_decoder = decoder_recovery_.take_decoder_reset();
        }

        const auto decode_started_at = std::chrono::steady_clock::now();
        const uint64_t queue_wait_us = unit.enqueued_at.time_since_epoch().count() == 0 ? 0 :
            static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::microseconds>(
                decode_started_at - unit.enqueued_at).count());
        RecordLatency(queue_wait_buckets_, queue_wait_us);
        AtomicMax(queue_wait_us_max_, queue_wait_us);

        if (reset_decoder && decoder_ && !decoder_->uses_hardware_frames())
            decoder_->reset_stream();

        int decode_result = decoder_
            ? decoder_->submit_decode_unit(unit.data.data(), static_cast<int>(unit.data.size()), unit.rtp_timestamp)
            : -1;
        // Counted from the last look, not from this access unit: MediaCodec
        // hands pictures out on its own thread, between two access units.
        const uint64_t frames_now = decoder_ ? decoder_->decoded_frame_count() : 0;
        if (frames_now < decoder_frames_seen_)
            decoder_frames_seen_ = 0;
        int decoded_frames = static_cast<int>(frames_now - decoder_frames_seen_);
        decoder_frames_seen_ = frames_now;
#if defined(__ANDROID__)
        // Safety net: a video chip that shows nothing 4 seconds after the
        // first keyframe hands over to software decoding for this session.
        if (android_hw_active_.load(std::memory_order_acquire)) {
            mediacodec_idr_seen_ = mediacodec_idr_seen_ || unit.idr;
            if (mediacodec_idr_seen_ && ++mediacodec_units_ >= 240 &&
                (frames_now == 0 || presented_frames_.load(std::memory_order_relaxed) == 0)) {
                AppendStreamLog("VIDEO mediacodec_fallback decoded=" + std::to_string(frames_now) +
                                " presented=" + std::to_string(presented_frames_.load()));
                android_hw_active_.store(false, std::memory_order_release);
                mediacodec_fallback_used_.store(true, std::memory_order_relaxed);
                decoder_setup_result_ = setup_video_decoder(nxnow::video::VideoCodec::H264, true);
                decoder_frames_seen_ = 0;
                decoded_frames = 0;
                decode_result = -1; // a fresh keyframe for the new decoder
            }
        }
#endif
        const uint64_t decode_us = static_cast<uint64_t>(
            std::chrono::duration_cast<std::chrono::microseconds>(
                std::chrono::steady_clock::now() - decode_started_at).count());
        {
            std::lock_guard<std::mutex> lock(decoder_queue_mutex_);
            if (decoder_recovery_.complete(unit.generation, decode_result >= 0) ==
                nxnow::webrtc::DecodeRecoveryState::Completion::Failed) {
                decoder_queue_drops_ += static_cast<int>(decoder_queue_.size());
                clear_decoder_queue_locked();
            }
        }
        decode_us_total_.fetch_add(decode_us, std::memory_order_relaxed);
        RecordLatency(decode_latency_buckets_, decode_us);
        AtomicMax(decode_us_max_, decode_us);

        const int access_unit_count = packets_received_.load();
        if (decoded_frames > 0) {
            last_decoded_frame_at_us_.store(NowUs(), std::memory_order_release);
            const int frame_count = frames_decoded_.fetch_add(decoded_frames) + decoded_frames;
            if (!first_decoded_frame_logged_) {
                first_decoded_frame_logged_ = true;
                AppendStreamLog("DECODE first_frame frames=" + std::to_string(frame_count) +
                                " accessUnits=" + std::to_string(access_unit_count)
#if defined(PLATFORM_IOS)
                                + " source=" + std::string(decoder_ ? decoder_->last_frame_source() : "none")
#endif
                                );
            } else if (frame_count - last_logged_frame_count_.load(std::memory_order_relaxed) >= 120) {
                AppendStreamLog("DECODE frame_progress frames=" + std::to_string(frame_count) +
                                " accessUnits=" + std::to_string(access_unit_count));
                last_logged_frame_count_.store(frame_count, std::memory_order_relaxed);
            }
        }
        if (decode_result < 0) {
            const int error_count = decode_errors_.fetch_add(1) + 1;
            if (error_count <= 5 ||
                error_count - last_logged_decode_error_count_.load(std::memory_order_relaxed) >= 20) {
                AppendStreamLog("DECODE error count=" + std::to_string(error_count) +
                                " accessUnit=" + std::to_string(access_unit_count) +
                                " size=" + std::to_string(unit.data.size()) +
                                " idr=" + std::to_string(unit.idr ? 1 : 0) +
                                " preview=" + HexPreview(unit.data.data(), unit.data.size()));
                last_logged_decode_error_count_.store(error_count, std::memory_order_relaxed);
            }
        }

        {
            std::lock_guard<std::mutex> queue_lock(decoder_queue_mutex_);
            recycle_decode_buffer_locked(std::move(unit.data));
        }
    }

    AppendStreamLog("DECODE worker_stopped");
}

void WebRtcSession::recycle_decode_buffer_locked(std::vector<uint8_t>&& buffer) {
    constexpr size_t kPoolLimit = 8;
    constexpr size_t kMaximumReusableCapacity = 2 * 1024 * 1024;
    if (decoder_buffer_pool_.size() >= kPoolLimit ||
        buffer.capacity() > kMaximumReusableCapacity) {
        return;
    }
    buffer.clear();
    decoder_buffer_pool_.push_back(std::move(buffer));
}

void WebRtcSession::clear_decoder_queue_locked() {
    while (!decoder_queue_.empty()) {
        recycle_decode_buffer_locked(std::move(decoder_queue_.front().data));
        decoder_queue_.pop_front();
    }
}

void WebRtcSession::enqueue_decode_unit(const uint8_t* data, size_t size, uint32_t rtp_timestamp) {
    if (!data || size == 0 || !decoder_running_.load(std::memory_order_acquire))
        return;

    const auto picture = nxnow::webrtc::ClassifyAccessUnit(video_codec_, data, size);
    const bool idr = picture == nxnow::webrtc::DecodeRecoveryState::Picture::Idr;
    uint64_t resumed_without_idr = 0;
    long long recovered_after_ms = -1;
    {
        std::lock_guard<std::mutex> lock(decoder_queue_mutex_);

        const auto tuning = nxnow::video::ResolveStreamMode(settings_.stream_mode, settings_.fps);
        const size_t kMaxQueuedAccessUnits = tuning.maximum_queued_units;
        const auto now = std::chrono::steady_clock::now();
        const bool stale_backlog = !decoder_queue_.empty() &&
            now - decoder_queue_.front().enqueued_at >=
                std::chrono::milliseconds(tuning.maximum_queue_delay_ms);
        if (stale_backlog || decoder_queue_.size() >= kMaxQueuedAccessUnits) {
            decoder_queue_drops_ += static_cast<int>(decoder_queue_.size());
            clear_decoder_queue_locked();
            decoder_recovery_.require_resync(now);
        }

        const uint64_t resumed_before = decoder_recovery_.resumed_without_idr();
        const bool was_waiting = decoder_recovery_.waiting_for_idr();
        const auto generation = decoder_recovery_.admit(picture, now);
        if (!generation) {
            decoder_queue_drops_++;
            return;
        }
        if (was_waiting && picture != nxnow::webrtc::DecodeRecoveryState::Picture::Predicted)
            recovered_after_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                now - decoder_recovery_.resync_started_at()).count();
        if (decoder_recovery_.resumed_without_idr() != resumed_before)
            resumed_without_idr = decoder_recovery_.resumed_without_idr();

        std::vector<uint8_t> buffer;
        if (!decoder_buffer_pool_.empty()) {
            buffer = std::move(decoder_buffer_pool_.front());
            decoder_buffer_pool_.pop_front();
            decoder_buffer_reuses_.fetch_add(1, std::memory_order_relaxed);
        } else {
            decoder_buffer_allocations_.fetch_add(1, std::memory_order_relaxed);
        }
        buffer.resize(size);
        std::memcpy(buffer.data(), data, size);
        decoder_queue_.push_back({
            std::move(buffer), idr, rtp_timestamp,
            now, *generation
        });
        AtomicMax(decoder_queue_high_water_, decoder_queue_.size());
        decoder_queue_cv_.notify_one();
    }

#if defined(NXNOW_MOBILE)
    // Once per lost picture: how long the picture stayed frozen.
    if (recovered_after_ms >= 0) {
        AppendStreamLog(std::string("DECODE recovered by=") + (idr ? "idr" : "intra") +
                        " waitMs=" + std::to_string(recovered_after_ms) +
                        " packets=" + std::to_string(packets_received_.load()) +
                        " frames=" + std::to_string(frames_decoded_.load()));
    }
#else
    (void)recovered_after_ms;
#endif

    // Once per lost picture at most: the wait for an IDR has to end first.
    if (resumed_without_idr != 0) {
        AppendStreamLog("DECODE resume_without_idr count=" + std::to_string(resumed_without_idr) +
                        " waitMs=" + std::to_string(
                            nxnow::webrtc::DecodeRecoveryState::kMaximumIdrWait.count()) +
                        " packets=" + std::to_string(packets_received_.load()) +
                        " frames=" + std::to_string(frames_decoded_.load()));
    }
}


void WebRtcSession::draw(NVGcontext* vg, int width, int height, AVFrame* frame, uint64_t generation) {
    if (renderer_ && frame) {
        rendered_video_width_.store(frame->width, std::memory_order_relaxed);
        rendered_video_height_.store(frame->height, std::memory_order_relaxed);
        const auto render_started_at = std::chrono::steady_clock::now();
        last_rendered_video_pts_.store(frame->pts);
        renderer_->drawLatest(vg, width, height, frame, VIDEO_FORMAT_H264, generation);
        const uint64_t render_us = static_cast<uint64_t>(
            std::chrono::duration_cast<std::chrono::microseconds>(
                std::chrono::steady_clock::now() - render_started_at).count());
        render_us_total_.fetch_add(render_us, std::memory_order_relaxed);
        RecordLatency(render_latency_buckets_, render_us);
        AtomicMax(render_us_max_, render_us);
        const uint64_t previous_generation = last_presented_generation_.exchange(generation);
        if (generation != 0 && generation != previous_generation)
            presented_frames_.fetch_add(1, std::memory_order_relaxed);
    }
}


#if defined(__ANDROID__)
bool WebRtcSession::draw_android_video() {
    if (!android_surface_ || !android_hw_active_.load(std::memory_order_acquire))
        return false;
    const auto render_started_at = std::chrono::steady_clock::now();
    bool new_picture = false;
    int picture_width = 0;
    int picture_height = 0;
    if (!android_surface_->Draw(new_picture, picture_width, picture_height))
        return false;
    rendered_video_width_.store(picture_width, std::memory_order_relaxed);
    rendered_video_height_.store(picture_height, std::memory_order_relaxed);
    const uint64_t render_us = static_cast<uint64_t>(
        std::chrono::duration_cast<std::chrono::microseconds>(
            std::chrono::steady_clock::now() - render_started_at).count());
    render_us_total_.fetch_add(render_us, std::memory_order_relaxed);
    RecordLatency(render_latency_buckets_, render_us);
    AtomicMax(render_us_max_, render_us);
    if (new_picture)
        presented_frames_.fetch_add(1, std::memory_order_relaxed);
    return true;
}
#endif

void WebRtcSession::maybe_request_startup_keyframe_retry() {
    if (!pc_ || !peer_completed_seen_ || frames_decoded_.load() > 0)
        return;

    const PeerConnectionState state = peer_connection_get_state(pc_);
    if (state != PEER_CONNECTION_COMPLETED)
        return;

    const auto now = std::chrono::steady_clock::now();
    if (last_startup_keyframe_request_.time_since_epoch().count() != 0 &&
        now - last_startup_keyframe_request_ < std::chrono::seconds(3)) {
        return;
    }

    if (keyframe_request_attempts_ >= 5)
        return;

    last_startup_keyframe_request_ = now;
    request_keyframe("startup_no_video");
}

void WebRtcSession::maybe_recover_decode_stall() {
    const uint64_t last_decoded_us = last_decoded_frame_at_us_.load(std::memory_order_acquire);
    if (!pc_ || frames_decoded_.load() == 0 || last_decoded_us == 0) {
        return;
    }

    const auto now = std::chrono::steady_clock::now();
    const uint64_t now_us = NowUs();
    const uint64_t stalled_ms = now_us >= last_decoded_us ? (now_us - last_decoded_us) / 1000 : 0;
    if (stalled_ms < 1500)
        return;

    if (last_decode_stall_request_at_.time_since_epoch().count() != 0 &&
        now - last_decode_stall_request_at_ < std::chrono::seconds(2)) {
        return;
    }

    // A completed connection can still stop producing complete H.264 pictures.
    // Ask for a fresh IDR promptly, but never flood the signaling channel.
    last_decode_stall_request_at_ = now;
    AppendStreamLog("DECODE timeoutMs=" + std::to_string(stalled_ms) +
                    " packets=" + std::to_string(packets_received_.load()) +
                    " frames=" + std::to_string(frames_decoded_.load()));
    {
        std::lock_guard<std::mutex> queue_lock(decoder_queue_mutex_);
        decoder_queue_drops_ += static_cast<int>(decoder_queue_.size());
        clear_decoder_queue_locked();
        decoder_recovery_.require_resync();
    }
    request_keyframe("decode_timeout");
}

void WebRtcSession::maybe_recover_rtp_damage() {
    if (!pc_)
        return;
    PeerVideoRtpStats stats {};
    if (peer_connection_get_video_rtp_stats(pc_, &stats) != 0 ||
        stats.access_units_dropped <= last_rtp_access_units_dropped_) {
        return;
    }

    const uint32_t newly_dropped = stats.access_units_dropped - last_rtp_access_units_dropped_;
    last_rtp_access_units_dropped_ = stats.access_units_dropped;
    const auto now = std::chrono::steady_clock::now();
    if (last_rtp_damage_request_at_.time_since_epoch().count() == 0 ||
        now - last_rtp_damage_request_at_ >= std::chrono::seconds(1)) {
        last_rtp_damage_request_at_ = now;
        AppendStreamLog("RTP damage auDroppedNew/total=" + std::to_string(newly_dropped) +
                        "/" + std::to_string(stats.access_units_dropped) +
                        " gaps=" + std::to_string(stats.sequence_gaps) +
                        " reordered=" + std::to_string(stats.reordered_packets) +
                        " late=" + std::to_string(stats.late_packets_dropped) +
                        " forced=" + std::to_string(stats.forced_sequence_skips));
    }
    // Once a reference picture is missing, subsequent P frames are not safe to
    // display on either backend. Hold the previous good frame and resume from
    // an IDR; only the software decoder is flushed because Deko3D can still own
    // references to NVDEC output surfaces.
    std::lock_guard<std::mutex> queue_lock(decoder_queue_mutex_);
    if (!decoder_recovery_.waiting_for_idr()) {
        decoder_queue_drops_ += static_cast<int>(decoder_queue_.size());
        clear_decoder_queue_locked();
        decoder_recovery_.require_resync();
    }
    // Do not flush healthy queued frames or request an IDR for every damaged
    // access unit. Large IDRs amplify packet bursts and previously created a
    // self-sustaining PLI/loss loop. maybe_recover_decode_stall() remains the
    // authoritative recovery path when output actually stops.
}


void WebRtcSession::request_keyframe(const char* reason) {
    const auto now = std::chrono::steady_clock::now();
#if defined(NXNOW_MOBILE)
    // Shorter than the 1 s the decoder waits for an IDR: a loss right after
    // a request (often the IDR burst itself, damaged on Wi-Fi) gets its own
    // request in time instead of ending on P-frames with smeared pictures.
    constexpr auto kMinimumPliInterval = std::chrono::milliseconds(600);
#else
    constexpr auto kMinimumPliInterval = std::chrono::milliseconds(1500);
#endif
    if (last_keyframe_request_at_.time_since_epoch().count() != 0 &&
        now - last_keyframe_request_at_ < kMinimumPliInterval) {
        // Keep one coalesced request pending. poll() will retry it after the
        // cooldown instead of flooding the server with expensive IDR frames.
        std::lock_guard<std::mutex> queue_lock(decoder_queue_mutex_);
        decoder_recovery_.defer_keyframe_request();
        return;
    }

    last_keyframe_request_at_ = now;
    keyframe_request_attempts_++;
    const int pli_result = pc_ ? peer_connection_request_video_keyframe(pc_) : -1;
    AppendStreamLog("KEYFRAME request reason=" + std::string(reason ? reason : "switch_stream") +
                    " attempt=" + std::to_string(keyframe_request_attempts_) +
                    " rtcpPli=" + std::to_string(pli_result) +
                    " packets=" + std::to_string(packets_received_.load()) +
                    " frames=" + std::to_string(frames_decoded_.load()) +
                    " backlog=" + std::to_string(std::max(0, packets_received_.load() - frames_decoded_.load())));

    if (pli_result >= 0 || !signaling_client_ || remote_peer_id_ <= 0)
        return;

    // Keep the legacy signaling request as a fallback until the video SSRC is known.
    json_t* req = json_object();
    json_object_set_new(req, "type", json_string("request_keyframe"));
    json_object_set_new(req, "reason", json_string(reason ? reason : "switch_stream"));
    json_object_set_new(req, "backlogFrames", json_integer(std::max(0, packets_received_.load() - frames_decoded_.load())));
    json_object_set_new(req, "attempt", json_integer(keyframe_request_attempts_));
    send_peer_payload(req);
    json_decref(req);
}

void WebRtcSession::on_video_packet(const PeerVideoPacket& packet) {
    const uint8_t* data = packet.data;
    const size_t size = packet.size;
    maybe_recover_rtp_damage();
    last_video_packet_at_us_.store(NowUs(), std::memory_order_release);
    video_access_unit_bytes_.fetch_add(size, std::memory_order_relaxed);
    AtomicMax(video_access_unit_max_bytes_, static_cast<uint64_t>(size));
    if (video_ssrc_ != packet.ssrc) {
        video_ssrc_ = packet.ssrc;
        have_video_sender_report_ = false;
        if (const auto* report = sender_reports_.find(video_ssrc_)) {
            video_sr_ntp_us_ = report->ntp_us;
            video_sr_rtp_timestamp_ = report->rtp_timestamp;
            have_video_sender_report_ = true;
        }
    }
    const int packet_count = packets_received_.fetch_add(1) + 1;
    if (!first_video_packet_logged_) {
        first_video_packet_logged_ = true;
        AppendStreamLog("VIDEO first_access_unit size=" + std::to_string(size) +
                        " codec=" + nxnow::video::VideoCodecName(video_codec_) +
                        " idr=" + std::to_string(
                            (video_codec_ == nxnow::video::VideoCodec::H264
                                 ? ContainsH264Idr(data, size)
                                 : nxnow::webrtc::ClassifyAccessUnit(video_codec_, data, size) ==
                                       nxnow::webrtc::DecodeRecoveryState::Picture::Idr) ? 1 : 0) +
                        " preview=" + HexPreview(data, size));
        log_stream_summary("first_video_packet");
    } else if (packet_count - last_logged_packet_count_ >= 120) {
        AppendStreamLog("VIDEO access_unit_progress units=" + std::to_string(packet_count) +
                        " size=" + std::to_string(size) +
                        " frames=" + std::to_string(frames_decoded_.load()) +
                        " decodeErrors=" + std::to_string(decode_errors_.load()) +
                        " queueDrops=" + std::to_string(decoder_queue_drops_.load()));
        last_logged_packet_count_ = packet_count;
    }

    enqueue_decode_unit(data, size, packet.timestamp);
}

void WebRtcSession::on_audio_packet(const PeerAudioPacket& packet) {
    const bool new_audio_ssrc = audio_ssrc_ != packet.ssrc;
    audio_ssrc_ = packet.ssrc;
    if (audio_) {
        audio_->submit(packet);
        if (new_audio_ssrc) {
            if (const auto* report = sender_reports_.find(audio_ssrc_))
                audio_->set_sender_report(report->ssrc, report->ntp_us, report->rtp_timestamp);
        }
    }
}

void WebRtcSession::on_rtp_sender_report(uint32_t ssrc, uint64_t ntp_us, uint32_t rtp_timestamp) {
    std::lock_guard<std::recursive_mutex> lock(peer_mutex_);
    sender_reports_.remember({ssrc, ntp_us, rtp_timestamp}, audio_ssrc_, video_ssrc_);

    if (ssrc == audio_ssrc_ && audio_)
        audio_->set_sender_report(ssrc, ntp_us, rtp_timestamp);
    if (ssrc == video_ssrc_) {
        video_sr_ntp_us_ = ntp_us;
        video_sr_rtp_timestamp_ = rtp_timestamp;
        have_video_sender_report_ = true;
    }
}

int64_t WebRtcSession::video_target_rtp_timestamp() const {
    std::lock_guard<std::recursive_mutex> lock(peer_mutex_);
    if (!audio_ || !audio_->is_playing() || !have_video_sender_report_)
        return AV_NOPTS_VALUE;
    const int64_t audio_ntp = audio_->playback_ntp_us();
    if (audio_ntp < 0)
        return AV_NOPTS_VALUE;
    return nxnow::audio::RtpTimestampAtNtp(
        video_sr_rtp_timestamp_, static_cast<int64_t>(video_sr_ntp_us_), audio_ntp, 90000);
}
