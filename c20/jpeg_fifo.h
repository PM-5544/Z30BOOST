#ifndef C20_FIFO_H
#define C20_FIFO_H
#include <stdint.h>
/* One owner at a time. Single-segment 70-unit Pool 16 FIFO (242.1 MiB) +
 * 2-unit Pool 16 staging buffer for dual-engine JPEG_ENC (0x114) = 72 units
 * total (leaving 8 units free for OEM handoff REMAIN(16)>=8, and 10 units
 * free once staging is returned before handoff). */
#define OUT_UNIT   3459072u
#define OUT_UNITS  70u
#define OUT_BYTES  (OUT_UNITS * OUT_UNIT)
#define OUT_WINDOW (4u * OUT_UNIT)
#define OUT_MAX    6711180u
#define OUT_MASK   127u
typedef struct { uint32_t addr, length, debit, frame_gen; } Ticket;
typedef struct {
    uint32_t base[2], span, cursor, used, high;
    uint32_t put, pop, pending, start, skip, switches;
    Ticket ticket[OUT_MASK + 1];
} JQueue;
static int jq_init(JQueue *q, uint32_t a, uint32_t b) {
    uint32_t span = OUT_BYTES;
    if (b || (a & 511u) || a < 0xd4e00000u || a > 0xe55e8000u - span) return 0;
    q->base[0] = a; q->base[1] = 0; q->span = span;
    q->put = q->pop = q->cursor = q->used = q->high = q->pending = q->start = q->skip = q->switches = 0;
    return 1;
}
static uint32_t jq_reserve(JQueue *q, uint32_t seq) {
    if (!q->span || q->pending || seq != q->put || seq == UINT32_MAX ||
        seq - q->pop > OUT_MASK) return 0;
    uint32_t p = q->cursor, off = p >= q->span ? p - q->span : p;
    uint32_t pad = q->span - off < OUT_WINDOW ? q->span - off : 0;
    if (OUT_BYTES - q->used < pad + OUT_WINDOW) return 0;
    p += pad;
    if (p == OUT_BYTES) p = 0;
    q->pending = 1; q->start = p; q->skip = pad;
    uint32_t peak = q->used + pad + OUT_WINDOW;
    if (peak > q->high) q->high = peak;
    return p >= q->span ? q->base[1] + p - q->span : q->base[0] + p;
}
/* Reserve exact 512B-aligned space for committing a completed JPEG_ENC (0x114)
 * frame while keeping the same OUT_WINDOW wrap invariant so owns_window() holds. */
static uint32_t jq_reserve_bytes(JQueue *q, uint32_t seq, uint32_t bytes) {
    uint32_t need = (bytes + 511u) & ~511u;
    if (!q->span || q->pending || seq != q->put || seq == UINT32_MAX ||
        seq - q->pop > OUT_MASK || bytes < 600u || bytes > OUT_MAX) return 0;
    uint32_t p = q->cursor, off = p >= q->span ? p - q->span : p;
    uint32_t pad = q->span - off < OUT_WINDOW ? q->span - off : 0;
    if (OUT_BYTES - q->used < pad + need) return 0;
    p += pad;
    if (p == OUT_BYTES) p = 0;
    q->pending = 1; q->start = p; q->skip = pad;
    uint32_t peak = q->used + pad + need;
    if (peak > q->high) q->high = peak;
    return p >= q->span ? q->base[1] + p - q->span : q->base[0] + p;
}
static int jq_publish_gen(JQueue *q, uint32_t seq, uint32_t bytes, uint32_t frame_gen, int fence) {
    if (!fence || !q->pending || seq != q->put || bytes < 600 || bytes > OUT_MAX) return 0;
    uint32_t p = q->start, n = (bytes + 511u) & ~511u;
    Ticket *t = &q->ticket[seq & OUT_MASK];
    t->addr = p >= q->span ? q->base[1] + (p - q->span) : q->base[0] + p;
    t->length = bytes; t->debit = n + q->skip; t->frame_gen = frame_gen;
    q->used += t->debit; q->cursor = p + n;
    if (q->skip) q->switches++;
    q->put++; q->pending = 0;
    return 1;
}
__attribute__((unused)) static int jq_publish(JQueue *q, uint32_t seq, uint32_t bytes, int fence) {
    return jq_publish_gen(q, seq, bytes, seq, fence);
}
static const Ticket *jq_front(const JQueue *q, uint32_t seq) {
    if (seq != q->pop || seq >= q->put) return 0;
    return &q->ticket[seq & OUT_MASK];
}
static int jq_retire(JQueue *q, uint32_t seq, uint32_t bytes, int closed) {
    const Ticket *t = jq_front(q, seq);
    if (!t || !closed || t->length != bytes || t->debit > q->used) return 0;
    q->used -= t->debit; q->pop++;
    if (!q->used && !q->pending) q->cursor = 0;
    return 1;
}
#endif
