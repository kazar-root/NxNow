#include "MicrophoneCapture.hpp"
#include "MicrophoneDownmix.hpp"

#include <switch.h>
#if defined(__SWITCH2__)
#include <switch2/services/audu.h>
#endif
#include <opus.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <malloc.h>
#include <mutex>
#include <thread>

namespace {

constexpr int kSampleRate = 48000;
// 10 ms, the frame size GeForce NOW uses for its own audio. libpeer's Opus
// RTP timestamps advance by the same amount (CONFIG_AUDIO_DURATION=10).
constexpr int kFrameSamples = 480;
constexpr int kBitrate = 32000;
constexpr size_t kCaptureBufferCount = 8;
constexpr size_t kCaptureBufferBytes = 0x1000;
// 120 ms of voice at most; older packets are dropped first.
constexpr size_t kMaxQueuedPackets = 12;
constexpr auto kRetryDelay = std::chrono::seconds(3);
constexpr auto kSilentDeviceTimeout = std::chrono::milliseconds(1000);
constexpr size_t kDeviceNameLength = 0x100;
constexpr size_t kMaxListedDevices = 8;

std::string HexResult(Result rc)
{
    char text[16];
    std::snprintf(text, sizeof(text), "%08X", static_cast<unsigned>(rc));
    return text;
}

// Names of the audio inputs the console reports, for the diagnostics log.
// libnx opens the default input; the names show what else is connected.
std::string ListInputDevices()
{
    Service manager {};
#if defined(__SWITCH2__)
    Result rc = auduOpenAudioInManager(&manager);
#else
    Result rc = smGetService(&manager, "audin:u");
#endif
    if (R_FAILED(rc))
        return "unavailable(rc=" + HexResult(rc) + ")";

    std::array<char, kDeviceNameLength * kMaxListedDevices> names {};
    u32 count = 0;
    // ListAudioInsAuto (command 2, 3.0.0+), the command libnx uses.
    rc = serviceDispatchOut(&manager, 2, count,
        .buffer_attrs = { SfBufferAttr_HipcAutoSelect | SfBufferAttr_Out },
        .buffers = { { names.data(), names.size() } },
    );
    serviceClose(&manager);
    if (R_FAILED(rc))
        return "unavailable(rc=" + HexResult(rc) + ")";

    std::string result;
    for (u32 i = 0; i < count && i < kMaxListedDevices; ++i) {
        const char* name = names.data() + i * kDeviceNameLength;
        if (!result.empty())
            result += ",";
        result.append(name, std::find(name, name + kDeviceNameLength, '\0'));
    }
    return result.empty() ? "none" : result;
}

} // namespace

struct MicrophoneCapture::Impl {
    explicit Impl(LogFunction log_function) : log_function(std::move(log_function)) {}

    LogFunction log_function;
    std::atomic<bool> running {false};
    std::thread worker;

    mutable std::mutex queue_mutex;
    std::deque<std::vector<uint8_t>> packets;

    OpusEncoder* encoder = nullptr;
    std::array<AudioInBuffer, kCaptureBufferCount> buffers {};
    std::array<uint8_t*, kCaptureBufferCount> storage {};
    bool device_open = false;
    int channels = 2;
    std::vector<int16_t> pending;

    std::atomic<uint64_t> captured_frames {0};
    std::atomic<uint64_t> encoded_packets {0};
    std::atomic<uint64_t> sent_packets {0};
    std::atomic<uint64_t> send_failures {0};
    std::atomic<uint64_t> queue_drops {0};
    std::atomic<uint64_t> encode_errors {0};
    std::atomic<uint64_t> device_opens {0};
    std::atomic<int> last_peak {0};

    void log(const std::string& message) {
        if (log_function)
            log_function("MIC " + message);
    }

