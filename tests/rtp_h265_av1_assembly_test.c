#include "rtp.h"

#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static uint32_t now_ms;
static int completed_frames;
static size_t last_size;
static uint8_t last_data[128];

uint32_t ports_get_epoch_time(void) {
  return now_ms;
}

static void on_video_packet(const PeerVideoPacket* packet, void* user_data) {
  (void)user_data;
  completed_frames++;
  assert(packet->size <= sizeof(last_data));
  last_size = packet->size;
  memcpy(last_data, packet->data, packet->size);
}

static void receive(RtpDecoder* decoder, uint16_t sequence, uint32_t timestamp,
                    int marker, const uint8_t* payload, size_t size) {
  uint8_t packet[128] = {0x80, 103};
  assert(size <= sizeof(packet) - 12);
  packet[1] |= marker ? 0x80 : 0;
  packet[2] = (uint8_t)(sequence >> 8);
  packet[3] = (uint8_t)sequence;
  packet[4] = (uint8_t)(timestamp >> 24);
  packet[5] = (uint8_t)(timestamp >> 16);
  packet[6] = (uint8_t)(timestamp >> 8);
  packet[7] = (uint8_t)timestamp;
  packet[11] = 42;
  memcpy(packet + 12, payload, size);
  rtp_decoder_decode(decoder, packet, size + 12);
}

static void expect(const uint8_t* expected, size_t size) {
  assert(last_size == size);
  assert(memcmp(last_data, expected, size) == 0);
}

/* ---- H.265 ---- */

static void h265_single_idr(RtpDecoder* decoder) {
  const uint8_t idr[] = {0x26, 0x01, 0xaa};
  const uint8_t expected[] = {0, 0, 0, 1, 0x26, 0x01, 0xaa};
  receive(decoder, 100, 1000, 1, idr, sizeof(idr));
  assert(completed_frames == 1);
  expect(expected, sizeof(expected));
}

/* VPS, SPS and PPS in one aggregation packet, then an IDR in two fragments;
 * a later IDR sent alone gets the cached parameter sets in front of it. */
static void h265_aggregation_and_fragments(RtpDecoder* decoder) {
  const uint8_t aggregation[] = {0x60, 0x01,
                                 0x00, 0x03, 0x40, 0x01, 0x0c,
                                 0x00, 0x03, 0x42, 0x01, 0x01,
                                 0x00, 0x03, 0x44, 0x01, 0xc1};
  const uint8_t first[] = {0x62, 0x01, 0x80 | 19, 0xb0};
  const uint8_t last[] = {0x62, 0x01, 0x40 | 19, 0xb1};
  const uint8_t expected[] = {0, 0, 0, 1, 0x40, 0x01, 0x0c,
                              0, 0, 0, 1, 0x42, 0x01, 0x01,
                              0, 0, 0, 1, 0x44, 0x01, 0xc1,
                              0, 0, 0, 1, 0x26, 0x01, 0xb0, 0xb1};
  receive(decoder, 100, 1000, 0, aggregation, sizeof(aggregation));
  receive(decoder, 101, 1000, 0, first, sizeof(first));
  receive(decoder, 102, 1000, 1, last, sizeof(last));
  assert(completed_frames == 1);
  expect(expected, sizeof(expected));

  const uint8_t alone[] = {0x26, 0x01, 0xcc};
  const uint8_t with_sets[] = {0, 0, 0, 1, 0x40, 0x01, 0x0c,
                               0, 0, 0, 1, 0x42, 0x01, 0x01,
                               0, 0, 0, 1, 0x44, 0x01, 0xc1,
                               0, 0, 0, 1, 0x26, 0x01, 0xcc};
  receive(decoder, 103, 2000, 1, alone, sizeof(alone));
  assert(completed_frames == 2);
  expect(with_sets, sizeof(with_sets));

  /* A P-frame gets nothing added. */
  const uint8_t trail[] = {0x02, 0x01, 0xdd};
  const uint8_t trail_expected[] = {0, 0, 0, 1, 0x02, 0x01, 0xdd};
  receive(decoder, 104, 3000, 1, trail, sizeof(trail));
  assert(completed_frames == 3);
  expect(trail_expected, sizeof(trail_expected));
}

static void h265_lost_fragment(RtpDecoder* decoder) {
  const uint8_t first[] = {0x62, 0x01, 0x80 | 1, 0xb0};
  const uint8_t last[] = {0x62, 0x01, 0x40 | 1, 0xb1};
  receive(decoder, 100, 1000, 0, first, sizeof(first));
  receive(decoder, 102, 1000, 1, last, sizeof(last));
  now_ms += RTP_REORDER_MAX_HOLD_MS;
  rtp_decoder_poll(decoder);
  assert(completed_frames == 0);
  assert(decoder->access_units_dropped == 1);
}

