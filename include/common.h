#pragma once
#include <stdint.h>
#include <stddef.h>
#include <sys/iomsg.h>
#define BROKER_NAME   "ubicomp_broker"
#define MSG_SAMPLE    (_IO_MAX + 1)
#define MSG_GET_TELEM (_IO_MAX + 2)
#define TTL_NS        (500ULL*1000000ULL)   /* replace with the paper's TTL */
#define SECRET        0xA5C3F00Du

typedef struct {
    uint16_t type; uint32_t seq; uint64_t ts_ns;
    float soil, flow, pressure; uint32_t chk;
} sample_msg_t;

typedef struct { uint32_t accepted, rejected_chk, rejected_replay, rejected_ttl; float last_soil; } telem_t;

static inline uint32_t chk_calc(const sample_msg_t *m) {
    const uint8_t *p = (const uint8_t*)m; uint32_t h = 2166136261u ^ SECRET;
    for (unsigned i = 0; i < offsetof(sample_msg_t, chk); i++) { h ^= p[i]; h *= 16777619u; }
    return h;
}