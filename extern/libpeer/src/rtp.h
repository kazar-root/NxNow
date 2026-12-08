#ifndef RTP_H_
#define RTP_H_

#include <stdint.h>
#include <stddef.h>

#ifdef __BYTE_ORDER
#define __BIG_ENDIAN 4321
#define __LITTLE_ENDIAN 1234
#elif defined(__SWITCH__)
#define __BIG_ENDIAN 4321
#define __LITTLE_ENDIAN 1234
#define __BYTE_ORDER __LITTLE_ENDIAN
#elif __APPLE__
#include <machine/endian.h>
// Darwin names these __DARWIN_*: without __BYTE_ORDER the bitfield layouts
// below fell to the big-endian branch on iPhone and iPad, so every RTCP
// header written (PLI, NACK) had version 0 and the server dropped it, and
// the RTP payload type read back wrong (RED 63 became 31).
#define __BIG_ENDIAN 4321
#define __LITTLE_ENDIAN 1234
#if __DARWIN_BYTE_ORDER == __DARWIN_BIG_ENDIAN
#define __BYTE_ORDER __BIG_ENDIAN
#else
#define __BYTE_ORDER __LITTLE_ENDIAN
#endif
#else
#include <endian.h>
#endif

#include "config.h"
#include "peer_connection.h"

typedef enum RtpPayloadType {

  PT_PCMU = 0,
  PT_PCMA = 8,
  PT_G722 = 9,
  PT_H264 = 96,
  PT_OPUS = 111

} RtpPayloadType;

typedef enum RtpSsrc {

  SSRC_H264 = 1,
  SSRC_PCMA = 4,
  SSRC_PCMU = 5,
  SSRC_OPUS = 6,

} RtpSsrc;

typedef struct RtpHeader {
#if __BYTE_ORDER == __BIG_ENDIAN
  uint16_t version : 2;
  uint16_t padding : 1;
  uint16_t extension : 1;
  uint16_t csrccount : 4;
  uint16_t markerbit : 1;
  uint16_t type : 7;
#elif __BYTE_ORDER == __LITTLE_ENDIAN
  uint16_t csrccount : 4;
  uint16_t extension : 1;
  uint16_t padding : 1;
  uint16_t version : 2;
  uint16_t type : 7;
  uint16_t markerbit : 1;
#endif
  uint16_t seq_number;
  uint32_t timestamp;
  uint32_t ssrc;
  uint32_t csrc[0];

} RtpHeader;

typedef struct RtpPacket {
  RtpHeader header;
  uint8_t payload[0];

} RtpPacket;

typedef struct RtpMap {
  int pt_h264;
  int pt_opus;
  int pt_pcma;

} RtpMap;

typedef struct RtpEncoder RtpEncoder;
typedef struct RtpDecoder RtpDecoder;
typedef void (*RtpOnPacket)(uint8_t* packet, size_t bytes, void* user_data);
typedef void (*RtpOnAudioPacket)(const PeerAudioPacket* packet, void* user_data);
typedef void (*RtpOnVideoPacket)(const PeerVideoPacket* packet, void* user_data);

// Dynamic 720p frames regularly span more than eight RTP packets. A tiny
// window turns normal UDP burst reordering into artificial packet loss.
// A heavy 720p frame at 15-20 Mbps is ~60-80 packets that Wi-Fi delivers in
// one burst, so the packet bound must cover a frame plus a NACK round trip.
// The time bound caps the wait for a retransmission (adaptive, RTT-based).
// NxNow widens both (CMakeLists.txt, mobile.cmake): at high bitrates a
// picture plus a retransmission's round trip spans several hundred packets.
#ifndef RTP_REORDER_WINDOW
#define RTP_REORDER_WINDOW 256
#endif
#ifndef RTP_REORDER_MAX_HOLD_PACKETS
#define RTP_REORDER_MAX_HOLD_PACKETS 192
#endif
// The GeForce NOW clients wait 52 ms for a missing packet; NxNow does too
// (CMakeLists.txt and cmake/mobile.cmake set it).
#ifndef RTP_REORDER_MAX_HOLD_MS
#define RTP_REORDER_MAX_HOLD_MS 45
#endif
#define RTP_REORDER_PACKET_CAPACITY (CONFIG_MTU + 256)