/* ---- AV1 ---- */

/* Two OBUs without size fields: a sequence header (with a length) and a key
 * frame (the last element, without one). */
static void av1_two_elements(RtpDecoder* decoder) {
  const uint8_t payload[] = {0x20,
                             0x04, 0x08, 0x00, 0x00, 0x00,
                             0x30, 0x10, 0xab};
  const uint8_t expected[] = {0x12, 0x00,
                              0x0a, 0x03, 0x00, 0x00, 0x00,
                              0x32, 0x02, 0x10, 0xab};
  receive(decoder, 100, 1000, 1, payload, sizeof(payload));
  assert(completed_frames == 1);
  expect(expected, sizeof(expected));
}

static void av1_fragmented_obu(RtpDecoder* decoder) {
  const uint8_t first[] = {0x40 | 0x10, 0x30, 0x10, 0x01};
  const uint8_t second[] = {0x80 | 0x40 | 0x10, 0x02};
  const uint8_t third[] = {0x80 | 0x10, 0x03};
  const uint8_t expected[] = {0x12, 0x00, 0x32, 0x04, 0x10, 0x01, 0x02, 0x03};
  receive(decoder, 100, 1000, 0, first, sizeof(first));
  receive(decoder, 101, 1000, 0, second, sizeof(second));
  receive(decoder, 102, 1000, 1, third, sizeof(third));
  assert(completed_frames == 1);
  expect(expected, sizeof(expected));
}

/* W = 0: every element has a length. A temporal delimiter is dropped (one is
 * written in front), an OBU that already has its size is kept as it is. */
static void av1_lengths_and_sizes(RtpDecoder* decoder) {
  const uint8_t payload[] = {0x00,
                             0x01, 0x10,
                             0x03, 0x32, 0x01, 0x40};
  const uint8_t expected[] = {0x12, 0x00, 0x32, 0x01, 0x40};
  receive(decoder, 100, 1000, 1, payload, sizeof(payload));
  assert(completed_frames == 1);
  expect(expected, sizeof(expected));
}

/* The start of a fragmented OBU is lost: the temporal unit is not delivered. */
static void av1_lost_start(RtpDecoder* decoder) {
  const uint8_t continuation[] = {0x80 | 0x10, 0x02, 0x03};
  receive(decoder, 100, 1000, 1, continuation, sizeof(continuation));
  assert(completed_frames == 0);
  assert(decoder->access_units_dropped == 1);

  const uint8_t whole[] = {0x10, 0x30, 0x20};
  const uint8_t expected[] = {0x12, 0x00, 0x32, 0x01, 0x20};
  receive(decoder, 101, 2000, 1, whole, sizeof(whole));
  assert(completed_frames == 1);
  expect(expected, sizeof(expected));
}

static void av1_bad_length(RtpDecoder* decoder) {
  const uint8_t payload[] = {0x00, 0x09, 0x30, 0x10};
  receive(decoder, 100, 1000, 1, payload, sizeof(payload));
  assert(completed_frames == 0);
  assert(decoder->access_units_dropped == 1);
}

int main(void) {
  const struct {
    const char* name;
    MediaCodec codec;
    void (*run)(RtpDecoder*);
  } cases[] = {
    {"h265_single_idr", CODEC_H265, h265_single_idr},
    {"h265_aggregation_and_fragments", CODEC_H265, h265_aggregation_and_fragments},
    {"h265_lost_fragment", CODEC_H265, h265_lost_fragment},
    {"av1_two_elements", CODEC_AV1, av1_two_elements},
    {"av1_fragmented_obu", CODEC_AV1, av1_fragmented_obu},
    {"av1_lengths_and_sizes", CODEC_AV1, av1_lengths_and_sizes},
    {"av1_lost_start", CODEC_AV1, av1_lost_start},
    {"av1_bad_length", CODEC_AV1, av1_bad_length},
  };

  for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
    RtpDecoder decoder;
    now_ms = 1000;
    completed_frames = 0;
    last_size = 0;
    rtp_decoder_init(&decoder, cases[i].codec, NULL, NULL);
    rtp_decoder_set_video_callback(&decoder, on_video_packet);
    cases[i].run(&decoder);
    rtp_decoder_cleanup(&decoder);
    puts(cases[i].name);
  }
  return 0;
}
