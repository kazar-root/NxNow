#pragma once

#include <string>

namespace nxnow::webrtc
{

// GeForce NOW's browser offer carries the player's voice on a second audio
// m-line (mid "3" in the browser client); the first audio m-line is the game
// sound. NxNow answers the voice m-line only when the microphone setting is
// on. With the setting off, the answer is left exactly as before.
struct MicrophoneOffer
{
    bool usable = false;
    std::string mid;
    std::string rtpmap; // "a=rtpmap:111 opus/48000/2", copied from the offer
    std::string fmtp;   // the offer's "a=fmtp:111 ..." line, or empty
    std::string reason; // why the m-line cannot carry the voice, for the log
};

// libpeer's Opus RTP sender always uses this payload type and SSRC.
inline constexpr int kMicrophonePayloadType = 111;
inline constexpr unsigned kMicrophoneSsrc = 6;

MicrophoneOffer FindMicrophoneOffer(const std::string& offer_sdp);

// One line per offer m-line (media, port, mid, direction, audio codecs) for the
// diagnostics log. Holds no ICE credentials, fingerprints or addresses.
std::string DescribeOfferMedia(const std::string& offer_sdp);

// Adds a sendonly voice section to an answer already aligned to the offer
// (mids, order and BUNDLE group). The game-audio section becomes recvonly
// and loses its SSRC, which now belongs to the voice. Returns the answer
// unchanged when the offer has no usable voice m-line.
std::string AddMicrophoneToAnswer(const std::string& answer_sdp,
                                  const std::string& offer_sdp,
                                  const MicrophoneOffer& microphone);

} // namespace nxnow::webrtc
