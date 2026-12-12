#pragma once

#include <cstddef>
#include <cstdint>

namespace aap_mic {
constexpr unsigned sample_rate = 16000;
constexpr unsigned pcm_bytes = 2048 * sizeof(int16_t);
constexpr unsigned timestamp_bytes = 8;

struct Heap {
    size_t internal_free = 0, internal_largest = 0;
    size_t dma_free = 0, dma_largest = 0;

    bool allows_capture() const {
        // The S3 AES fallback can need two 1,600-byte aligned buffers plus descriptors.
        // Leave provisional headroom for those allocations and concurrent projection.
        return internal_free >= 8 * 1024 && dma_free >= 6 * 1024 && dma_largest >= 4 * 1024;
    }

    bool allows_preparation() const {
        // Allow an additional 3 KiB for the observed RX/codec preparation cost and margin.
        return allows_capture() && internal_free >= 11 * 1024 && dma_free >= 9 * 1024;
    }
};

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
