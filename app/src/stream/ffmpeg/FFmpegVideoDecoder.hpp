#pragma once
#include "IFFmpegVideoDecoder.hpp"
#include "AVFrameHolder.hpp"
#include <memory>
#include <string>

#if defined(__ANDROID__)
namespace nxnow::android { class MediaCodecDecoder; }
#endif

class FFmpegVideoDecoder : public IFFmpegVideoDecoder {
  public:
    explicit FFmpegVideoDecoder(std::string image_quality_mode);
    ~FFmpegVideoDecoder();

    int setup(int video_format, int width, int height, int redraw_rate,
              void* context, int dr_flags) override;
    void cleanup() override;
    int submit_decode_unit(uint8_t* indata, int inlen, int64_t pts = AV_NOPTS_VALUE) override;
    void reset_stream();
    int capabilities() const override;
    VideoDecodeStats* video_decode_stats() override;
    bool uses_hardware_frames() const override { return m_uses_hardware_frames; }
    uint64_t decoded_frame_count() const;
    // iPhone and iPad: VideoToolbox was asked for, and whether the last
    // picture really came out of it (FFmpeg falls back to software alone).
    bool uses_videotoolbox() const { return m_videotoolbox; }
    const char* last_frame_source() const
    {
        return m_last_frame_shared ? "videotoolbox-shared" : m_last_frame_hardware ? "videotoolbox" : "software";
    }
#if defined(__ANDROID__)
    // Android: where MediaCodec draws its pictures (set before setup).
    void set_android_window(void* window) { m_android_window = window; }
    bool uses_mediacodec() const { return m_mediacodec != nullptr; }
    std::string mediacodec_name() const;
#endif

  private:
    std::string image_quality_mode_;
    int decode();
    AVFrame* get_frame(bool native_frame, int& decode_error);

    AVPacket* m_packet = nullptr;
    AVBufferRef *hw_device_ctx = nullptr;
    const AVCodec* m_decoder = nullptr;
    AVCodecContext* m_decoder_context = nullptr;
    AVFrame *tmp_frame = nullptr;
    AVFrame** m_frames = nullptr;
    int m_frames_size = 0;

    int m_stream_fps = 0;
    int m_frames_in = 0;
    uint64_t m_frames_out = 0;
    int m_corrupt_frames_dropped = 0;
    int m_current_frame = 0, m_next_frame = 0;
    uint32_t m_last_frame = 0;

    VideoDecodeStats m_video_decode_stats_progress = {};
    VideoDecodeStats m_video_decode_stats_cache = {};
    uint64_t timeCount = 0;

    AVFrame* m_frame = nullptr;
    bool m_uses_hardware_frames = false;
    bool m_videotoolbox = false;
    bool m_last_frame_hardware = false;
    bool m_last_frame_shared = false;
#if defined(__ANDROID__)
    void* m_android_window = nullptr;
    std::unique_ptr<nxnow::android::MediaCodecDecoder> m_mediacodec;
#endif
};
