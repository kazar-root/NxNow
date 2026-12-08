#if defined(__ANDROID__)

#include "MediaCodecVideo.hpp"

#include "../ffmpeg/IFFmpegVideoDecoder.hpp"
#include "../../stream_thread_priority.hpp"

#include <borealis.hpp>
#include <glad/glad.h>

#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <dlfcn.h>
#include <media/NdkImage.h>
#include <media/NdkImageReader.h>
#include <media/NdkMediaCodec.h>
#include <media/NdkMediaFormat.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>

#ifndef GL_TEXTURE_EXTERNAL_OES
#define GL_TEXTURE_EXTERNAL_OES 0x8D65
#endif

namespace nxnow::android
{
namespace
{
// Android 8 functions, looked up at run time: the app still starts on
// Android 7, which decodes in software.
struct HardwareBufferDesc
{
    uint32_t width;
    uint32_t height;
    uint32_t layers;
    uint32_t format;
    uint64_t usage;
    uint32_t stride;
    uint32_t rfu0;
    uint64_t rfu1;
};

constexpr int32_t kImageFormatPrivate = 0x22;              // AIMAGE_FORMAT_PRIVATE
constexpr uint64_t kUsageGpuSampledImage = 1ULL << 8;      // AHARDWAREBUFFER_USAGE_GPU_SAMPLED_IMAGE
constexpr EGLenum kEglNativeBufferAndroid = 0x3140;        // EGL_NATIVE_BUFFER_ANDROID
constexpr EGLint kEglImagePreserved = 0x30D2;              // EGL_IMAGE_PRESERVED_KHR

struct NdkApi
{
    media_status_t (*new_image_reader)(int32_t, int32_t, int32_t, uint64_t, int32_t, AImageReader**) = nullptr;
    media_status_t (*image_hardware_buffer)(const AImage*, AHardwareBuffer**) = nullptr;
    void (*describe_buffer)(const AHardwareBuffer*, HardwareBufferDesc*) = nullptr;
    void (*acquire_buffer)(AHardwareBuffer*) = nullptr;
    void (*release_buffer)(AHardwareBuffer*) = nullptr;
    media_status_t (*codec_name)(AMediaCodec*, char**) = nullptr;
    void (*release_codec_name)(AMediaCodec*, char*) = nullptr;
    bool images = false;
};

const NdkApi& Api()
{
    static const NdkApi api = [] {
        NdkApi loaded;
        void* media = dlopen("libmediandk.so", RTLD_NOW);
        void* window = dlopen("libnativewindow.so", RTLD_NOW);
        if (media) {
            loaded.new_image_reader = reinterpret_cast<decltype(loaded.new_image_reader)>(
                dlsym(media, "AImageReader_newWithUsage"));
            loaded.image_hardware_buffer = reinterpret_cast<decltype(loaded.image_hardware_buffer)>(
                dlsym(media, "AImage_getHardwareBuffer"));
            loaded.codec_name = reinterpret_cast<decltype(loaded.codec_name)>(
                dlsym(media, "AMediaCodec_getName"));
            loaded.release_codec_name = reinterpret_cast<decltype(loaded.release_codec_name)>(
                dlsym(media, "AMediaCodec_releaseName"));
        }
        if (window) {
            loaded.describe_buffer = reinterpret_cast<decltype(loaded.describe_buffer)>(
                dlsym(window, "AHardwareBuffer_describe"));
            loaded.acquire_buffer = reinterpret_cast<decltype(loaded.acquire_buffer)>(
                dlsym(window, "AHardwareBuffer_acquire"));
            loaded.release_buffer = reinterpret_cast<decltype(loaded.release_buffer)>(
                dlsym(window, "AHardwareBuffer_release"));
        }
        loaded.images = loaded.new_image_reader && loaded.image_hardware_buffer &&
                        loaded.describe_buffer && loaded.acquire_buffer && loaded.release_buffer;
        return loaded;
    }();
    return api;
}

std::string CodecName(AMediaCodec* codec)
{
    const NdkApi& api = Api();
    if (!codec || !api.codec_name)
        return {};
    char* name = nullptr;
    if (api.codec_name(codec, &name) != AMEDIA_OK || !name)
        return {};
    std::string result(name);
    if (api.release_codec_name)
        api.release_codec_name(codec, name);
    return result;
}

bool IsSoftwareCodec(const std::string& name)
{
    return name.rfind("OMX.google.", 0) == 0 || name.rfind("c2.android.", 0) == 0 ||
           name.rfind("c2.google.", 0) == 0 || name.rfind("OMX.ffmpeg.", 0) == 0;
}

// Annex B start code at or after `from`: its offset (or `size`) and length.
size_t FindStartCode(const uint8_t* data, size_t size, size_t from, size_t& length)
{
    for (size_t i = from; i + 3 <= size; i++) {
        if (data[i] != 0 || data[i + 1] != 0)
            continue;
        if (data[i + 2] == 1) {
            length = 3;
            return i;
        }
        if (i + 4 <= size && data[i + 2] == 0 && data[i + 3] == 1) {
            length = 4;
            return i;
        }
    }
    length = 0;
    return size;
}

// The parameter sets (VPS, SPS, PPS) in front of a keyframe's slices.
std::vector<uint8_t> ParameterSets(const uint8_t* data, size_t size, bool hevc)
{
    static constexpr uint8_t kStartCode[] = {0, 0, 0, 1};
    std::vector<uint8_t> sets;
    size_t code = 0;
    size_t start = FindStartCode(data, size, 0, code);
    while (start < size) {
        const size_t nal = start + code;
        if (nal >= size)
            break;
        size_t next_code = 0;
        const size_t next = FindStartCode(data, size, nal, next_code);
        const int type = hevc ? (data[nal] >> 1) & 0x3F : data[nal] & 0x1F;
        const bool slice = hevc ? type < 32 : type >= 1 && type <= 5;
        if (slice)
            break;
        const bool parameter_set = hevc ? type >= 32 && type <= 34 : type == 7 || type == 8;
        if (parameter_set) {
            sets.insert(sets.end(), std::begin(kStartCode), std::end(kStartCode));
            sets.insert(sets.end(), data + nal, data + next);
        }
        start = next;
        code = next_code;
    }
    return sets;
}

const char* kVertexShader = R"glsl(
attribute vec2 position;
varying highp vec2 tex_position;
void main() {
    gl_Position = vec4(position, 1.0, 1.0);
    tex_position = vec2(position.x * 0.5 + 0.5, 0.5 - position.y * 0.5);
}
)glsl";

// The driver converts the decoder's YUV to RGB while sampling.
const char* kFragmentShader = R"glsl(
#extension GL_OES_EGL_image_external : require
precision mediump float;
uniform samplerExternalOES picture;
uniform highp vec4 uv_data;
uniform highp vec4 crop;
varying highp vec2 tex_position;
void main() {
    highp vec2 uv = (tex_position - uv_data.xy) * uv_data.zw;
    if (uv.x < 0.0 || uv.x > 1.0 || uv.y < 0.0 || uv.y > 1.0) {
        gl_FragColor = vec4(0.0, 0.0, 0.0, 1.0);
        return;
    }
    gl_FragColor = texture2D(picture, crop.xy + uv * crop.zw);
}
)glsl";

