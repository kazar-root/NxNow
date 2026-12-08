#include "microphone_sdp.hpp"

#include <cstdlib>
#include <string>
#include <vector>

namespace nxnow::webrtc
{
namespace
{

bool StartsWith(const std::string& value, const std::string& prefix)
{
    return value.compare(0, prefix.size(), prefix) == 0;
}

std::vector<std::string> SplitLines(const std::string& sdp)
{
    std::vector<std::string> lines;
    size_t start = 0;
    while (start < sdp.size()) {
        size_t end = sdp.find('\n', start);
        if (end == std::string::npos)
            end = sdp.size();
        std::string line = sdp.substr(start, end - start);
        if (!line.empty() && line.back() == '\r')
            line.pop_back();
        lines.push_back(line);
        start = end + 1;
    }
    return lines;
}

std::string JoinLines(const std::vector<std::string>& lines)
{
    std::string result;
    for (const auto& line : lines) {
        result += line;
        result += "\r\n";
    }
    return result;
}

struct Section
{
    std::string media;
    int port = -1;
    std::string mid;
    std::string direction = "sendrecv";
    std::vector<std::string> lines;
};

struct ParsedSdp
{
    std::vector<std::string> session;
    std::vector<Section> sections;
};

ParsedSdp Parse(const std::string& sdp)
{
    ParsedSdp parsed;
    for (const auto& line : SplitLines(sdp)) {
        if (StartsWith(line, "m=")) {
            Section section;
            const size_t media_end = line.find(' ', 2);
            section.media = line.substr(2, media_end == std::string::npos ? std::string::npos : media_end - 2);
            if (media_end != std::string::npos)
                section.port = std::atoi(line.c_str() + media_end + 1);
            section.lines.push_back(line);
            parsed.sections.push_back(section);
            continue;
        }
        if (parsed.sections.empty()) {
            parsed.session.push_back(line);
            continue;
        }
        Section& section = parsed.sections.back();
        section.lines.push_back(line);
        if (StartsWith(line, "a=mid:"))
            section.mid = line.substr(6);
        else if (line == "a=sendrecv" || line == "a=sendonly" || line == "a=recvonly" || line == "a=inactive")
            section.direction = line.substr(2);
    }
    return parsed;
}

int OpusPayloadType(const Section& section, std::string* rtpmap)
{
    for (const auto& line : section.lines) {
        if (!StartsWith(line, "a=rtpmap:"))
            continue;
        const size_t space = line.find(' ');
        if (space == std::string::npos)
            continue;
        const std::string codec = line.substr(space + 1);
        if (!StartsWith(codec, "opus/48000") && !StartsWith(codec, "OPUS/48000"))
            continue;
        *rtpmap = line;
        return std::atoi(line.c_str() + 9);
    }
    return 0;
}

} // namespace

MicrophoneOffer FindMicrophoneOffer(const std::string& offer_sdp)
{
    MicrophoneOffer result;
    const ParsedSdp offer = Parse(offer_sdp);

    const Section* game_audio = nullptr;
    const Section* voice = nullptr;
    for (const auto& section : offer.sections) {
        if (section.media != "audio")
            continue;
        if (!game_audio) {
            game_audio = &section;
            continue;
        }
        // The browser client prefers mid "3"; otherwise the last extra audio m-line.
        if (!voice || voice->mid != "3")
            voice = &section;
    }

    if (!voice) {
        result.reason = "no_voice_mline";
        return result;
    }
    result.mid = voice->mid;
    if (voice->mid.empty()) {
        result.reason = "no_mid";
        return result;
    }
    if (voice->port == 0) {
        result.reason = "port_zero";
        return result;
    }
    if (voice->direction == "sendonly" || voice->direction == "inactive") {
        result.reason = "direction_" + voice->direction;
        return result;
    }
    const int payload_type = OpusPayloadType(*voice, &result.rtpmap);
    if (payload_type <= 0) {
        result.reason = "no_opus";
        return result;
    }
    if (payload_type != kMicrophonePayloadType) {
        result.reason = "opus_pt_" + std::to_string(payload_type);
        return result;
    }
    const std::string fmtp_prefix = "a=fmtp:" + std::to_string(payload_type) + " ";
    for (const auto& line : voice->lines) {
        if (StartsWith(line, fmtp_prefix)) {
            result.fmtp = line;
            break;
        }
    }
    result.usable = true;
    return result;
}

std::string DescribeOfferMedia(const std::string& offer_sdp)
{
    std::string result;
    for (const auto& section : Parse(offer_sdp).sections) {
        if (!result.empty())
            result += " | ";
        result += section.media + " port=" + std::to_string(section.port) +
                  " mid=" + (section.mid.empty() ? "-" : section.mid) + " " + section.direction;
        if (section.media != "audio")
            continue;
        for (const auto& line : section.lines) {
            if (StartsWith(line, "a=rtpmap:"))
                result += " " + line.substr(9);
        }
    }
    return result;
}

std::string AddMicrophoneToAnswer(const std::string& answer_sdp,
                                  const std::string& offer_sdp,
                                  const MicrophoneOffer& microphone)
{
    if (!microphone.usable || microphone.mid.empty())
        return answer_sdp;

    ParsedSdp answer = Parse(answer_sdp);
    for (const auto& section : answer.sections) {
        if (section.mid == microphone.mid)
            return answer_sdp;
    }

    // The game sound is received only; the SSRC moves to the voice section.
    for (auto& section : answer.sections) {
        if (section.media != "audio")
            continue;
        std::vector<std::string> kept;
        for (const auto& line : section.lines) {
            if (StartsWith(line, "a=ssrc:"))
                continue;
            kept.push_back(line == "a=sendrecv" ? "a=recvonly" : line);
        }
        section.lines = kept;
    }

    Section voice;
    voice.media = "audio";
    voice.mid = microphone.mid;
    voice.lines.push_back("m=audio 9 UDP/TLS/RTP/SAVPF " + std::to_string(kMicrophonePayloadType));
    voice.lines.push_back("c=IN IP4 0.0.0.0");
    voice.lines.push_back(microphone.rtpmap);
    if (!microphone.fmtp.empty())
        voice.lines.push_back(microphone.fmtp);
    voice.lines.push_back("a=ssrc:" + std::to_string(kMicrophoneSsrc) + " cname:webrtc-opus");
    voice.lines.push_back("a=sendonly");
    voice.lines.push_back("a=mid:" + microphone.mid);
    voice.lines.push_back("a=rtcp-mux");

    // Keep the offer's m-line order: the voice goes before the first answer
    // section that comes after it in the offer.
    std::vector<std::string> offer_mids;
    for (const auto& section : Parse(offer_sdp).sections)
        offer_mids.push_back(section.mid);
    const auto offer_index = [&offer_mids](const std::string& mid) {
        for (size_t i = 0; i < offer_mids.size(); ++i) {
            if (!mid.empty() && offer_mids[i] == mid)
                return static_cast<int>(i);
        }
        return -1;
    };
    const int voice_index = offer_index(microphone.mid);
    size_t insert_at = answer.sections.size();
    for (size_t i = 0; i < answer.sections.size(); ++i) {
        if (offer_index(answer.sections[i].mid) > voice_index) {
            insert_at = i;
            break;
        }
    }
    // The candidates sit in the first section; keep them there.
    if (insert_at == 0 && !answer.sections.empty()) {
        std::vector<std::string> kept;
        for (const auto& line : answer.sections[0].lines) {
            if (StartsWith(line, "a=candidate:"))
                voice.lines.push_back(line);
            else
                kept.push_back(line);
        }
        answer.sections[0].lines = kept;
    }
    answer.sections.insert(answer.sections.begin() + static_cast<long>(insert_at), voice);

    bool bundle_found = false;
    for (auto& line : answer.session) {
        if (!StartsWith(line, "a=group:BUNDLE"))
            continue;
        bundle_found = true;
        const std::string padded = line + " ";
        if (padded.find(" " + microphone.mid + " ") == std::string::npos)
            line += " " + microphone.mid;
    }
    if (!bundle_found) {
        std::string bundle = "a=group:BUNDLE";
        for (const auto& section : answer.sections) {
            if (!section.mid.empty())
                bundle += " " + section.mid;
        }
        answer.session.push_back(bundle);
    }

    std::vector<std::string> out = answer.session;
    for (const auto& section : answer.sections)
        out.insert(out.end(), section.lines.begin(), section.lines.end());
    return JoinLines(out);
}

} // namespace nxnow::webrtc