    bool create_encoder() {
        int error = OPUS_OK;
        encoder = opus_encoder_create(kSampleRate, 1, OPUS_APPLICATION_VOIP, &error);
        if (!encoder || error != OPUS_OK) {
            log("encoder_failed error=" + std::to_string(error));
            encoder = nullptr;
            return false;
        }
        opus_encoder_ctl(encoder, OPUS_SET_BITRATE(kBitrate));
        opus_encoder_ctl(encoder, OPUS_SET_COMPLEXITY(5));
        opus_encoder_ctl(encoder, OPUS_SET_SIGNAL(OPUS_SIGNAL_VOICE));
        opus_encoder_ctl(encoder, OPUS_SET_INBAND_FEC(1));
        opus_encoder_ctl(encoder, OPUS_SET_PACKET_LOSS_PERC(10));
        return true;
    }

    bool open_device(bool log_failure) {
        const Result init_rc = audinInitialize();
        if (R_FAILED(init_rc)) {
            if (log_failure)
                log("open_failed rc=" + HexResult(init_rc) + " inputs=" + ListInputDevices());
            return false;
        }

        channels = static_cast<int>(audinGetChannelCount());
        const u32 rate = audinGetSampleRate();
        if (rate != kSampleRate || audinGetPcmFormat() != PcmFormat_Int16 ||
            channels < 1 || channels > 2) {
            if (log_failure)
                log("format_unsupported rate=" + std::to_string(rate) +
                    " channels=" + std::to_string(channels) +
                    " format=" + std::to_string(static_cast<int>(audinGetPcmFormat())));
            audinExit();
            return false;
        }

        const size_t data_size = static_cast<size_t>(kFrameSamples) * channels * sizeof(int16_t);
        for (size_t i = 0; i < kCaptureBufferCount; ++i) {
            if (!storage[i]) {
                storage[i] = static_cast<uint8_t*>(memalign(0x1000, kCaptureBufferBytes));
                if (!storage[i]) {
                    log("buffer_allocation_failed");
                    audinExit();
                    return false;
                }
            }
            std::memset(storage[i], 0, kCaptureBufferBytes);
            buffers[i] = {};
            buffers[i].buffer = storage[i];
            buffers[i].buffer_size = kCaptureBufferBytes;
            buffers[i].data_size = data_size;
        }

        Result rc = audinStartAudioIn();
        for (size_t i = 0; R_SUCCEEDED(rc) && i < kCaptureBufferCount; ++i)
            rc = audinAppendAudioInBuffer(&buffers[i]);
        if (R_FAILED(rc)) {
            if (log_failure)
                log("start_failed rc=" + HexResult(rc));
            (void)audinStopAudioIn();
            audinExit();
            return false;
        }

        pending.clear();
        device_open = true;
        device_opens.fetch_add(1, std::memory_order_relaxed);
        log("open ok rate=48000 channels=" + std::to_string(channels) +
            " frameMs=10 bitrate=" + std::to_string(kBitrate) +
            " inputs=" + ListInputDevices());
        return true;
    }

    void close_device() {
        if (!device_open)
            return;
        (void)audinStopAudioIn();
        audinExit();
        device_open = false;
        pending.clear();
    }

    void push_packet(const uint8_t* data, size_t size) {
        std::lock_guard<std::mutex> lock(queue_mutex);
        if (packets.size() >= kMaxQueuedPackets) {
            packets.pop_front();
            queue_drops.fetch_add(1, std::memory_order_relaxed);
        }
        packets.emplace_back(data, data + size);
    }

    void process(const AudioInBuffer* buffer) {
        const size_t frame_bytes = static_cast<size_t>(channels) * sizeof(int16_t);
        const size_t frames = static_cast<size_t>(buffer->data_size) / frame_bytes;
        const auto* samples = static_cast<const int16_t*>(buffer->buffer);
        nxnow::audio::AppendMonoFrames(samples, frames, channels, pending);
        captured_frames.fetch_add(frames, std::memory_order_relaxed);

        size_t offset = 0;
        std::array<uint8_t, 1276> encoded {};
        while (pending.size() - offset >= static_cast<size_t>(kFrameSamples)) {
            int peak = 0;
            for (int i = 0; i < kFrameSamples; ++i)
                peak = std::max(peak, std::abs(static_cast<int>(pending[offset + i])));
            last_peak.store(peak, std::memory_order_relaxed);

            const opus_int32 bytes = opus_encode(encoder, pending.data() + offset, kFrameSamples,
                                                 encoded.data(), static_cast<opus_int32>(encoded.size()));
            offset += kFrameSamples;
            if (bytes <= 0) {
                encode_errors.fetch_add(1, std::memory_order_relaxed);
                continue;
            }
            encoded_packets.fetch_add(1, std::memory_order_relaxed);
            push_packet(encoded.data(), static_cast<size_t>(bytes));
        }
        pending.erase(pending.begin(), pending.begin() + static_cast<long>(offset));
    }