const float kVertices[] = {-1.0f, -1.0f, 1.0f, -1.0f, -1.0f, 1.0f, 1.0f, 1.0f};

using GetNativeClientBuffer = EGLClientBuffer (*)(const AHardwareBuffer*);
using CreateImage = EGLImageKHR (*)(EGLDisplay, EGLContext, EGLenum, EGLClientBuffer, const EGLint*);
using DestroyImage = EGLBoolean (*)(EGLDisplay, EGLImageKHR);
using ImageTargetTexture = void (*)(GLenum, void*);

struct EglApi
{
    GetNativeClientBuffer native_client_buffer = nullptr;
    CreateImage create_image = nullptr;
    DestroyImage destroy_image = nullptr;
    ImageTargetTexture image_target_texture = nullptr;
};

const EglApi& Egl()
{
    static const EglApi api = [] {
        EglApi loaded;
        loaded.native_client_buffer = reinterpret_cast<GetNativeClientBuffer>(
            eglGetProcAddress("eglGetNativeClientBufferANDROID"));
        loaded.create_image = reinterpret_cast<CreateImage>(eglGetProcAddress("eglCreateImageKHR"));
        loaded.destroy_image = reinterpret_cast<DestroyImage>(eglGetProcAddress("eglDestroyImageKHR"));
        loaded.image_target_texture = reinterpret_cast<ImageTargetTexture>(
            eglGetProcAddress("glEGLImageTargetTexture2DOES"));
        return loaded;
    }();
    return api;
}

