/* Event dispatcher for C20 burst (V91: Free-Slot Pool 0 + Latest-Frame-First
 * MIPU scheduling for zero-drift live view + 4-slot YC ring + Dual Hardware
 * JPEG_ENC 0x114 adaptive parallel encoding).
 * One owner only. No OS calls or MMIO here. */
#ifndef C20_STREAM_H
#define C20_STREAM_H
#include "../jpeg_fifo.h"
typedef uint32_t u32;
typedef uint64_t u64;
enum { READY=1, M_DONE=2, M_RETIRED=3, J_DONE=4, FILE_CLOSED=5, SWITCHED=6, TAIL_DONE=7, J2_DONE=8, J2_COMMIT=9 };
enum { DO_NOTHING=0, START_M=1, START_J=2, START_SD=4, SWITCH=8, START_TAIL=16, START_J2=32 };
enum { FAST=0, BARRIER=1, WAIT_ACK=2, SUSTAIN=3 };
enum { E_LATE=1,E_PRESSURE,E_G0,E_M,E_REUSE,E_J,E_WRITE,E_BARRIER,E_LEASE,E_CLOCK };
enum { RSLOT_FREE=0, RSLOT_CAP=1, RSLOT_READY=2, RSLOT_MIPU=3 };
enum { YSLOT_FREE=0, YSLOT_MIPU=1, YSLOT_READY=2, YSLOT_JPG=3, YSLOT_JPG2=4 };
#define Q20 7348u
#ifndef BURST_LIMIT
#define BURST_LIMIT 104u
#endif
#define CPU_MS 48000ull
#ifndef TAIL_SLOTS
#define TAIL_SLOTS 2u
#endif
#define RAW_COUNT 25u
#define RAW_LIMIT 23u
#define YC_COUNT  4u
#define YC_TAIL_COUNT 2u
typedef struct {
    JQueue q;
    u32 a,visible,m,r,j,w,mode,active,stop,error,template_ready;
    u32 raw[RAW_COUNT],yc[YC_COUNT];
    u32 maxraw,maxyc,maxjpeg,jobaddr;
    u32 tail_bytes, tail_dst, moves;
    u64 reserved;
    uint8_t  raw_state[RAW_COUNT];
    uint8_t  yc_state[YC_COUNT];
    uint8_t  gen_slot[BURST_LIMIT];
    uint8_t  prefer_latest;
    uint16_t raw_gen[RAW_COUNT];
    uint16_t yc_gen[YC_COUNT];
    u32      lff_picks;
    u32      last_mipu_slot;
    u32      last_mipu_yc;
    u32      last_mipu_gen;
    u32      last_jpg_yc;
    u32      last_jpg_gen;
    /* Dual hardware JPEG_ENC (0x114) staging & commit state */
    u32      jpg2_addr;       /* 2-unit Pool 16 staging buffer base (0 = disabled) */
    u32      jpg2_mode;       /* 0=adaptive (yc_ready>=2 or stop), 1=always, 2=off */
    u32      j2_done_cnt;     /* frames successfully encoded by 0x114 */
    u32      j2_fallback_cnt; /* automatic fallbacks to 0x113 if 0x114 failed */
    u32      j2_pending_gen;  /* finished 0x114 frame_gen waiting to commit to JQueue */
    u32      j2_pending_n;    /* finished 0x114 byte count (>0 means commit pending) */
    u32      last_jpg2_yc;
    u32      last_jpg2_gen;
} Control;
typedef struct { u32 type, gen, slot, addr, n, seq; } Command;
static u32 larger(u32 a, u32 b) { return a > b ? a : b; }
#ifdef MODEL_PHASE
static u64 phase(u32 edge);
#else
_Static_assert(BURST_LIMIT <= 500u, "phase width");
static u64 phase(u32 edge) { return (edge * Q20 * 980u + 1u) / 3u; }
#endif
#define BASE_FRAMES 100u

static void plan_handoff(Control *s) {
    if (s->mode == FAST && s->stop && !s->error) s->mode = BARRIER;
}
static void fail(Control *s, u32 code) {
    s->stop = 1;
    if (!s->error) s->error = code;
}

static u32 alloc_free_raw_slot(const Control *s, u32 start, int allow_slot0) {
    for (u32 step = 0u; step < RAW_COUNT; step++) {
        u32 k = (start + step) % RAW_COUNT;
        if (!allow_slot0 && k == 0u) continue;
        if (s->raw_state[k] == RSLOT_FREE && !s->raw[k]) return k;
    }
    return RAW_COUNT;
}

