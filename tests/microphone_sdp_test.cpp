#include "webrtc/microphone_sdp.hpp"

#include <cassert>
#include <string>

namespace
{

// Shape of a GeForce NOW browser offer: game sound (mid 0), video (mid 1),
// data channel (mid 2) and the voice m-line (mid 3).
const std::string kOffer =
    "v=0\r\n"
    "o=- 1 2 IN IP4 127.0.0.1\r\n"
    "s=-\r\n"
    "t=0 0\r\n"
    "a=group:BUNDLE 0 1 2 3\r\n"
    "m=audio 9 UDP/TLS/RTP/SAVPF 111 63\r\n"
    "a=mid:0\r\n"
    "a=sendonly\r\n"
    "a=rtpmap:111 opus/48000/2\r\n"
    "a=fmtp:111 minptime=10;useinbandfec=1\r\n"
    "a=ssrc:100 cname:server\r\n"
    "m=video 9 UDP/TLS/RTP/SAVPF 96\r\n"
    "a=mid:1\r\n"
    "a=sendonly\r\n"
    "a=rtpmap:96 H264/90000\r\n"
    "m=application 9 UDP/DTLS/SCTP webrtc-datachannel\r\n"
    "a=mid:2\r\n"
    "m=audio 9 UDP/TLS/RTP/SAVPF 111\r\n"
    "a=mid:3\r\n"
    "a=recvonly\r\n"
    "a=rtpmap:111 opus/48000/2\r\n"
    "a=fmtp:111 minptime=10;useinbandfec=1;stereo=0\r\n";

// NxNow's answer after AlignAnswerSdpToOffer, without a voice section.
const std::string kAnswer =
    "v=0\r\n"
    "o=- 1495799811084970 1495799811084970 IN IP4 0.0.0.0\r\n"
    "s=-\r\n"
    "t=0 0\r\n"
    "a=group:BUNDLE 0 1 2 3\r\n"
    "m=audio 9 UDP/TLS/RTP/SAVPF 111\r\n"
    "c=IN IP4 0.0.0.0\r\n"
    "a=rtpmap:111 opus/48000/2\r\n"
    "a=ssrc:6 cname:webrtc-opus\r\n"
    "a=sendrecv\r\n"
    "a=mid:0\r\n"
    "a=rtcp-mux\r\n"
    "a=candidate:1 1 UDP 1 192.0.2.1 5000 typ host\r\n"
    "m=video 9 UDP/TLS/RTP/SAVPF 96\r\n"
    "a=recvonly\r\n"
    "a=mid:1\r\n"
    "m=application 9 UDP/DTLS/SCTP webrtc-datachannel\r\n"
    "a=mid:2\r\n";

std::string ReplaceOnce(std::string value, const std::string& from, const std::string& to)
{
    const size_t pos = value.find(from);
    assert(pos != std::string::npos);
    value.replace(pos, from.size(), to);
    return value;
}

} // namespace