GLuint CompileShader(GLenum type, const char* source)
{
    GLuint shader = glCreateShader(type);
    glShaderSource(shader, 1, &source, nullptr);
    glCompileShader(shader);
    GLint compiled = GL_FALSE;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &compiled);
    if (compiled != GL_TRUE) {
        char log[512] = {};
        glGetShaderInfoLog(shader, sizeof(log), nullptr, log);
        brls::Logger::error("MediaCodec: shader error: {}", log);
        glDeleteShader(shader);
        return 0;
    }
    return shader;
}

// The access units' clock for MediaCodec: only the order matters.
constexpr int64_t kInputTimeoutUs = 20000;
constexpr int64_t kOutputTimeoutUs = 10000;
constexpr int32_t kMaximumInputBytes = 2 * 1024 * 1024;
constexpr int32_t kMaximumImages = 4;
constexpr size_t kMaximumCachedBuffers = 32;
} // namespace

const char* MimeForVideoFormat(int video_format)
{
    if (video_format & VIDEO_FORMAT_MASK_H265)
        return "video/hevc";
    if (video_format & (VIDEO_FORMAT_AV1_MAIN8 | VIDEO_FORMAT_AV1_MAIN10))
        return "video/av01";
    return "video/avc";
}

bool DecodesInHardware(const char* mime)
{
    static std::mutex mutex;
    static std::unordered_map<std::string, bool> known;
    std::lock_guard<std::mutex> lock(mutex);
    const auto found = known.find(mime);
    if (found != known.end())
        return found->second;

    bool hardware = false;
    AMediaCodec* codec = AMediaCodec_createDecoderByType(mime);
    if (codec) {
        const std::string name = CodecName(codec);
        // Android 7 and 8 cannot name the decoder: trust the default one.
        hardware = name.empty() || !IsSoftwareCodec(name);
        brls::Logger::info("MediaCodec: {} decoder {} ({})", mime,
                           name.empty() ? "unnamed" : name, hardware ? "hardware" : "software");
        AMediaCodec_delete(codec);
    }
    known[mime] = hardware;
    return hardware;
}

// ---------------------------------------------------------------- surface

VideoSurface::~VideoSurface()
{
    if (current_image_)
        AImage_delete(current_image_);
    if (previous_image_)
        AImage_delete(previous_image_);
    current_image_ = nullptr;
    previous_image_ = nullptr;
    ReleaseGl();
    if (reader_)
        AImageReader_delete(reader_);
}

bool VideoSurface::Create(int width, int height)
{
    const NdkApi& api = Api();
    const EglApi& egl = Egl();
    if (!api.images || !egl.native_client_buffer || !egl.create_image || !egl.destroy_image ||
        !egl.image_target_texture) {
        brls::Logger::warning("MediaCodec: pictures cannot be shared with OpenGL on this device");
        return false;
    }
    if (api.new_image_reader(std::max(width, 16), std::max(height, 16), kImageFormatPrivate,
                             kUsageGpuSampledImage, kMaximumImages, &reader_) != AMEDIA_OK ||
        !reader_) {
        brls::Logger::warning("MediaCodec: no picture queue");
        reader_ = nullptr;
        return false;
    }
    if (AImageReader_getWindow(reader_, &window_) != AMEDIA_OK || !window_) {
        AImageReader_delete(reader_);
        reader_ = nullptr;
        window_ = nullptr;
        return false;
    }
    return true;
}