static int admit_slot(Control *s, u64 now, u32 held, u32 bank_ok, u32 slot) {
    if (s->stop) return 0;
    if (!held) { s->stop = 1; return 0; }
    if (s->a >= BURST_LIMIT) { fail(s, E_CLOCK); return 0; }
    u64 due = phase(s->a);
    if (!bank_ok || now + 960 < due || now > due + 960) { fail(s, E_LATE); return 0; }
    u32 i = s->a;
    if (i - s->r >= RAW_LIMIT) { s->stop = E_PRESSURE; return 0; }
    if (slot >= RAW_COUNT || s->raw[slot] || s->raw_state[slot] != RSLOT_FREE) {
        fail(s, E_REUSE); return 0;
    }
    s->raw[slot] = i + 1u;
    s->raw_state[slot] = RSLOT_CAP;
    s->raw_gen[slot] = (uint16_t)i;
    s->gen_slot[i] = (uint8_t)slot;
    s->a++;
    s->maxraw = larger(s->maxraw, s->a - s->r);
    return 1;
}

__attribute__((unused)) static int admit(Control *s, u64 now, u32 held, u32 bank_ok) {
    u32 slot = s->a ? alloc_free_raw_slot(s, s->a % RAW_COUNT, 1) : 0u;
    return admit_slot(s, now, held, bank_ok, slot);
}

static void complete_slot(Control *s, u32 type, u32 gen, u32 slot_arg, u32 n, u32 ok, u32 seq) {
    if (s->error && !(ok && (type == J_DONE || type == J2_DONE || type == J2_COMMIT || type == FILE_CLOSED))) return;
    switch (type) {
    case READY:
        if (!ok || gen >= s->a || slot_arg >= RAW_COUNT ||
            s->raw[slot_arg] != gen + 1u || s->raw_state[slot_arg] != RSLOT_CAP ||
            s->raw_gen[slot_arg] != gen) {
            fail(s, E_G0); break;
        }
        s->raw_state[slot_arg] = RSLOT_READY;
        ++s->visible;
        break;
    case M_DONE:
        if (!ok || !(s->active & START_M) || slot_arg >= YC_COUNT ||
            s->yc_state[slot_arg] != YSLOT_MIPU || s->yc[slot_arg] != gen + 1u ||
            s->yc_gen[slot_arg] != gen || gen != s->last_mipu_gen) {
            fail(s, E_M); break;
        }
        s->yc_state[slot_arg] = YSLOT_READY;
        ++s->m;
        s->active &= ~START_M;
        break;
    case M_RETIRED:
        if (!ok || slot_arg >= RAW_COUNT || s->raw[slot_arg] != gen + 1u ||
            s->raw_state[slot_arg] != RSLOT_MIPU || s->raw_gen[slot_arg] != gen) {
            fail(s, E_REUSE); break;
        }
        s->raw[slot_arg] = 0u;
        s->raw_state[slot_arg] = RSLOT_FREE;
        ++s->r;
        break;
    case J_DONE:
        if (!(s->active & START_J) || slot_arg >= YC_COUNT ||
            s->yc_state[slot_arg] != YSLOT_JPG || s->yc[slot_arg] != gen + 1u ||
            !ok || !s->q.pending || seq != s->q.put || n < 600u || n > OUT_MAX) {
            fail(s, E_J); break;
        }
        if (!jq_publish_gen(&s->q, seq, n, gen, 1)) { fail(s, E_J); break; }
        s->yc[slot_arg] = 0u;
        s->yc_state[slot_arg] = YSLOT_FREE;
        ++s->j;
        s->active &= ~START_J;
        break;
    case J2_DONE:
        if (!(s->active & START_J2) || slot_arg >= YC_COUNT ||
            s->yc_state[slot_arg] != YSLOT_JPG2 || s->yc[slot_arg] != gen + 1u) {
            fail(s, E_J); break;
        }
        s->active &= ~START_J2;
        if (!ok || n < 600u || n > OUT_MAX) {
            /* Graceful automatic fallback: return YC slot to 0x113 and disable 0x114! */
            s->yc_state[slot_arg] = YSLOT_READY;
            s->jpg2_mode = 2u;
            s->j2_fallback_cnt++;
            break;
        }
        /* Free YC slot immediately so MIPU can reuse it while staging awaits JQueue commit. */
        s->yc[slot_arg] = 0u;
        s->yc_state[slot_arg] = YSLOT_FREE;
        s->j2_pending_gen = gen;
        s->j2_pending_n = n;
        break;
    case J2_COMMIT:
        if (!(s->active & START_TAIL) || !ok || !s->q.pending || seq != s->q.put ||
            !s->j2_pending_n || gen != s->j2_pending_gen || n != s->j2_pending_n) {
            fail(s, E_J); break;
        }
        if (!jq_publish_gen(&s->q, seq, n, gen, 1)) { fail(s, E_J); break; }
        s->j2_pending_n = 0u;
        s->j2_pending_gen = 0u;
        ++s->j;
        ++s->j2_done_cnt;
        s->active &= ~START_TAIL;
        break;
    case FILE_CLOSED:
        if (!(s->active & START_SD) || seq != s->w || !jq_retire(&s->q, seq, n, ok)) {
            fail(s, E_WRITE); break;
        }
        ++s->w;
        s->active &= ~START_SD;
        break;
    default:
        fail(s, E_CLOCK);
    }
}

