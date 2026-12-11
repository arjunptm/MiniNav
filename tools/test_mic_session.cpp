#include <cassert>
#include "../main/aap_mic.h"

int main() {
    aap_mic::Session voice;
    assert(!voice.open(0) && !voice.open(-1) && !voice.open(4097));
    assert(!voice.requested && !voice.can_send(0));
    assert(voice.open(1));
    const auto first = voice.id;
    assert(first && !voice.can_send(first));  // the open response has not been sent
    assert(voice.open(4) && voice.id == first && voice.limit == 1);
    voice.streaming = true;
    assert(voice.can_send(first));
    ++voice.unacked;
    assert(!voice.can_send(first));
    assert(!voice.ack(first, 2) && !voice.ack(first, 0) && !voice.ack(first + 1, 1));
    assert(voice.ack(first, 1) && voice.can_send(first));
    voice.close();
    assert(!voice.can_send(first) && !voice.ack(first, 1));
    assert(voice.open(4096) && voice.limit == 4 && voice.unacked == 0);
    voice.streaming = true;
    assert(!voice.can_send(first) && voice.can_send(voice.id));
    voice.unacked = 4;
    assert(!voice.can_send(voice.id) && voice.ack(voice.id, 4) && voice.can_send(voice.id));

    static_assert(aap_mic::sample_rate == 16000 && aap_mic::pcm_bytes == 4096);
    uint8_t header[aap_mic::timestamp_bytes] = {};
    aap_mic::write_timestamp(header, UINT64_C(0x0102030405060708));
    for (unsigned i = 0; i < sizeof(header); ++i) assert(header[i] == i + 1);
}