bool VideoSurface::EnsureGl()
{
    if (gl_ready_)
        return true;
    if (gl_failed_)
        return false;
    gl_failed_ = true;

    const GLuint vertex = CompileShader(GL_VERTEX_SHADER, kVertexShader);
    const GLuint fragment = CompileShader(GL_FRAGMENT_SHADER, kFragmentShader);
    if (!vertex || !fragment) {
        if (vertex)
            glDeleteShader(vertex);
        if (fragment)
            glDeleteShader(fragment);
        return false;
    }
    program_ = glCreateProgram();
    glAttachShader(program_, vertex);
    glAttachShader(program_, fragment);
    glBindAttribLocation(program_, 0, "position");
    glLinkProgram(program_);
    glDeleteShader(vertex);
    glDeleteShader(fragment);
    GLint linked = GL_FALSE;
    glGetProgramiv(program_, GL_LINK_STATUS, &linked);
    if (linked != GL_TRUE) {
        brls::Logger::error("MediaCodec: shader program not linked");
        glDeleteProgram(program_);
        program_ = 0;
        return false;
    }
    uv_data_location_ = glGetUniformLocation(program_, "uv_data");
    crop_location_ = glGetUniformLocation(program_, "crop");
    texture_location_ = glGetUniformLocation(program_, "picture");
    glGenVertexArrays(1, &vao_);
    glGenBuffers(1, &vbo_);
    glBindBuffer(GL_ARRAY_BUFFER, vbo_);
    glBufferData(GL_ARRAY_BUFFER, sizeof(kVertices), kVertices, GL_STATIC_DRAW);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    gl_failed_ = false;
    gl_ready_ = true;
    return true;
}

const VideoSurface::CachedBuffer* VideoSurface::TextureFor(AHardwareBuffer* buffer)
{
    for (const auto& cached : cache_)
        if (cached.buffer == buffer)
            return &cached;
    // MediaCodec cycles through a fixed set of pictures: a full cache means
    // the set changed (new size), so the old ones go.
    if (cache_.size() >= kMaximumCachedBuffers)
        ClearCache();

    const EglApi& egl = Egl();
    EGLClientBuffer client = egl.native_client_buffer(buffer);
    const EGLint attributes[] = {kEglImagePreserved, EGL_TRUE, EGL_NONE};
    EGLImageKHR image = client
        ? egl.create_image(eglGetCurrentDisplay(), EGL_NO_CONTEXT, kEglNativeBufferAndroid, client, attributes)
        : EGL_NO_IMAGE_KHR;
    if (image == EGL_NO_IMAGE_KHR) {
        static bool logged = false;
        if (!logged) {
            logged = true;
            brls::Logger::error("MediaCodec: picture not shared with OpenGL (EGL 0x{:x})", eglGetError());
        }
        return nullptr;
    }
    GLuint texture = 0;
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_EXTERNAL_OES, texture);
    glTexParameteri(GL_TEXTURE_EXTERNAL_OES, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_EXTERNAL_OES, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_EXTERNAL_OES, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_EXTERNAL_OES, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    egl.image_target_texture(GL_TEXTURE_EXTERNAL_OES, image);
    glBindTexture(GL_TEXTURE_EXTERNAL_OES, 0);
    Api().acquire_buffer(buffer);
    cache_.push_back({buffer, image, texture});
    return &cache_.back();
}