__attribute__((unused)) static void complete(Control *s, u32 type, u32 i, u32 n, u32 ok) {
    if (type == READY) {
        u32 sl = (i < BURST_LIMIT) ? s->gen_slot[i] : RAW_COUNT;
        complete_slot(s, READY, i, sl, n, ok, i);
    } else if (type == M_DONE) {
        complete_slot(s, M_DONE, i, s->last_mipu_yc, n, ok, s->m);
    } else if (type == M_RETIRED) {
        complete_slot(s, M_RETIRED, i, s->last_mipu_slot, n, ok, s->r);
    } else if (type == J_DONE) {
        complete_slot(s, J_DONE, i, s->last_jpg_yc, n, ok, s->j);
    } else if (type == FILE_CLOSED) {
        complete_slot(s, FILE_CLOSED, i, 0u, n, ok, s->w);
    } else {
        fail(s, E_CLOCK);
    }
}

static int can_finish_yc(const Control *s) {
    const JQueue *q = &s->q;
    u32 prior = s->m - s->j;
    u32 need = OUT_WINDOW + prior * ((OUT_MAX + 511u) & ~511u);
    u32 room = q->span - q->cursor;
    if (room < OUT_WINDOW) need += room;
    else if (room < need) need += OUT_WINDOW - 512u;
    return q->span >= q->used && q->span - q->used >= need;
}