struct RtpDecoder {
  RtpPayloadType type;
  RtpOnPacket on_packet;
  RtpOnAudioPacket on_audio_packet;
  RtpOnVideoPacket on_video_packet;
  int (*decode_func)(RtpDecoder* rtp_decoder, uint8_t* data, size_t size);
  void* user_data;
  uint8_t* nalu_buf;
  size_t nalu_capacity;
  size_t nalu_offset;
  uint8_t* au_buf;
  size_t au_capacity;
  size_t au_offset;
  uint32_t au_timestamp;
  uint32_t au_ssrc;
  uint8_t au_started;
  uint8_t au_has_vcl;
  uint8_t au_has_sps;
  uint8_t au_has_pps;
  uint8_t au_has_vps;
  uint8_t au_damaged;
  uint8_t cached_vps[256];
  size_t cached_vps_size;
  uint8_t cached_sps[512];
  size_t cached_sps_size;
  uint8_t cached_pps[256];
  size_t cached_pps_size;
  uint16_t last_seq_number;
  uint8_t has_last_seq_number;
  uint8_t fragment_started;
  uint8_t fragment_damaged;
  uint32_t packets_received;
  uint32_t sequence_gaps;
  uint32_t nal_units_completed;
  uint32_t access_units_completed;
  uint32_t access_units_dropped;
  uint32_t single_packets;
  uint32_t stap_packets;
  uint32_t fu_packets;
  uint8_t* reorder_buf;
  size_t reorder_sizes[RTP_REORDER_WINDOW];
  uint16_t reorder_sequences[RTP_REORDER_WINDOW];
  uint8_t reorder_used[RTP_REORDER_WINDOW];
  uint16_t reorder_expected_sequence;
  uint8_t reorder_has_expected_sequence;
  uint8_t reorder_gap_active;
  uint32_t reorder_gap_started_ms;
  uint32_t reorder_max_hold_ms;
  uint32_t reorder_buffered_packets;
  uint32_t reordered_packets;
  uint32_t late_packets_dropped;
  uint32_t forced_sequence_skips;
};

struct RtpEncoder {
  RtpPayloadType type;
  RtpOnPacket on_packet;
  int (*encode_func)(RtpEncoder* rtp_encoder, uint8_t* data, size_t size);
  void* user_data;
  uint16_t seq_number;
  uint32_t ssrc;
  uint32_t timestamp;
  uint32_t timestamp_increment;
  uint8_t buf[CONFIG_MTU + 128];
};

int rtp_packet_validate(uint8_t* packet, size_t size);

void rtp_encoder_init(RtpEncoder* rtp_encoder, MediaCodec codec, RtpOnPacket on_packet, void* user_data);

int rtp_encoder_encode(RtpEncoder* rtp_encoder, const uint8_t* data, size_t size);

void rtp_decoder_init(RtpDecoder* rtp_decoder, MediaCodec codec, RtpOnPacket on_packet, void* user_data);

void rtp_decoder_set_audio_callback(RtpDecoder* rtp_decoder, RtpOnAudioPacket on_packet);
void rtp_decoder_set_video_callback(RtpDecoder* rtp_decoder, RtpOnVideoPacket on_packet);

void rtp_decoder_cleanup(RtpDecoder* rtp_decoder);

int rtp_decoder_decode(RtpDecoder* rtp_decoder, const uint8_t* data, size_t size);

void rtp_decoder_poll(RtpDecoder* rtp_decoder);

void rtp_decoder_set_reorder_max_hold_ms(RtpDecoder* rtp_decoder, uint32_t hold_ms);

// How long a sequence gap may wait for its NACK retransmission: about 1.5x the
// measured RTT plus a few ms, never below floor_ms nor above the hard cap.
uint32_t rtp_adaptive_reorder_hold_ms(uint32_t floor_ms, uint32_t rtt_ms);

uint32_t rtp_get_ssrc(uint8_t* packet);

#endif  // RTP_H_