    void run() {
        if (!create_encoder())
            return;

        bool log_failure = true;
        auto next_open = std::chrono::steady_clock::now();
        auto last_buffer = next_open;
        while (running.load(std::memory_order_acquire)) {
            const auto now = std::chrono::steady_clock::now();
            if (!device_open) {
                if (now < next_open) {
                    std::this_thread::sleep_for(std::chrono::milliseconds(50));
                    continue;
                }
                // Only the first failure is logged: the player may plug the
                // headset in later, and NxNow keeps trying every 3 seconds.
                if (!open_device(log_failure)) {
                    log_failure = false;
                    next_open = now + kRetryDelay;
                    continue;
                }
                log_failure = true;
                last_buffer = std::chrono::steady_clock::now();
            }

            AudioInBuffer* released = nullptr;
            u32 released_count = 0;
            Result rc = audinWaitCaptureFinish(&released, &released_count, 20'000'000ULL);
            bool got_buffer = false;
            while (R_SUCCEEDED(rc) && released_count > 0 && released) {
                got_buffer = true;
                process(released);
                (void)audinAppendAudioInBuffer(released);
                released = nullptr;
                released_count = 0;
                rc = audinGetReleasedAudioInBuffer(&released, &released_count);
            }

            if (got_buffer) {
                last_buffer = std::chrono::steady_clock::now();
            } else if (std::chrono::steady_clock::now() - last_buffer > kSilentDeviceTimeout) {
                // No data for a second: the headset was most likely unplugged.
                log("device_lost");
                close_device();
                next_open = std::chrono::steady_clock::now() + kRetryDelay;
            }
        }

        close_device();
        opus_encoder_destroy(encoder);
        encoder = nullptr;
    }
};

MicrophoneCapture::MicrophoneCapture(LogFunction log)
    : impl_(std::make_unique<Impl>(std::move(log)))
{
}

MicrophoneCapture::~MicrophoneCapture()
{
    stop();
    for (auto*& buffer : impl_->storage) {
        free(buffer);
        buffer = nullptr;
    }
}

bool MicrophoneCapture::start()
{
    if (impl_->running.exchange(true))
        return true;
    impl_->worker = std::thread([this] { impl_->run(); });
    return true;
}

void MicrophoneCapture::stop()
{
    if (!impl_->running.exchange(false))
        return;
    if (impl_->worker.joinable())
        impl_->worker.join();
    impl_->log("stopped " + debug_info());
    std::lock_guard<std::mutex> lock(impl_->queue_mutex);
    impl_->packets.clear();
}

bool MicrophoneCapture::pop_packet(std::vector<uint8_t>& packet)
{
    std::lock_guard<std::mutex> lock(impl_->queue_mutex);
    if (impl_->packets.empty())
        return false;
    packet = std::move(impl_->packets.front());
    impl_->packets.pop_front();
    return true;
}

void MicrophoneCapture::note_sent(bool ok)
{
    (ok ? impl_->sent_packets : impl_->send_failures).fetch_add(1, std::memory_order_relaxed);
}

std::string MicrophoneCapture::debug_info() const
{
    return "opens=" + std::to_string(impl_->device_opens.load()) +
           " capturedMs=" + std::to_string(impl_->captured_frames.load() / 48) +
           " encoded=" + std::to_string(impl_->encoded_packets.load()) +
           " sent=" + std::to_string(impl_->sent_packets.load()) +
           " sendFailures=" + std::to_string(impl_->send_failures.load()) +
           " queueDrops=" + std::to_string(impl_->queue_drops.load()) +
           " encodeErrors=" + std::to_string(impl_->encode_errors.load()) +
           " lastPeak=" + std::to_string(impl_->last_peak.load());
}