void VideoSurface::ClearCache()
{
    const bool has_context = eglGetCurrentContext() != EGL_NO_CONTEXT;
    for (auto& cached : cache_) {
        if (has_context) {
            glDeleteTextures(1, &cached.texture);
            Egl().destroy_image(eglGetCurrentDisplay(), cached.egl_image);
        }
        Api().release_buffer(cached.buffer);
    }
    cache_.clear();
    current_texture_ = 0;
}

void VideoSurface::ReleaseGl()
{
    ClearCache();
    if (eglGetCurrentContext() != EGL_NO_CONTEXT) {
        if (program_)
            glDeleteProgram(program_);
        if (vbo_)
            glDeleteBuffers(1, &vbo_);
        if (vao_)
            glDeleteVertexArrays(1, &vao_);
    }
    program_ = 0;
    vbo_ = 0;
    vao_ = 0;
    gl_ready_ = false;
}

bool VideoSurface::Draw(bool& new_picture, int& picture_width, int& picture_height)
{
    new_picture = false;
    if (!reader_ || !EnsureGl())
        return false;

    AImage* image = nullptr;
    if (AImageReader_acquireLatestImage(reader_, &image) == AMEDIA_OK && image) {
        AHardwareBuffer* buffer = nullptr;
        const CachedBuffer* cached = nullptr;
        if (Api().image_hardware_buffer(image, &buffer) == AMEDIA_OK && buffer)
            cached = TextureFor(buffer);
        if (cached) {
            HardwareBufferDesc description {};
            Api().describe_buffer(buffer, &description);
            const float buffer_width = static_cast<float>(std::max<uint32_t>(description.width, 1));
            const float buffer_height = static_cast<float>(std::max<uint32_t>(description.height, 1));
            AImageCropRect rect {};
            if (AImage_getCropRect(image, &rect) != AMEDIA_OK || rect.right <= rect.left ||
                rect.bottom <= rect.top) {
                rect = {0, 0, static_cast<int32_t>(description.width), static_cast<int32_t>(description.height)};
            }
            picture_width_ = rect.right - rect.left;
            picture_height_ = rect.bottom - rect.top;
            // Half a pixel in from the edges: the rows past the picture
            // (1088 for 1080) never bleed into it.
            crop_[0] = (static_cast<float>(rect.left) + 0.5f) / buffer_width;
            crop_[1] = (static_cast<float>(rect.top) + 0.5f) / buffer_height;
            crop_[2] = static_cast<float>(std::max(picture_width_ - 1, 1)) / buffer_width;
            crop_[3] = static_cast<float>(std::max(picture_height_ - 1, 1)) / buffer_height;
            current_texture_ = cached->texture;
            // The GPU may still read the picture shown last time: it goes
            // back to the decoder one picture later.
            if (previous_image_)
                AImage_delete(previous_image_);
            previous_image_ = current_image_;
            current_image_ = image;
            new_picture = true;
        } else {
            AImage_delete(image);
        }
    }
    if (!current_image_ || !current_texture_ || picture_width_ <= 0 || picture_height_ <= 0)
        return false;
    picture_width = picture_width_;
    picture_height = picture_height_;

    GLint viewport[4] = {0, 0, 1, 1};
    glGetIntegerv(GL_VIEWPORT, viewport);
    const GLint inset_left = static_cast<GLint>(std::lround(brls::Application::contentInsetLeft));
    const GLint inset_top = static_cast<GLint>(std::lround(brls::Application::contentInsetTop));
    const GLint inset_right = static_cast<GLint>(std::lround(brls::Application::contentInsetRight));
    const GLint inset_bottom = static_cast<GLint>(std::lround(brls::Application::contentInsetBottom));
    const GLint area_width = std::max(1, viewport[2] - inset_left - inset_right);
    const GLint area_height = std::max(1, viewport[3] - inset_top - inset_bottom);
    glViewport(viewport[0] + inset_left, viewport[1] + inset_bottom, area_width, area_height);
    glDisable(GL_SCISSOR_TEST);
    glDisable(GL_STENCIL_TEST);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glDisable(GL_BLEND);
    glClearColor(0, 0, 0, 1);
    glClear(GL_COLOR_BUFFER_BIT);

    glUseProgram(program_);
    glBindVertexArray(vao_);
    glBindBuffer(GL_ARRAY_BUFFER, vbo_);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, nullptr);

    const float frame_aspect = static_cast<float>(picture_height_) / static_cast<float>(picture_width_);
    const float screen_aspect = static_cast<float>(area_height) / static_cast<float>(area_width);
    if (frame_aspect > screen_aspect) {
        const float multiplier = frame_aspect / screen_aspect;
        glUniform4f(uv_data_location_, 0.5f - 0.5f * (1.0f / multiplier), 0.0f, multiplier, 1.0f);
    } else {
        const float multiplier = screen_aspect / frame_aspect;
        glUniform4f(uv_data_location_, 0.0f, 0.5f - 0.5f * (1.0f / multiplier), 1.0f, multiplier);
    }
    glUniform4f(crop_location_, crop_[0], crop_[1], crop_[2], crop_[3]);
    glUniform1i(texture_location_, 0);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_EXTERNAL_OES, current_texture_);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);

    glBindTexture(GL_TEXTURE_EXTERNAL_OES, 0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindVertexArray(0);
    glUseProgram(0);
    glEnable(GL_BLEND);
    glViewport(viewport[0], viewport[1], viewport[2], viewport[3]);
    return true;
}

