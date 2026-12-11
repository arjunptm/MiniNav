#pragma once

#include <cstddef>
#include <cstdint>

namespace aap_mic {
constexpr unsigned sample_rate = 16000;
constexpr unsigned pcm_bytes = 2048 * sizeof(int16_t);
constexpr unsigned timestamp_bytes = 8;

inline void write_timestamp(uint8_t *dest, uint64_t microseconds) {
    for (unsigned i = 0; i < timestamp_bytes; ++i)
        dest[i] = static_cast<uint8_t>(microseconds >> (56 - 8 * i));
}

// The caller serializes lifecycle, transmission and ACKs with the AAP TX lock.
struct Session {
    uint32_t id = 0;
    unsigned limit = 0, unacked = 0;
    bool requested = false, streaming = false;

    bool open(int64_t window) {
        if (window < 1 || window > 4096) return false;
        if (requested) return true;
        if (++id == 0) ++id;
        limit = window < 4 ? static_cast<unsigned>(window) : 4;
        requested = true;
        return true;
    }

    bool can_send(uint32_t session) const {
        return requested && streaming && id == session && unacked < limit;
    }

    bool ack(int64_t session, int64_t count) {
        if (!streaming || session != id || count <= 0 || count > unacked) return false;
        unacked -= static_cast<unsigned>(count);
        return true;
    }

    void close() {
        requested = streaming = false;
        limit = unacked = 0;
    }
};
}