static Command issue(Control *s, u64 now) {
    const Command idle = {0};
    if (s->error || s->mode == WAIT_ACK) return idle;
    if (s->mode == BARRIER && s->m == s->j && !s->j2_pending_n &&
        !(s->active & (START_M | START_J | START_J2 | START_TAIL))) return idle;
    (void)now;
    int sd_allowed = s->mode != WAIT_ACK;
    if (sd_allowed && s->w < s->j && !(s->active & START_SD)) {
        const Ticket *t = jq_front(&s->q, s->w);
        if (!t) { fail(s, E_LEASE); return idle; }
        s->active |= START_SD;
        return (Command){START_SD, t->frame_gen, 0u, t->addr, t->length, s->w};
    }
    /* Priority 2: commit completed 0x114 JPEG into JQueue as soon as q.pending==0 (<2.5ms memcpy). */
    if (s->j2_pending_n && !(s->active & (START_J | START_TAIL)) && !s->q.pending) {
        u32 dst = jq_reserve_bytes(&s->q, s->j, s->j2_pending_n);
        if (dst) {
            s->active |= START_TAIL;
            s->maxjpeg = larger(s->maxjpeg, s->j + 1u - s->w);
            return (Command){START_TAIL, s->j2_pending_gen, 0u, dst, s->j2_pending_n, s->j};
        }
    }
    /* Priority 3: primary hardware JPEG_CODEC (0x113). */
    if (!(s->active & (START_J | START_TAIL)) && !s->q.pending && s->j < s->m) {
        u32 best_y = YC_COUNT, best_gen = UINT32_MAX;
        for (u32 y = 0u; y < YC_COUNT; y++) {
            if (s->yc_state[y] == YSLOT_READY && s->yc[y]) {
                if (s->yc_gen[y] < best_gen) {
                    best_gen = s->yc_gen[y];
                    best_y = y;
                }
            }
        }
        if (best_y < YC_COUNT) {
            u32 addr = jq_reserve(&s->q, s->j);
            if (addr) {
                s->yc_state[best_y] = YSLOT_JPG;
                s->last_jpg_yc = best_y;
                s->last_jpg_gen = best_gen;
                s->active |= START_J;
                s->jobaddr = addr;
                s->maxjpeg = larger(s->maxjpeg, s->j + 1u - s->w);
                return (Command){START_J, best_gen, best_y, addr, OUT_WINDOW, s->j};
            }
        }
    }
    /* Priority 4: secondary hardware JPEG_ENC (0x114) concurrent acceleration in FAST/BARRIER mode! */
    if ((s->mode == FAST || s->mode == BARRIER) && s->jpg2_addr && s->jpg2_mode < 2u &&
        (s->active & START_J) && !(s->active & (START_J2 | START_TAIL)) && !s->j2_pending_n) {
        u32 ready_cnt = 0u, best_y = YC_COUNT, best_gen = UINT32_MAX;
        for (u32 y = 0u; y < YC_COUNT; y++) {
            if (s->yc_state[y] == YSLOT_READY && s->yc[y]) {
                ready_cnt++;
                if (s->yc_gen[y] < best_gen) {
                    best_gen = s->yc_gen[y];
                    best_y = y;
                }
            }
        }
        /* Default mode 0 (post-burst/tail-only): keep 0x114 OFF during active capture
         * so it never contends with MIPU+IPU live-view smoothness, then fire 0x114 on
         * BARRIER (s->stop) to speed up post-burst YC drain! Mode 1 = always dual, 2 = off. */
        int want_j2 = (s->jpg2_mode == 1u) ? (ready_cnt >= 1u)
                    : (s->stop && ready_cnt >= 1u);
        if (want_j2 && best_y < YC_COUNT) {
            s->yc_state[best_y] = YSLOT_JPG2;
            s->last_jpg2_yc = best_y;
            s->last_jpg2_gen = best_gen;
            s->active |= START_J2;
            return (Command){START_J2, best_gen, best_y, s->jpg2_addr, OUT_MAX, 0u};
        }
    }
    /* Priority 5: MIPU with Latest-Frame-First selection in FAST mode. */
    u32 yc_lim = (s->mode == FAST) ? YC_COUNT : YC_TAIL_COUNT;
    u32 yc_used = 0u;
    for (u32 y = 0u; y < yc_lim; y++) {
        if (s->yc_state[y] != YSLOT_FREE || s->yc[y]) yc_used++;
    }
    if (s->mode != BARRIER && (s->mode != SUSTAIN || s->m - s->j < TAIL_SLOTS) &&
        s->template_ready && !(s->active & START_M) && s->m < s->visible &&
        yc_used < yc_lim && can_finish_yc(s)) {
        u32 y_free = YC_COUNT;
        for (u32 y = 0u; y < yc_lim; y++) {
            if (s->yc_state[y] == YSLOT_FREE && !s->yc[y]) { y_free = y; break; }
        }
        if (y_free >= yc_lim) { fail(s, E_LEASE); return idle; }

        u32 pick_slot = RAW_COUNT;
        u32 min_slot = RAW_COUNT, min_gen = UINT32_MAX;
        u32 max_slot = RAW_COUNT, max_gen = 0u;
        for (u32 k = 0u; k < RAW_COUNT; k++) {
            if (s->raw_state[k] != RSLOT_READY || !s->raw[k]) continue;
            u32 g = s->raw_gen[k];
            if (g < min_gen) { min_gen = g; min_slot = k; }
            if (max_slot == RAW_COUNT || g > max_gen) { max_gen = g; max_slot = k; }
        }
        if (min_slot >= RAW_COUNT) return idle;
        if (s->mode == FAST && s->m > 0u && s->prefer_latest && max_slot < RAW_COUNT) {
            pick_slot = max_slot;
            if (max_gen > min_gen) s->lff_picks++;
        } else {
            pick_slot = min_slot;
        }
        u32 gen = s->raw_gen[pick_slot];
        s->raw_state[pick_slot] = RSLOT_MIPU;
        s->yc_state[y_free] = YSLOT_MIPU;
        s->yc_gen[y_free] = (uint16_t)gen;
        s->yc[y_free] = gen + 1u;
        s->last_mipu_slot = pick_slot;
        s->last_mipu_yc = y_free;
        s->last_mipu_gen = gen;
        s->active |= START_M;
        s->maxyc = larger(s->maxyc, yc_used + 1u);
        return (Command){START_M, gen, pick_slot, y_free, 0u, s->m};
    }
    return idle;
}
#endif