// ---------------------------------------------------------------- decoder

MediaCodecDecoder::~MediaCodecDecoder()
{
    Close();
}

int MediaCodecDecoder::Open(int video_format, int width, int height, int fps, ANativeWindow* window)
{
    const char* mime = MimeForVideoFormat(video_format);
    if (!window || !DecodesInHardware(mime))
        return -1;
    hevc_ = (video_format & VIDEO_FORMAT_MASK_H265) != 0;
    av1_ = (video_format & (VIDEO_FORMAT_AV1_MAIN8 | VIDEO_FORMAT_AV1_MAIN10)) != 0;
    frame_interval_us_ = 1000000 / std::max(fps, 1);

    // Low-latency mode first (Android 11): pictures leave the decoder as
    // soon as they are decoded. Some decoders refuse it: then without.
    for (const bool low_latency : {true, false}) {
        codec_ = AMediaCodec_createDecoderByType(mime);
        if (!codec_)
            return -1;
        AMediaFormat* format = AMediaFormat_new();
        AMediaFormat_setString(format, "mime", mime);
        AMediaFormat_setInt32(format, "width", width);
        AMediaFormat_setInt32(format, "height", height);
        AMediaFormat_setInt32(format, "max-input-size", kMaximumInputBytes);
        AMediaFormat_setInt32(format, "priority", 0); // real time
        if (low_latency)
            AMediaFormat_setInt32(format, "low-latency", 1);
        media_status_t status = AMediaCodec_configure(codec_, format, window, nullptr, 0);
        AMediaFormat_delete(format);
        if (status == AMEDIA_OK)
            status = AMediaCodec_start(codec_);
        if (status == AMEDIA_OK) {
            name_ = CodecName(codec_);
            brls::Logger::info("MediaCodec: {} started {}x{}@{} lowLatency={}", name_.empty() ? mime : name_,
                               width, height, fps, low_latency ? 1 : 0);
            running_ = true;
            output_thread_ = std::thread(&MediaCodecDecoder::OutputLoop, this);
            return 0;
        }
        brls::Logger::warning("MediaCodec: {} refused lowLatency={} (status {})", mime, low_latency ? 1 : 0,
                              static_cast<int>(status));
        AMediaCodec_delete(codec_);
        codec_ = nullptr;
    }
    return -1;
}

void MediaCodecDecoder::Close()
{
    running_ = false;
    if (output_thread_.joinable())
        output_thread_.join();
    if (codec_) {
        AMediaCodec_stop(codec_);
        AMediaCodec_delete(codec_);
        codec_ = nullptr;
    }
}

