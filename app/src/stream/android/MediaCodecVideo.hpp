#pragma once

// Android: the video chip decodes (MediaCodec) straight into pictures that
// OpenGL draws without copying them through memory. Software decoding stays
// as the fallback when a device cannot do this.

#if defined(__ANDROID__)

#include <atomic>
#include <cstdint>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

struct AImage;
struct AImageReader;
struct AMediaCodec;
struct ANativeWindow;
struct AHardwareBuffer;

namespace nxnow::android
{

// "video/avc", "video/hevc" or "video/av01".
const char* MimeForVideoFormat(int video_format);

// Whether the device decodes this type with its video chip, and not only
// with a software decoder. Asked once per type.
bool DecodesInHardware(const char* mime);

// The pictures' side: a queue of decoded pictures that OpenGL samples
// directly. The queue is made on any thread; Draw runs on the interface
// thread, which owns the OpenGL context.
class VideoSurface
{
  public:
    VideoSurface() = default;
    ~VideoSurface();
    VideoSurface(const VideoSurface&) = delete;
    VideoSurface& operator=(const VideoSurface&) = delete;

    // False when this device cannot share decoded pictures with OpenGL
    // (Android 7, or a missing driver feature).
    bool Create(int width, int height);
    ANativeWindow* Window() const { return window_; }

    // Draws the newest picture, or the last one again. False until a
    // picture has arrived. Black bars keep the picture's shape.
    bool Draw(bool& new_picture, int& picture_width, int& picture_height);

  private:
    struct CachedBuffer
    {
        AHardwareBuffer* buffer = nullptr;
        void* egl_image = nullptr;
        unsigned int texture = 0;
    };

    bool EnsureGl();
    const CachedBuffer* TextureFor(AHardwareBuffer* buffer);
    void ClearCache();
    void ReleaseGl();

    AImageReader* reader_ = nullptr;
    ANativeWindow* window_ = nullptr;
    AImage* current_image_ = nullptr;
    AImage* previous_image_ = nullptr;
    unsigned int current_texture_ = 0;
    float crop_[4] = {0.0f, 0.0f, 1.0f, 1.0f};
    int picture_width_ = 0;
    int picture_height_ = 0;

    bool gl_ready_ = false;
    bool gl_failed_ = false;
    unsigned int program_ = 0;
    unsigned int vbo_ = 0;
    unsigned int vao_ = 0;
    int uv_data_location_ = -1;
    int crop_location_ = -1;
    int texture_location_ = -1;
    std::vector<CachedBuffer> cache_;
};

// The decoder: access units in, pictures out to a VideoSurface.
class MediaCodecDecoder
{
  public:
    MediaCodecDecoder() = default;
    ~MediaCodecDecoder();
    MediaCodecDecoder(const MediaCodecDecoder&) = delete;
    MediaCodecDecoder& operator=(const MediaCodecDecoder&) = delete;

    // 0 when the video chip is ready.
    int Open(int video_format, int width, int height, int fps, ANativeWindow* window);
    // 0 once queued, negative when the access unit could not be decoded.
    int Submit(const uint8_t* data, int size);
    void Close();

    uint64_t DecodedFrames() const { return decoded_.load(std::memory_order_relaxed); }
    const std::string& Name() const { return name_; }

  private:
    int Queue(const uint8_t* data, size_t size, uint32_t flags);
    void OutputLoop();

    AMediaCodec* codec_ = nullptr;
    bool hevc_ = false;
    bool av1_ = false;
    std::string name_;
    std::vector<uint8_t> parameter_sets_;
    int64_t next_pts_us_ = 0;
    int frame_interval_us_ = 16667;
    std::mutex codec_mutex_;
    std::thread output_thread_;
    std::atomic<bool> running_ {false};
    std::atomic<uint64_t> decoded_ {0};
    std::atomic<uint64_t> input_timeouts_ {0};
};

} // namespace nxnow::android

#endif
