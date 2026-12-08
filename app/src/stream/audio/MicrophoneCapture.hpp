#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

// Captures the console's audio input (headset or USB microphone) and encodes
// it as 10 ms mono Opus packets for the GeForce NOW voice m-line. Capture runs
// on its own thread; the network thread takes the packets with pop_packet().
// The queue is bounded: the oldest packets are dropped when it is full.
class MicrophoneCapture {
public:
    using LogFunction = std::function<void(const std::string&)>;

    explicit MicrophoneCapture(LogFunction log);
    ~MicrophoneCapture();

    MicrophoneCapture(const MicrophoneCapture&) = delete;
    MicrophoneCapture& operator=(const MicrophoneCapture&) = delete;

    bool start();
    void stop();
    bool pop_packet(std::vector<uint8_t>& packet);
    void note_sent(bool ok);
    std::string debug_info() const;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
