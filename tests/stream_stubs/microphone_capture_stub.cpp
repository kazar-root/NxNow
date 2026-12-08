// Host stand-in for MicrophoneCapture, which needs the console's audin
// service and libopus. Session tests never turn the microphone on.
#include "stream/audio/MicrophoneCapture.hpp"

struct MicrophoneCapture::Impl {};

MicrophoneCapture::MicrophoneCapture(LogFunction) : impl_(std::make_unique<Impl>()) {}
MicrophoneCapture::~MicrophoneCapture() = default;
bool MicrophoneCapture::start() { return false; }
void MicrophoneCapture::stop() {}
bool MicrophoneCapture::pop_packet(std::vector<uint8_t>&) { return false; }
void MicrophoneCapture::note_sent(bool) {}
std::string MicrophoneCapture::debug_info() const { return {}; }