int main()
{
    using namespace nxnow::webrtc;

    const MicrophoneOffer mic = FindMicrophoneOffer(kOffer);
    assert(mic.usable);
    assert(mic.mid == "3");
    assert(mic.rtpmap == "a=rtpmap:111 opus/48000/2");
    assert(mic.fmtp == "a=fmtp:111 minptime=10;useinbandfec=1;stereo=0");

    assert(DescribeOfferMedia(kOffer) ==
           "audio port=9 mid=0 sendonly 111 opus/48000/2 | video port=9 mid=1 sendonly | "
           "application port=9 mid=2 sendrecv | audio port=9 mid=3 recvonly 111 opus/48000/2");

    const std::string answer = AddMicrophoneToAnswer(kAnswer, kOffer, mic);
    const std::string expected =
        "v=0\r\n"
        "o=- 1495799811084970 1495799811084970 IN IP4 0.0.0.0\r\n"
        "s=-\r\n"
        "t=0 0\r\n"
        "a=group:BUNDLE 0 1 2 3\r\n"
        "m=audio 9 UDP/TLS/RTP/SAVPF 111\r\n"
        "c=IN IP4 0.0.0.0\r\n"
        "a=rtpmap:111 opus/48000/2\r\n"
        "a=recvonly\r\n"
        "a=mid:0\r\n"
        "a=rtcp-mux\r\n"
        "a=candidate:1 1 UDP 1 192.0.2.1 5000 typ host\r\n"
        "m=video 9 UDP/TLS/RTP/SAVPF 96\r\n"
        "a=recvonly\r\n"
        "a=mid:1\r\n"
        "m=application 9 UDP/DTLS/SCTP webrtc-datachannel\r\n"
        "a=mid:2\r\n"
        "m=audio 9 UDP/TLS/RTP/SAVPF 111\r\n"
        "c=IN IP4 0.0.0.0\r\n"
        "a=rtpmap:111 opus/48000/2\r\n"
        "a=fmtp:111 minptime=10;useinbandfec=1;stereo=0\r\n"
        "a=ssrc:6 cname:webrtc-opus\r\n"
        "a=sendonly\r\n"
        "a=mid:3\r\n"
        "a=rtcp-mux\r\n";
    assert(answer == expected);

    // An unusable voice m-line leaves the answer byte for byte.
    const MicrophoneOffer unusable;
    assert(AddMicrophoneToAnswer(kAnswer, kOffer, unusable) == kAnswer);

    // The browser client's own fallback: no mid 3, the extra audio m-line is used.
    const MicrophoneOffer other_mid = FindMicrophoneOffer(ReplaceOnce(kOffer, "a=mid:3", "a=mid:voice"));
    assert(other_mid.usable && other_mid.mid == "voice");

    // Offers the voice cannot use.
    std::string single_audio = kOffer.substr(0, kOffer.find("m=audio 9 UDP/TLS/RTP/SAVPF 111\r\na=mid:3"));
    assert(FindMicrophoneOffer(single_audio).reason == "no_voice_mline");
    assert(FindMicrophoneOffer(ReplaceOnce(kOffer, "a=recvonly", "a=inactive")).reason == "direction_inactive");
    assert(FindMicrophoneOffer(ReplaceOnce(kOffer, "a=recvonly", "a=sendonly")).reason == "direction_sendonly");
    assert(FindMicrophoneOffer(ReplaceOnce(kOffer, "m=audio 9 UDP/TLS/RTP/SAVPF 111\r\na=mid:3",
                                           "m=audio 0 UDP/TLS/RTP/SAVPF 111\r\na=mid:3")).reason == "port_zero");
    const std::string other_pt = ReplaceOnce(
        ReplaceOnce(kOffer, "m=audio 9 UDP/TLS/RTP/SAVPF 111\r\na=mid:3\r\na=recvonly\r\na=rtpmap:111",
                    "m=audio 9 UDP/TLS/RTP/SAVPF 109\r\na=mid:3\r\na=recvonly\r\na=rtpmap:109"),
        "a=fmtp:111 minptime=10;useinbandfec=1;stereo=0", "a=fmtp:109 minptime=10");
    assert(FindMicrophoneOffer(other_pt).reason == "opus_pt_109");

    // sendrecv on the offer side is accepted; the answer stays sendonly.
    assert(FindMicrophoneOffer(ReplaceOnce(kOffer, "a=recvonly", "a=sendrecv")).usable);

    // A voice m-line listed before another answer section keeps the offer's
    // order; when it becomes the first section it takes the candidates.
    const std::string late_voice_answer =
        "v=0\r\n"
        "a=group:BUNDLE 0\r\n"
        "m=audio 9 UDP/TLS/RTP/SAVPF 111\r\n"
        "a=mid:0\r\n"
        "a=candidate:1 1 UDP 1 192.0.2.1 5000 typ host\r\n";
    const std::string early_voice_offer =
        "v=0\r\n"
        "m=audio 9 UDP/TLS/RTP/SAVPF 111\r\n"
        "a=mid:9\r\n"
        "a=sendonly\r\n"
        "m=audio 9 UDP/TLS/RTP/SAVPF 111\r\n"
        "a=mid:3\r\n"
        "a=recvonly\r\n"
        "a=rtpmap:111 opus/48000/2\r\n"
        "m=audio 9 UDP/TLS/RTP/SAVPF 111\r\n"
        "a=mid:0\r\n"
        "a=sendonly\r\n";
    MicrophoneOffer early = FindMicrophoneOffer(early_voice_offer);
    assert(early.usable && early.mid == "3");
    const std::string early_answer = AddMicrophoneToAnswer(late_voice_answer, early_voice_offer, early);
    assert(early_answer.find("a=group:BUNDLE 0 3\r\n") != std::string::npos);
    const size_t voice_at = early_answer.find("a=mid:3");
    const size_t game_at = early_answer.find("a=mid:0");
    assert(voice_at < game_at);
    assert(early_answer.find("a=candidate:") < game_at);
    return 0;
}