int MediaCodecDecoder::Queue(const uint8_t* data, size_t size, uint32_t flags)
{
    const ssize_t index = AMediaCodec_dequeueInputBuffer(codec_, kInputTimeoutUs);
    if (index < 0) {
        const uint64_t timeouts = input_timeouts_.fetch_add(1) + 1;
        if (timeouts <= 5 || timeouts % 60 == 0)
            brls::Logger::warning("MediaCodec: decoder busy, access unit dropped (total {})", timeouts);
        return -1;
    }
    size_t capacity = 0;
    uint8_t* buffer = AMediaCodec_getInputBuffer(codec_, static_cast<size_t>(index), &capacity);
    if (!buffer || capacity < size) {
        AMediaCodec_queueInputBuffer(codec_, static_cast<size_t>(index), 0, 0, 0, 0);
        brls::Logger::error("MediaCodec: access unit of {} bytes does not fit {}", size, capacity);
        return -1;
    }
    std::memcpy(buffer, data, size);
    const uint64_t pts = static_cast<uint64_t>(next_pts_us_);
    if ((flags & AMEDIACODEC_BUFFER_FLAG_CODEC_CONFIG) == 0)
        next_pts_us_ += frame_interval_us_;
    return AMediaCodec_queueInputBuffer(codec_, static_cast<size_t>(index), 0, size, pts, flags) == AMEDIA_OK
        ? 0 : -1;
}

int MediaCodecDecoder::Submit(const uint8_t* data, int size)
{
    if (!codec_ || !data || size <= 0)
        return -1;
    if (!av1_) {
        // Parameter sets go first as codec configuration, once per change.
        std::vector<uint8_t> sets = ParameterSets(data, static_cast<size_t>(size), hevc_);
        if (!sets.empty() && sets != parameter_sets_) {
            if (Queue(sets.data(), sets.size(), AMEDIACODEC_BUFFER_FLAG_CODEC_CONFIG) != 0)
                return -1;
            parameter_sets_ = std::move(sets);
        }
    }
    return Queue(data, static_cast<size_t>(size), 0);
}

void MediaCodecDecoder::OutputLoop()
{
    nxnow::RaiseStreamThreadPriority(nxnow::StreamThread::Video);
    bool first = true;
    uint64_t errors = 0;
    while (running_.load(std::memory_order_acquire)) {
        AMediaCodecBufferInfo info {};
        const ssize_t index = AMediaCodec_dequeueOutputBuffer(codec_, &info, kOutputTimeoutUs);
        if (index >= 0) {
            const bool end = (info.flags & AMEDIACODEC_BUFFER_FLAG_END_OF_STREAM) != 0;
            {
                std::lock_guard<std::mutex> lock(codec_mutex_);
                AMediaCodec_releaseOutputBuffer(codec_, static_cast<size_t>(index), !end);
            }
            if (!end) {
                decoded_.fetch_add(1, std::memory_order_relaxed);
                if (first) {
                    first = false;
                    brls::Logger::info("MediaCodec: first picture");
                }
            }
        } else if (index == AMEDIACODEC_INFO_OUTPUT_FORMAT_CHANGED) {
            AMediaFormat* format = AMediaCodec_getOutputFormat(codec_);
            if (format) {
                int32_t width = 0;
                int32_t height = 0;
                AMediaFormat_getInt32(format, "width", &width);
                AMediaFormat_getInt32(format, "height", &height);
                brls::Logger::info("MediaCodec: output {}x{}", width, height);
                AMediaFormat_delete(format);
            }
        } else if (index != AMEDIACODEC_INFO_TRY_AGAIN_LATER &&
                   index != AMEDIACODEC_INFO_OUTPUT_BUFFERS_CHANGED) {
            errors++;
            if (errors <= 5 || errors % 100 == 0)
                brls::Logger::warning("MediaCodec: output error {} (total {})", static_cast<int>(index), errors);
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
    }
}

} // namespace nxnow::android

#endif
