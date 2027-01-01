/* Z30 C1.20: V66 (V65 + active stock GFX_DRAW_IMAGE 0x10478661 RPC from view_sample to eliminate black screen). */
#include <stddef.h>
#include <stdint.h>

typedef uint32_t U;
typedef uint64_t U64;
typedef uint8_t  B;

void *memset(void *dst, int value, size_t n) {
    volatile unsigned char *p = dst;
    for (size_t i = 0; i < n; i++) p[i] = (unsigned char)value;
    return dst;
}

#define LOG_FRAMES     26u
#define RING_SLOTS     YC_COUNT    /* 4-slot Y/C ring (2 Pool 8 + 2 Pool 9) in FAST, shrinks to 2 at handoff. */

enum { OFF = 0, RECORDING = 1, FROZEN = 2, SAVED = 3 };
enum {
    ST_OFF = 0,
    ST_ARMED = 1,
    ST_CAPTURED = 2,
    ST_SAVED = 3,
    ST_WAIT = 4,
    ST_IO = 5,
    ST_BUSY = 6,
    ST_EMPTY = 7,
    ST_NOT_INIT = 8,
    ST_FAIL = 9,
    ST_A_WAIT = 10,
    ST_TIMING = 11,
    ST_DMA_A = 12,
    ST_DMA_B = 13,
    ST_BANK = 14,
    ST_DEADLINE = 15,
    ST_CAPTURING = 16,
    ST_WAIT_A = 17,
    ST_NO_SRC = 18,
    ST_POOL_ERR = 19,
    ST_EVF_BUSY = 20,
    ST_MIPU_ERR = 21,
    ST_JPEG_ERR = 22,
    ST_PIPELINING = 23,
    ST_FLUSHING = 24,
    ST_TASK_ERR = 25,
    ST_WAKE_ERR = 26,
    ST_META_ERR = 27,
    ST_RELEASE = 28,
    ST_STOP_ERR = 29,
    ST_OEM_ERR = 30,
    ST_WRITER_WAIT = 31,
    ST_DISPLAY_WAIT = 32
};

enum {
    TWOF_IDLE = 0,
    TWOF_ARMED = 1,
    TWOF_ALLOCATED = 2,
    TWOF_CAPTURED = 3,
    TWOF_A_SNAPSHOT = 4,
    TWOF_B_PREPARED = 5,
    TWOF_PAIR_PENDING = 6,
    TWOF_TWO_BOUNDARIES = 7,
    TWOF_FAIL_ALLOC = 10,
    TWOF_FAIL_TG1 = 11,
    TWOF_FAIL_DMA_A = 12,
    TWOF_FAIL_TG2 = 13,
    TWOF_FAIL_DMA_B = 14,
    TWOF_FAIL_BANK = 15,
    TWOF_FAIL_MODE = 16,
    TWOF_FAIL_LIFETIME = 17,
    TWOF_FAIL_DEADLINE = 18,
    TWOF_FAIL_TRIGGER = 19,
    TWOF_FAIL_TIMING = 20
};

enum { CAP = 768, CAP_TG = 1024, CAP_G0 = 1024, HEADER = 64, STRIDE = 72, IRQ_HEADER = 16, IRQ_STRIDE = 24, CHUNK = 1024 };
enum {
    SHUTTER = 15, AF = 16, ALLOC = 31, JPEG = 33, PROGRAM = 37, RETURN = 38, POST = 39,
    REFILL = 46, WAIT = 47, LAUNCH = 48, SOFTWARE_START = 85, SOFTWARE_STOP = 89,
    BACKEND = 92, PHOTO = 124, PRE_WAIT = 125, POST_WAIT = 126, PRE_WAIT2 = 127, POST_WAIT2 = 128, TEARDOWN = 129, WRITER = 8,
    TWOF_RESULT = 200, BUFFER_LEASE = 201, FRAME_STATE = 202, MODE_SNAPSHOT = 203,
    DMA_READBACK = 204, RAW_SNAPSHOT = 205, BUFFER_RETAINED = 206
};

#define FW              0x0120u
#define LOADER          0x6926a9dfu
#define BUILD           0x26123097u
#define PHOTO_REQUEST   0xc18e4ebcu
#define PHOTO_FLAGS     0xc2a0d15cu
#define G0_MODE_BYTE    0xc26636bcu
#define SW              0xc1f87a74u
#define RAW_POOL        0xc1d8c1a0u
#define BITS            0xc0000000u
#define FILE_MISSING    0x80000010u
#define RAW_EXTENT      31315200u
#define RAW_ALLOC_BYTES 31343616u
#define YC_W            5568u
#define YC_H            3712u
#define YC_PLANE        (YC_W * YC_H)
#include "stream/controller.h"
#include "preview/frame.h"
#define CAPTURE_FRAMES  RAW_COUNT
#define HZ              48000000u
#define SENSOR_TG_HZ    72000000u
#define LINE_CYCLES     490u
#define PERIOD_LINES    Q20
#define PERIOD_TICKS    (((U64)PERIOD_LINES * LINE_CYCLES * HZ + SENSOR_TG_HZ / 2u) / SENSOR_TG_HZ)
#define ACTIVE_TICKS    (((U64)3728u * LINE_CYCLES * HZ + SENSOR_TG_HZ - 1u) / SENSOR_TG_HZ)
#define EDGE_TOLERANCE  960u
#define DEFAULT_MAX_FRAMES BURST_LIMIT

#define OPEN                ((int32_t (*)(const char *, U, U))0x102c89c5u)
#define READ                ((U (*)(int32_t, void *, U, U *))0x102c8a3bu)
#define WRITE               ((U (*)(int32_t, const void *, U, U *))0x102c8a6bu)
#define CLOSE               ((U (*)(int32_t))0x102c89efu)
#define MKDIR               ((U (*)(const char *, U))0x102c8c27u)
#define CLEAN               ((void (*)(void *, U))0x10204b0du)
#define INVALIDATE          ((void (*)(void *, U))0x10204b49u)
#define CLEAN_INVALIDATE    ((void (*)(void *, U))0x10204b7du)
#define DCACHE_CHUNK_MAX    65536u
#define PHOTO_PHASE         ((U (*)(void))0x1020bb8bu)
#define MEMCPY              ((void *(*)(void *, const void *, U))0x10199bdcu)
#define REMAIN              ((unsigned (*)(unsigned, unsigned))0x100cc63du)
#define POOL_ON             ((int (*)(unsigned))0x10141c95u)
#define POOL_GET            ((U (*)(U, U, U))0x100cc513u)
#define RAW_ALLOC           ((U (*)(U, U))0x10141cdfu)
#define RAW_FREE            ((void (*)(U))0x10141d7bu)
#define YC_ALLOC_P8         ((U (*)(U, U))0x10142a79u)
#define YC_ALLOC_P9         ((U (*)(U, U))0x10142acbu)
#define POOL_FREE_YC16      ((U (*)(U))0x10142b51u)
#define M_ALLOC             ((U (*)(U, U))0x101418b7u)
#define M_COPY              ((void (*)(U, U))0x101419cbu)
#define M_FREE              ((U (*)(U))0x10141b39u)
#define GROUP0_PREPARE_LAUNCH ((U (*)(void *, U))0x100b4333u)
#define SLEEP               ((void (*)(U))0x1021994bu)
#define EV_CREATE           ((void (*)(void *, void *))0x10199d79u)
#define TASK_CREATE         ((int (*)(void *, U, void *))0x10219877u)
#define TASK_START          ((int (*)(void *))0x10199cd7u)
#define TASK_POST           ((int (*)(void *, U))0x10199cddu)
#define TASK_DISPATCH       ((void (*)(void *))0x10199c91u)
#define IDMAC1              ((U (*)(const void *, U))0x101f4b19u)
#define MIPU_ENQ            ((U (*)(U, void *))0x100aa1e1u)
#define MIPU_PREP           ((void (*)(void *, void *, void *))0x100aac4bu)
#define MIPU_SUBMIT_Q0      ((U (*)(void *, U))0x100c9e99u)
#define EVF_CFG             ((U (*)(U, void *, void *))0x100aa5cfu)
#define EVF_RESUME          ((U (*)(U, void *))0x100aa62du)
#define EVF_UPDATE          ((U (*)(U, void *))0x100aa665u)
#define EVF_STOP            ((void (*)(U))0x100aa70bu)
#define JPEG_PREP           ((void (*)(void *, U, U, void *, void *))0x100a5fb5u)
#define RTOS_MALLOC         ((U (*)(U, U))0x10211f4du)
#define RTOS_FREE           ((void (*)(U))0x10211f5fu)
#define AUX_ALLOC           ((U (*)(U, U))0x10142117u)
#define AUX_FREE            ((void (*)(U))0x10142149u)
#define IMG_RESET           ((void (*)(void *))0x101534a3u)
#define LENS_PREP1          ((void (*)(U, U))0x10072b69u)
#define LENS_PREP2          ((void (*)(U, U, U))0x10072ae7u)
#define LENS_PREP3          ((U (*)(void *, U))0x10078433u)
#define ISP_PREP_RUN        ((U (*)(void *))0x100a25f1u)
#define JPEG_BUILD          ((void (*)(U *, U *, U *))0x100978a5u)
#define JPEG_SYNC           ((U (*)(U *, U))0x10219469u)
#define JPEG_ENC_SYNC       ((U (*)(U *, U))0x10125cafu)

#define ADDR_P              ((B *)0xc2351734u)
#define ADDR_QPARAMS_DFT    ((const void *)0xc2359330u)
#define ADDR_EVF_Q0         ((volatile U *)0xc236bb9cu)
#define ADDR_EVF_CB         ((volatile U *)0xc236bbbcu)
#define ADDR_EVF_CFG        ((volatile U *)0xc236bbc8u)
#define ADDR_EVF_DFT_CFG    ((void *)0xc23469bcu)
#define ADDR_EVF_DFT_CB     ((void *)0x10098f61u)
#define ADDR_EVF_IQ_INIT    ((volatile B *)0xc1885e38u)
#define ADDR_EVF_IQ_PHASE   ((volatile B *)0xc1885e39u)
#define ADDR_EVF_IQ_F0A     ((volatile B *)0xc1885e3au)
#define ADDR_EVF_IQ_EB0_28  ((volatile U *)0xc1885ed8u)
#define ADDR_EVF_IQ_EB0_2C  ((volatile U *)0xc1885edcu)
#define ADDR_HW_BUSY0       ((volatile U *)0xc1801d00u)
#define ADDR_HW_BUSY1       ((volatile U *)0xc1801d04u)
#define ADDR_SW_Q0          ((volatile U *)0xc1809088u)
#define ADDR_MIPU0_BUSY     ((volatile U *)0xc1809090u)

#define LOAD(x)    __atomic_load_n(&(x), __ATOMIC_ACQUIRE)
#define STORE(x,v) __atomic_store_n(&(x), (v), __ATOMIC_RELEASE)

struct event { U seq, domain_kind, lo, hi, session, generation, v[12]; };
struct trace {
    U magic, version, header, stride, count, capacity, loader, firmware, build;
    U dropped, overflow, contention, overwrite, flags, clock_hz, crc;
    struct event events[CAP];
};
struct irq_event { U tag, seq, lo, hi, raw0, raw1; };
struct irq_header { U tg_count, tg_seq_total, g0_count, g0_seq_total; };
struct lease { U handle, owner, backing, descriptor, generation; };
struct capture_frame {
    U handle, backing, leaf[4];
    U64 edge, notification, launch_begin, launch_end, frame_end;
    U submitted, notified;
};

struct twof_ctrl {
    volatile U armed;       /* +0 */
    volatile U stage;       /* +4 */
    volatile U tg86_403_cnt;/* +8 */
    volatile U irq96_b30_cnt;/* +12 */
    volatile U64 tg86_last_tick;  /* +16 */
    volatile U64 irq96_last_tick; /* +24 */
    U image_a, meta, handle_a, backing_a;
    U handle_b, backing_b;
    U handle_a_copy, backing_a_copy;
    U leaf_b[4];
    U64 t_tg1, t_irq96_a, t_launch_b0, t_launch_b1, t_tg2, t_irq96_b;
    U crc_a, crc_b, diff_words, raw_exported;
    U64 alloc_tick;
    U a_candidate, b_submitted, b_program_ok, a_copy_ready;
    U saved_mode, saved_cont, pending_stage, reserved; /* reserved @ +180 */
    U64 t_a_kick, t_b_kick, deadline_b;                /* +184, +192, +200 */
    volatile U b_hold_stop, b_candidate;               /* +208, +212 */
    U stop_deferred;
    B request_b[0xf0];                                 /* +220 */
    U programmed_bank[2][4], programmed_mask;
    U a_tg_cycles[2], a_tg_period[2], a_tg_mask;
    U original_photo_status;
    U a_tg_ctrl[2], a_tg_ctrl_mask;
    U64 prelude_first, prelude_second;
    U64 poll_tick;                                     /* +552 */
    U raw_io_base;                                     /* +560 */
    U64 t_static_off;
    struct capture_frame frames[CAPTURE_FRAMES];       /* +576 */
    volatile U queued, notified;
    U active_index, failed_index, target_count, end_mask, allocation_ambiguous;
};

typedef struct __attribute__((packed, aligned(4))) {
    uint16_t mode_2d;
    uint16_t src_stride;
    uint16_t dst_stride;
    uint16_t width_bytes;
    uint16_t height;
    uint16_t pad_0a;
    U src_addr;
    U dst_addr;
    uint16_t src_x;
    uint16_t src_y;
    uint16_t dst_x;
    uint16_t dst_y;
    U cb_arg;
    U rsvd_20;
    U rsvd_24;
} IdmacDesc;

typedef struct __attribute__((aligned(64))) {
    B head[0x34], cmd[0xd4], payload[0x7e8], pad[16];
} PrivateBank;
_Static_assert(sizeof(PrivateBank) == 0x900u, "PrivateBank 0x900B");

typedef struct { U j[56], args[12], desc[7], out[4]; } JpgJob;
typedef struct { U h, rec, base, span; } P16Slot;

typedef struct {
    U mipu_t0, mipu_t1, mipu_ticks, mipu_ret;
    U jpg_t0, jpg_t1, jpg_ticks, jpg_rc;
    U sd_open_ticks, sd_write_ticks, sd_close_ticks, sd_rc;
    U jpg_bytes, attempts, ring_slot, ring_occ;
    U profile, first_scale, first_bytes, final_scale;
} C3BFrame; /* 80 B */

typedef struct {
    U sustain_magic;   /* 0x53555331 'SUS1' */
    U frames_admitted;
    U frames_visible;
    U frames_mipu;
    U frames_retired;
    U frames_jpg;
    U frames_sd;
    U ctl_mode;
    U ctl_stop;
    U ctl_error;
    U max_raw_depth;
    U max_yc_depth;
    U max_jpg_depth;
    U rate_switch_gen;
    U tg_target_lines;
    U fifo_wraps;
} SustainSummary; /* 64 B */

typedef struct {
    U magic;          /* 0x31423343 'C3B1' */
    U version;        /* 26 */
    U build;
    U status;
    U frames_target;
    U frames_done;
    U pool0_before;
    U pool0_after;
    U pool8_before;
    U pool9_before;
    U pool16_before;
    U jpg_units;
    U a_copy_ticks;
    U a_copy_rc;
    U evf_stop_ticks;
    U evf_recfg_ticks;
    U pipe_t0_lo, pipe_t0_hi;
    U pipe_t1_lo, pipe_t1_hi;
    U sd_t0_lo, sd_t0_hi;
    U sd_t1_lo, sd_t1_hi;
    U max_ring_occ;
    U hook_d_rebuilt;
    U hook_d_recfg_ret;
    U err_detail;
    U total_jpg_bytes;
    U batch_idx;
    U rsvd[1];
    C3BFrame f[LOG_FRAMES];
    U sd_begin[LOG_FRAMES], sd_end[LOG_FRAMES];
    U edge[LOG_FRAMES], frame_end[LOG_FRAMES];
    U template_ready, writer_ready, idle_ready, evf_return;
    U diag[48];
    U notify[LOG_FRAMES], launch[LOG_FRAMES], busy[LOG_FRAMES];
    U evf_timeline[8];
    U cross[LOG_FRAMES][8]; /* route, delay, IRQ delta, G0 left/right, TG bridge, stage, check code */
    U early[LOG_FRAMES]; /* At notification; no dynamic pointer dereference */
    U pre_gap[LOG_FRAMES]; /* unique paired TG86 to TG87, ticks + 1 */
    U end_probe[LOG_FRAMES]; /* diagnostic only, includes rejected frames */
    U queue[8], output[LOG_FRAMES];
    SustainSummary sus;
    struct BurstProof {
        U stop_request, stop_ack, g0_ok, resources_returned;
        U jpeg_at_stop, sd_at_stop, first_sd, last_sd;
        U edge[BURST_LIMIT], end[BURST_LIMIT], size[BURST_LIMIT], closed[BURST_LIMIT];
    } proof;
    U crc;            /* CRC-32 of bytes [0 .. sizeof(C3BLog)-4) */
} C3BLog;

/* These observations bypass the finite verbose trace. The original Group0Task
 * owns STOP. No timer, software intent or old IRQ is a substitute for its transaction. */
struct NativeTail {
    U64 off, policy, request;
    U count, generation, stop_lr, req_count, mask_before, mask_after, ack_raw;
    U m_enter, m_rc, writer_rc, first_error_site, first_error_tick;
    U first_error_bits, first_error_aux, errors;
    U dispatcher, aux, camera_phase;
};

struct PhaseWitness {
    U pending, late_count, confirmed, rejected, index, result;
    U pre_min_ok;
    U64 pre0, prior_end, due, actual, notice, pre_min;
};

struct state {
    U phase;          /* +0 */
    int32_t fd;       /* +4 */
    U lock;           /* +8 */
    U status;         /* +12 (c30_menu ABI) */
    U contended[2];
    U session;        /* +24 */
    U next_gen;
    U raw_uncertain;
    struct lease live[8];
    struct trace trace;
    U tg_seq, g0_seq, g0_overflow, irq_contended;
    struct irq_header irq_hdr;
    struct irq_event tg_ring[CAP_TG];
    struct irq_event g0_ring[CAP_G0];
    struct twof_ctrl twof;
    B dma[CHUNK + 63u];

    /* C30 exposure adjustment fields (offset passed dynamically via observer_exp_b8_off) */
    U exp_b8, exp_bc, exp_packet;

    /* Route B worker tasks & synchronization */
    U u_lock;
    U task_main[13], conf_main[7];
    U task_jpg[13], conf_jpg[7];
    U task_state;
    volatile U entered_main, entered_jpg;
    volatile U ticket, writer_seen, wake;
    volatile U *active_ptr;
    U worker_fn_main, worker_fn_jpg;

    /* Captured Frame A metadata & P template */
    volatile U p_tpl_ready;
    U m_clone;
    U m_clone_bytes;
    U meta_probe[CAPTURE_FRAMES][8];
    B i_fake[0x400u];
    U qparams_tpl[8];
    U jpg_flags_tpl[6];
    U evf_reinit_frames;
    U hook_d_count;
    U hook_d_rebuilt;
    U hook_d_recfg_done;
    U hook_d_recfg_ret;
    U hook_d_recfg_wait;
    volatile U evf_ticks[8];

    /* Two-slot Pool 8+9 ring & single-segment 68-unit Pool 16 FIFO + Controller */
    U yc_ring[RING_SLOTS];
    P16Slot parts[2];
    U quarantine;
    U tg_target_lines, tg_delta_lines;
    Control ctl;
    U ctl_lock;
    U raw_pool_h[RAW_COUNT], raw_pool_bk[RAW_COUNT];
    U frame_ended[RAW_COUNT];
    U64 frame_gen[RAW_COUNT];
    volatile U frame0_end_seen, stream_stop_g0, stream_capture_done, stream_done;
    U shutter_mode;
    volatile U test_shutter_held;
    U max_frames;
    U rate_switch_gen;
    U64 rate_switch_tick;
    volatile U has_cmd_m, has_cmd_j, has_cmd_sd, has_cmd_sw;
    Command cmd_m, cmd_j, cmd_sd, cmd_sw;
    U prev_jpg_bytes, prev_final_scale;
    B work_p[0x3c0u+64u];
    volatile U mipu_done_idx;
    volatile U jpg_done_idx;
    volatile U pipe_abort;
    volatile U jpg_worker_done;

    IdmacDesc idmac_desc;
    JpgJob jpg_job;
    U task_sd[13], conf_sd[7];
    volatile U sd_worker_done, entered_sd;
    U batch, unsafe_engine;
    U worker_owns_raw, source_gate, drain_after_off;
    U allow_bg, returned, off_done, oem_m_done, new_photo;
    U sd_fault, bad_window;
    Ticket sealed[BURST_LIMIT]; /* immutable publication witness, independent of FIFO cursor */
    C3BLog log;
    B io_buf[sizeof(C3BLog) + 64u];
    B mipu_scratch[0x4040u];
    B mipu_364[128u];
    volatile U evf_valid, evf_peak, early_evf;
    B priv_q0_raw[0x900u + 64u];
    volatile U evf_wait_enter, evf_wait_exit, evf_wait_rc;
    volatile U evf_resume_enter, evf_resume_exit, evf_resume_ret;
    volatile U evf_cfg_cnt, evf_cfg_tick;
    volatile U cb_cnt, cb_frame_cnt, cb_last_r0, cb_last_r1, cb_first_tick, cb_80x_cnt;
    volatile U de2a_cnt, de2a_last_tick, de2a_info, de2a_r6_64, de2a_r6_270;
    volatile U q0_hdr_snap[8];
    volatile U q0_snap_done, priv_submit_used;
#define TF_NO_RECOVER        0x01u
#define TF_KEEP_OBS          0x02u
#define TF_NO_EARLY_ISP      0x04u
#define TF_NO_COPY_A         0x08u
#define TF_NO_PROCESS        0x10u
#define TF_NO_CFG_IN_RECOVER 0x20u
#define TF_NO_AFTER_OFF_WAIT 0x40u
#define TF_NO_FINISH_NATIVE  0x80u
#define TF_NO_POST_TASK      0x100u
#define TF_NO_ADJUST_STILL   0x200u
#define TF_CALL_G0_STOP      0x400u
#define TF_NO_UI_CONT        0x800u
#define TF_NO_CAP_SUPP       0x1000u
#define TF_DEBUG_CKPT        0x2000u

    struct NativeTail native;
    struct PhaseWitness witness;
    volatile U test_flags;
    volatile U off_rc;
    volatile U tpl_state; /* 0=idle, 1=cloning, 2=done */
    struct View view;
    U task_view[13], conf_view[7];
    volatile U entered_view, view_busy, view_slot, view_gen;
    volatile U ipu_done, ipu_last_msg;
    volatile U batch_hint, pre_batch_ok, pre_batch_idx;
    volatile U ipu_csc_mode, border_mode;
    volatile U frame0_hw_end_seen;
    /* V91: Dual hardware JPEG_ENC (0x114) + 4x IPU skip + dedicated C20 mode hooks */
    JpgJob jpg2_job;
    U task_jpg2[13], conf_jpg2[7];
    volatile U jpg2_worker_done, entered_jpg2;
    volatile U has_cmd_j2, has_cmd_tail;
    Command cmd_j2, cmd_tail;
    U prev_jpg2_bytes, prev_jpg2_scale;
    volatile U ipu_skip_mode, ipu_skip_used, dual_jpg_mode;
    volatile U ui_cont_hits, cap_supp_hits;
    volatile U j2_last_rc;
};

static inline B *align64_ptr(B *p) { return (B *)(((uintptr_t)p + 63u) & ~(uintptr_t)63u); }

__attribute__((used)) const U observer_capture_frames = RAW_COUNT;
__attribute__((used)) const U observer_state_bytes = sizeof(struct state);
__attribute__((used)) const U observer_exp_b8_off = (U)offsetof(struct state, exp_b8);
__attribute__((used)) const U observer_tg_lines_off = (U)offsetof(struct state, tg_target_lines);
__attribute__((used)) const U observer_sustain_layout[14] = {
    (U)offsetof(struct twof_ctrl, programmed_bank),
    (U)offsetof(struct twof_ctrl, programmed_mask),
    (U)offsetof(struct twof_ctrl, a_tg_cycles),
    (U)offsetof(struct twof_ctrl, a_tg_period),
    (U)offsetof(struct twof_ctrl, a_tg_ctrl),
    (U)offsetof(struct state, task_main),
    (U)offsetof(struct state, task_jpg),
    (U)offsetof(struct state, shutter_mode),
    (U)offsetof(struct state, test_shutter_held),
    (U)offsetof(struct state, max_frames),
    (U)offsetof(struct state, rate_switch_gen),
    (U)offsetof(struct state, ctl),
    (U)offsetof(struct state, writer_seen),
    (U)offsetof(struct state, task_sd),
};

_Static_assert(sizeof(struct event) == STRIDE && offsetof(struct trace, events) == HEADER, "wire layout");
_Static_assert(sizeof(struct irq_event) == IRQ_STRIDE && sizeof(struct irq_header) == IRQ_HEADER, "irq wire layout");
_Static_assert(offsetof(struct state, status) == 12u && offsetof(struct state, trace) == 196u, "menu layout");
_Static_assert(offsetof(struct state, tg_seq) == 55556u && offsetof(struct state, g0_seq) == 55560u &&
               offsetof(struct state, irq_contended) == 55568u &&
               offsetof(struct state, tg_ring) == 55588u && offsetof(struct state, g0_ring) == 80164u, "irq ring offsets");
_Static_assert(offsetof(struct state, twof) == 104744u, "twof offset");
_Static_assert(offsetof(struct twof_ctrl, b_submitted) == 156u, "b_submitted offset");
_Static_assert(offsetof(struct twof_ctrl, reserved) == 180u, "reserved offset");
_Static_assert(offsetof(struct twof_ctrl, b_hold_stop) == 208u, "b_hold_stop offset");
_Static_assert(offsetof(struct twof_ctrl, b_candidate) == 212u, "b_candidate offset");
_Static_assert(offsetof(struct twof_ctrl, frames) == 576u, "frames offset");
_Static_assert(sizeof(C3BFrame) == 80u, "C3BFrame 80B");
_Static_assert((sizeof(SustainSummary) % 4u) == 0u, "SustainSummary 4B align");
_Static_assert((sizeof(C3BLog) % 4u) == 0u, "C3BLog 4B align");
_Static_assert(sizeof(struct state) <= 163840u, "State size check");

static U64 cntpct(void) {
    U lo, hi;
    __asm__ volatile("mrrc p15,0,%0,%1,c14" : "=&r"(lo), "=&r"(hi) :: "memory");
    return ((U64)hi << 32) | lo;
}
static U ticks32(void) {
    U lo, hi;
    __asm__ volatile("mrrc p15,0,%0,%1,c14" : "=&r"(lo), "=&r"(hi) :: "memory");
    return lo;
}
static U read_phase(struct state *s) { return __atomic_load_n(&s->phase, __ATOMIC_ACQUIRE); }
static void set_phase(struct state *s, U n) { __atomic_store_n(&s->phase, n, __ATOMIC_RELEASE); }

static int claim(U *p) {
    U value, failed;
    __asm__ volatile("ldrex %0,[%2];cmp %0,#0;bne 1f;strex %1,%3,[%2];b 2f;"
                     "1:clrex;movs %1,#1;2:"
                     : "=&r"(value), "=&r"(failed) : "r"(p), "r"(1u) : "cc", "memory");
    if (!failed) __asm__ volatile("dmb ish" ::: "memory");
    return !failed;
}
static void unlock(U *p) { __atomic_store_n(p, 0u, __ATOMIC_RELEASE); }

static void contended(struct state *s, unsigned cpu) {
    U old, failed, *p = &s->contended[cpu & 1u];
    __asm__ volatile("ldrex %0,[%2];adds %0,#1;strex %1,%0,[%2]"
                     : "=&r"(old), "=&r"(failed) : "r"(p) : "cc", "memory");
    if (failed || !old) __atomic_store_n(&s->raw_uncertain, 1u, __ATOMIC_RELAXED);
}

static int ram(U p, U n) { return p >= 0xc1800000u && p <= 0xc7a00000u - n; }
static U word(U p, unsigned off) {
    return !(p & 3u) && ram(p, off + 4u) ? *(const volatile U *)(uintptr_t)(p + off) : 0u;
}
static U octet(U p) { return ram(p, 1u) ? *(const volatile B *)(uintptr_t)p : 0u; }
static U half(U p, unsigned off) { return octet(p + off) | (octet(p + off + 1u) << 8); }

static U crc32_step(U x, const B *p, U n) {
    for (U i = 0; i < n; i++) {
        x ^= p[i];
        for (unsigned j = 0; j < 8u; j++) x = (x >> 1) ^ (0xedb88320u & -(x & 1u));
    }
    return x;
}

static void cache_op(B *p, U size, int invalidate) {
    for (U i = 0; i < size; i += DCACHE_CHUNK_MAX) {
        U step = (size - i > DCACHE_CHUNK_MAX) ? DCACHE_CHUNK_MAX : (size - i);
        (invalidate ? INVALIDATE : CLEAN)(p + i, step);
    }
    __asm__ volatile("dsb sy" ::: "memory");
}

static int software_idle(void) {
    return !(word(SW, 0) & BITS) && PHOTO_PHASE() == 0u && !(word(SW, 0) & BITS);
}

static int close_fd(struct state *s) {
    if (s->fd < 0) return 1;
    if (CLOSE(s->fd)) return 0;
    s->fd = -1;
    return 1;
}

static int exists_file(const char *path) {
    int32_t fd = OPEN(path, 0u, 0u);
    if (fd >= 0) { CLOSE(fd); return 1; }
    return (U)fd != FILE_MISSING;
}

static void lease_fields(U *v, U image, U h) {
    v[0] = image; v[1] = word(image, 0x3a4); v[2] = h; v[3] = word(h, 0); v[4] = word(h, 0x34);
    v[5] = word(h, 4); v[6] = half(h, 0x26); v[7] = half(h, 0x28); v[8] = half(h, 0x2a);
}

static U generation(struct state *s, unsigned kind, const U *v) {
    if (!v[2] || !v[4]) return 0u;
    unsigned free_i = 8u, match = 8u;
    for (unsigned i = 0; i < 8u; i++) {
        const struct lease *l = &s->live[i];
        if (!l->generation) { if (free_i == 8u) free_i = i; continue; }
        if (l->handle == v[2] && l->owner == v[3] && l->backing == v[4] && l->descriptor == v[5]) match = i;
        if (kind == ALLOC && (l->handle == v[2] || l->backing == v[4])) {
            __atomic_store_n(&s->raw_uncertain, 1u, __ATOMIC_RELAXED);
            return 0u;
        }
    }
    if (kind == ALLOC) {
        if (free_i == 8u) { __atomic_store_n(&s->raw_uncertain, 1u, __ATOMIC_RELAXED); return 0u; }
        s->live[free_i] = (struct lease){v[2], v[3], v[4], v[5], ++s->next_gen};
        return s->next_gen;
    }
    if (match == 8u) return 0u;
    U id = s->live[match].generation;
    if (kind == RETURN) s->live[match].generation = 0u;
    return id;
}

static void push_custom_event(struct state *s, U kind, U64 t, const U vals[12]) {
    if (read_phase(s) != RECORDING) return;
    U cpu;
    __asm__ volatile("mrc p15,0,%0,c0,c0,5" : "=r"(cpu));
    if (!claim(&s->lock)) { contended(s, cpu); return; }
    if (read_phase(s) == RECORDING) {
        const U n = s->trace.count;
        if (n == CAP) {
            if (s->trace.overflow != UINT32_MAX) ++s->trace.overflow;
        } else {
            struct event *e = &s->trace.events[n];
            e->seq = n;
            e->domain_kind = kind | ((cpu & 255u) << 16) | (1u << 24);
            e->lo = (U)t;
            e->hi = (U)(t >> 32);
            e->session = s->session;
            e->generation = 0u;
            for (unsigned i = 0; i < 12u; i++) e->v[i] = vals[i];
            s->trace.count = n + 1u;
        }
    }
    unlock(&s->lock);
}

static void spin_lock(U *lock) {
    while (!claim(lock)) SLEEP(1u);
}

static U shutter_held(const struct state *s) {
    if (s->shutter_mode == 1u) return LOAD(s->test_shutter_held) ? 1u : 0u;
    if (s->shutter_mode == 2u) return 1u;
    return ((word(SW, 0) & BITS) == BITS) ? 1u : 0u;
}

/* C30 Exposure fix (from v11.2 c30_exposure.inc) */
static void adjust_still(struct state *s, U result) {
    if (!s->twof.armed || s->twof.stage != TWOF_ALLOCATED || s->twof.b_submitted) return;
    const U q = PHOTO_REQUEST;
    U a = word(q, 0xa0), b = half(q, 0xb8), fine = word(q, 0xbc), cycles = half(q, 0xa8);
    U delta = a - 2u * b;
    U reason = 0u, new_b = b;
    if (result || octet(q) != 5u || octet(q + 0x3cu) || octet(q + 0x98u) || word(q, 0x74)) reason = 1u;
    else if (cycles != LINE_CYCLES || word(q, 0xac) != 5640u || b != 1980u || (a & 1u) ||
             fine < 4096u || fine > 8192u || !word(q, 0x10)) reason = 2u;
    else if (delta < 4u || delta > PERIOD_LINES - 4u) reason = 3u;
    else if (s->exp_b8) reason = 4u;
    s->log.diag[17]=reason; s->log.diag[18]=a;
    s->log.diag[19]=b; s->log.diag[20]=fine;
    if (!reason) {
        new_b = (PERIOD_LINES - delta) / 2u;
        *(volatile uint16_t *)(uintptr_t)(q + 0xb8u) = (uint16_t)new_b;
        *(volatile U *)(uintptr_t)(q + 0xa0u) = PERIOD_LINES;
        s->exp_bc = fine;
        s->tg_delta_lines = delta;
        STORE(s->tg_target_lines, PERIOD_LINES);
        __atomic_store_n(&s->exp_b8, new_b, __ATOMIC_RELEASE);
    } else if (s->exp_b8) {
        __atomic_store_n(&s->exp_b8, 0u, __ATOMIC_RELEASE);
        s->exp_packet = 0u;
        s->twof.reserved = 6u;
    }
    U v[12] = {reason, a, b, fine, word(q, 0xa0), new_b, cycles, word(q, 0xac),
               word(q, 0x10), word(q, 0x14), word(q, 0x74), 0u};
    push_custom_event(s, 228u, cntpct(), v);
}

static void witness_shutter(struct state *s, const U *r) {
    U p = r[0], lens = r[1], expected = __atomic_load_n(&s->exp_b8, __ATOMIC_ACQUIRE);
    if (!expected || !s->twof.armed || s->twof.stage != TWOF_ALLOCATED ||
        r[13] != 0x1013a361u || !ram(p, 10u) || !ram(lens, 6u) ||
        half(lens, 0) != 5u || half(lens, 2) != 5u || half(lens, 4) ||
        octet(p) != 0x81u || octet(p + 1u) || octet(p + 2u) != 3u ||
        octet(p + 5u) != 0x81u || octet(p + 6u) || octet(p + 7u) != 7u) return;
    U sent = half(p, 8u);
    if (s->twof.b_submitted) return;
    U ok = (sent == expected && !s->exp_packet) ? 1u : 0u;
    __atomic_store_n(&s->exp_packet, ok ? sent : 0xffffffffu, __ATOMIC_RELEASE);
    U v[12] = {expected, sent, half(p, 3u), word(PHOTO_REQUEST, 0xa0),
               half(PHOTO_REQUEST, 0xb8), word(PHOTO_REQUEST, 0xbc), ok, 0u, 0u, 0u, 0u, r[13]};
    push_custom_event(s, 229u, cntpct(), v);
}

static int exposure_bound(struct state *s) {
    U b = __atomic_load_n(&s->exp_b8, __ATOMIC_ACQUIRE);
    U lines = LOAD(s->tg_target_lines);
    if (!lines) lines = PERIOD_LINES;
    return b >= 2u && b <= lines / 2u - 2u && __atomic_load_n(&s->exp_packet, __ATOMIC_ACQUIRE) == b &&
           word(PHOTO_REQUEST, 0xa0) == lines && half(PHOTO_REQUEST, 0xb8) == b &&
           word(PHOTO_REQUEST, 0xbc) == s->exp_bc && !octet(PHOTO_REQUEST + 0x3cu);
}

/* No planned TG writes after B submission, even when the trace fills. */
static void check_live_tg(struct state *s) {
    if (s->twof.b_submitted && s->twof.b_hold_stop) {
        s->twof.reserved = 3u;
        s->twof.b_hold_stop = 0u;
    }
}

__attribute__((used, noinline)) void observer_record(struct state *s, U k, const U *r) {
    if (!s || read_phase(s) != RECORDING) return;
    if (LOAD(s->twof.armed) && s->twof.a_candidate) {
        if (k == 211u && r[0] == 0x20063000u && (r[1] & 0x103u) == 0x103u)
            STORE(s->native.off, cntpct());
        if (k == SOFTWARE_STOP && r[1] == 0x400u) {
            U64 t = cntpct();
            s->native.stop_lr = r[13];
            s->native.mask_after = word(0xc26636a4u,0);
            __atomic_fetch_add(&s->native.req_count,1u,__ATOMIC_RELAXED);
            STORE(s->native.request,t);
        }
    }
    /* Once OEM has the camera again, do not let subsequent stock events
     * mutate the completed capture. DCF evidence must survive a full trace. */
    if (LOAD(s->returned)) {
        if (k==WRITER && r[6]==s->twof.image_a && ram(r[6],0x3a8u) &&
            word(r[6],0x3a4u)==s->twof.meta && ram(r[4],0x80u) &&
            word(r[4],0x7cu)==1u && word(r[4],0xcu)==r[6] &&
            ram(r[5],0x34u) && (word(r[5],0x30u)&15u)<=3u) {
            STORE(s->native.writer_rc,r[0]);
            STORE(s->log.writer_ready,ticks32());
            STORE(s->writer_seen,1u);
        }
        if (k==ALLOC) STORE(s->new_photo,1u);
        return;
    }
    if (LOAD(s->off_done) && k==WRITER && r[6]==s->twof.image_a && ram(r[6],0x3a8u) &&
        word(r[6],0x3a4u)==s->twof.meta && ram(r[4],0x80u) &&
        word(r[4],0x7cu)==1u && word(r[4],0xcu)==r[6] &&
        ram(r[5],0x34u) && (word(r[5],0x30u)&15u)<=3u) {
        STORE(s->native.writer_rc,r[0]);
        STORE(s->log.writer_ready,ticks32());
        STORE(s->writer_seen,1u);
    }
    if (k == 228u) { if (!(LOAD(s->test_flags) & TF_NO_ADJUST_STILL)) adjust_still(s, r[0]); return; }
    if (k == 229u) { witness_shutter(s, r); return; }
    U a = 0u, b = 0u, slot = 0u;
    switch (k) {
    case SHUTTER:
        if (r[0] != SW) return;
        a = word(SW, 4) & BITS; b = word(SW, 0) & BITS;
        if (a == b) return;
        break;
    case AF: if (s->trace.count >= 32u || r[5] != 0xc25a0f0cu || !(word(SW, 0) & BITS)) return; break;
    case ALLOC: case POST: if (!ram(r[4], 0x3a8u)) return; break;
    case RETURN: if (r[4] != RAW_POOL || !ram(r[8], 0x38u)) return; break;
    case BACKEND: if (r[13] != 0x1015760du || !ram(r[0], 0x3a8u)) return; break;
    case JPEG: if (r[13] != 0x100a619du && r[13] != 0x100a6309u) return; break;
    case WRITER:
        slot = word(r[4], 0x7cu);
        if (slot < 1u || slot > 4u || !ram(r[5], 0x34u) || word(r[4], 0xc) != r[6]) return;
        break;
    case PROGRAM: if ((r[0] != 0x20069850u && r[0] != 0x20069860u) || !ram(r[3], 16u)) return; break;
    case LAUNCH: if (!ram(r[5], 0x10u)) return; break;
    case SOFTWARE_START: if (r[1] != 0x400u || r[13] != 0x100cb79fu) return; break;
    case SOFTWARE_STOP: if (r[1] != 0x400u) return; break;
    case REFILL: if (!(r[0] & 0x2000u)) return; break;
    case WAIT: if (!(r[4] & 0x02000000u)) return; break;
    case PHOTO: if (r[13] != 0x100f0409u) return; break;
    case TEARDOWN:
        if (r[13] != 0x100f00bfu && r[13] != 0x100f01c3u && r[13] != 0x100f02a9u) return;
        break;
    case PRE_WAIT: case PRE_WAIT2:
        if (r[0] != PHOTO_FLAGS || r[1] != (k == PRE_WAIT ? 0x200u : 2u) || r[4] != PHOTO_REQUEST) return;
        break;
    case POST_WAIT: case POST_WAIT2: if (r[4] != PHOTO_REQUEST) return; break;
    case 210: case 211:
        if ((s->twof.stage != TWOF_ALLOCATED && s->twof.stage != TWOF_TWO_BOUNDARIES) || r[0] != 0x20063000u) return;
        if (s->twof.b_submitted && s->twof.b_hold_stop && (r[1] & 3u)) {
            s->twof.reserved = 3u; s->twof.b_hold_stop = 0u;
        }
        break;
    case 215:
        if ((s->twof.stage != TWOF_ALLOCATED && s->twof.stage != TWOF_TWO_BOUNDARIES) ||
            (r[5] != 0x20063000u && r[5] != 0x20063040u)) return;
        check_live_tg(s);
        break;
    case 216:
        if ((s->twof.stage != TWOF_ALLOCATED && s->twof.stage != TWOF_TWO_BOUNDARIES) ||
            (r[8] + r[9] != 0x2006301cu && r[8] + r[9] != 0x2006305cu)) return;
        check_live_tg(s);
        break;
    case 222:
        if ((s->twof.stage != TWOF_ALLOCATED && s->twof.stage != TWOF_TWO_BOUNDARIES) || !ram(r[6], 32u)) return;
        break;
    case 227:
        if (s->twof.stage != TWOF_ALLOCATED && s->twof.stage != TWOF_TWO_BOUNDARIES) return;
        s->twof.reserved = 5u; s->twof.b_hold_stop = 0u;
        break;
    default: return;
    }

    U cpu;
    __asm__ volatile("mrc p15,0,%0,c0,c0,5" : "=r"(cpu));
    if (!claim(&s->lock)) { contended(s, cpu); return; }
    if (read_phase(s) != RECORDING) goto done;
    const U n = s->trace.count;
    if (n == CAP) { if (s->trace.overflow != UINT32_MAX) ++s->trace.overflow; goto done; }
    struct event *e = &s->trace.events[n];
    e->seq = n;
    e->domain_kind = k | ((cpu & 255u) << 16) | (1u << 24);
    __asm__ volatile("mrrc p15,0,%0,%1,c14" : "=&r"(a), "=&r"(b));
    e->lo = a; e->hi = b; e->generation = 0u;
    U *v = e->v;
    for (unsigned i = 0; i < 12u; i++) v[i] = 0u;
    v[11] = r[13];

    switch (k) {
    case SHUTTER:
        v[0] = word(SW, 4) & BITS; v[1] = word(SW, 0) & BITS;
        if (v[0] == v[1]) goto done;
        if (!(v[0] & 0x40000000u) && (v[1] & 0x40000000u)) ++s->session;
        break;
    case ALLOC: lease_fields(v, r[4], r[0]); break;
    case RETURN: lease_fields(v, 0u, r[8]); break;
    case POST: lease_fields(v, r[4], word(r[4], 0x1ec)); break;
    case BACKEND: lease_fields(v, r[0], word(r[0], 0x1ec)); break;
    case LAUNCH: lease_fields(v, 0u, word(r[5], 0xc)); v[9] = r[5]; break;
    case PROGRAM:
        v[0] = r[0]; v[1] = (r[0] - 0x20069850u) / 16u; v[2] = r[2]; v[3] = r[3];
        for (unsigned i = 0; i < 4u; i++) v[4u + i] = word(r[3], 4u * i);
        break;
    case SOFTWARE_START: case SOFTWARE_STOP:
        v[0] = (k == SOFTWARE_START) ? 0x20068008u : 0x2006800cu; v[1] = r[1]; v[2] = r[0]; break;
    case 210: case 211: {
        U off = (k == 210u) ? 0x2d0u : 0x2e0u;
        v[0] = 0x20063000u + off; v[1] = r[1]; v[2] = r[3]; v[9] = 1u;
        v[3] = r[2]; v[4] = r[1]; v[5] = octet(G0_MODE_BYTE);
        if (k == 211u && s->twof.b_submitted && (r[1] & 3u) == 3u && !s->twof.t_static_off)
            s->twof.t_static_off = ((U64)b << 32) | a;
        if (k == 210u) { v[6] = r[4]; v[7] = r[5]; v[8] = r[17]; }
        if (k == 210u && (r[1] & 3u) == 3u && r[17] == 0x10117085u && s->twof.stage == TWOF_ALLOCATED) {
            if (!s->twof.b_submitted) s->twof.t_a_kick = ((U64)r[5] << 32) | r[4];
        }
        break;
    }
    case 215: {
        U p = r[4];
        if (!ram(p, 0x2cu)) goto done;
        v[0] = r[5]; v[1] = (half(p, 0) << 16) | half(p, 0xa);
        v[2] = word(p, 0x14); v[3] = half(p, 0x18);
        v[4] = half(p, 0x1a) | (half(p, 0x1c) << 16);
        v[5] = word(p, 0x20); v[6] = word(p, 0x24); v[7] = word(p, 0x28);
        if (!s->twof.b_submitted && (r[5] == 0x20063000u || r[5] == 0x20063040u)) {
            unsigned bank = (r[5] - 0x20063000u) / 64u;
            s->twof.a_tg_cycles[bank] = half(p, 0) + 1u;
            s->twof.a_tg_period[bank] = v[2] + 1u;
            s->twof.a_tg_mask |= 1u << bank;
        }
        v[8] = s->twof.stage; v[9] = octet(G0_MODE_BYTE); v[10] = 1u;
        break;
    }
    case 216: {
        U ctrl = r[8] + r[9];
        if (ctrl != 0x2006301cu && ctrl != 0x2006305cu) goto done;
        v[0] = ctrl; v[1] = r[0]; v[2] = ctrl + 4u;
        if (!s->twof.b_submitted) {
            unsigned bank = (ctrl - 0x2006301cu) / 64u;
            s->twof.a_tg_ctrl[bank] = r[0]; s->twof.a_tg_ctrl_mask |= 1u << bank;
        }
        v[5] = octet(G0_MODE_BYTE); v[6] = s->twof.b_submitted; v[7] = s->twof.stage; v[8] = r[4]; v[9] = 2u;
        break;
    }
    case REFILL: v[0] = r[0]; v[1] = word(0xc266380cu, 8); break;
    case 222:
        v[0] = r[0]; v[1] = r[7]; v[2] = r[6];
        for (unsigned i = 0; i < 8u; i++) v[3u + i] = word(r[6], 4u * i);
        break;
    case 227:
        v[0] = r[0]; v[1] = r[1];
        for (unsigned i = 0; i < 8u; i++) v[2u + i] = word(r[1], 4u * i);
        v[10] = ram(r[1], 32u); v[11] = 0xcu;
        break;
    case WAIT: v[0] = r[4]; v[1] = r[0]; v[2] = r[5]; break;
    case AF:
        v[0] = r[4]; v[1] = word(r[4], 8); v[2] = word(r[4], 0x144);
        v[3] = octet(0xc237c7f9u); v[4] = octet(0xc25a1e6cu); v[5] = octet(0xc25a1e70u);
        break;
    case JPEG: {
        U t = word(r[0], 0);
        v[0] = r[4]; v[1] = word(r[4], 0x3a4);
        v[2] = half(t, 0x0a); v[3] = half(t, 0x0c); v[4] = r[0];
        v[5] = word(t, 20); v[6] = word(t, 24); v[7] = word(word(r[0], 4), 8);
        v[8] = word(r[0], 8); v[9] = octet(r[0] + 12u); v[10] = octet(r[0] + 30u);
        break;
    }
    case WRITER:
        v[0] = r[6]; v[1] = word(r[6], 0x3a4); v[2] = word(r[5], 0x30); v[3] = r[0]; v[4] = r[5];
        break;
    case PHOTO:
        for (unsigned i = 0; i < 6u; i++) v[i] = r[i];
        v[6] = word(SW, 0) & BITS; v[7] = r[7];
        break;
    case TEARDOWN:
        v[0] = r[0]; v[7] = r[7];
        break;
    case PRE_WAIT: case PRE_WAIT2: case POST_WAIT: case POST_WAIT2: {
        const int before = (k == PRE_WAIT || k == PRE_WAIT2);
        const U stock_out = (U)(uintptr_t)(r + 16);
        v[0] = r[0]; v[1] = (k == PRE_WAIT || k == POST_WAIT) ? 0x200u : 2u;
        v[2] = stock_out; v[3] = before ? r[3] : 0u;
        v[4] = r[4]; v[5] = r[5]; v[6] = word(SW, 0) & BITS;
        v[7] = octet(PHOTO_REQUEST + 0x99u);
        v[8] = (!before && r[0] == 1u && ram(stock_out, 4)) ? 1u : 0u;
        if (v[8]) v[9] = word(stock_out, 0);
        break;
    }
    }
    if (k == ALLOC || k == RETURN || k == POST || k == BACKEND || k == LAUNCH)
        e->generation = generation(s, k, v);
    e->session = s->session;
    s->trace.count = n + 1u;
    if (k == WRITER && v[0] == s->twof.image_a && v[1] == s->twof.meta) {
        s->log.rsvd[0] = (s->log.rsvd[0] & 0x0000ffffu) | ((slot & 0xffu) << 24) | ((v[2] & 0xffu) << 16);
        if (slot == 1u && (v[2] & 15u) <= 3u) STORE(s->writer_seen, 1u);
    }
done:
    unlock(&s->lock);
}

static int raw_layout(U h) {
    U p = word(h, 0x34);
    return h && word(h, 4) && octet(h + 0x24u) == 2u && half(h, 0x28) == 5600u && half(h, 0x2a) == 3728u &&
           half(h, 0x26) == 8400u && !(p & 63u) && p >= 0x80000000u &&
           p <= 0xc0000000u - RAW_ALLOC_BYTES;
}

static int overlap(U a, U b) {
    return a < b + RAW_ALLOC_BYTES && b < a + RAW_ALLOC_BYTES;
}

static U failure_status(U stage) {
    switch (stage) {
    case TWOF_FAIL_DMA_A: return ST_DMA_A;
    case TWOF_FAIL_DMA_B: return ST_DMA_B;
    case TWOF_FAIL_BANK:  return ST_BANK;
    case TWOF_FAIL_DEADLINE: return ST_DEADLINE;
    case TWOF_FAIL_TIMING:   return ST_TIMING;
    case TWOF_FAIL_LIFETIME: return ST_STOP_ERR;
    default: return ST_FAIL;
    }
}

static void frame_state(struct state *s, U stage, U reason) {
    U v[12] = {s->twof.stage, stage, reason, s->twof.a_candidate,
               s->twof.b_submitted, s->twof.a_copy_ready, RAW_EXTENT};
    s->twof.stage = stage;
    if (stage >= TWOF_FAIL_ALLOC) {
        if (!s->log.diag[1]) {
            struct twof_ctrl *f=&s->twof;
            U *d=s->log.diag;
            d[1]=stage; d[2]=reason; d[3]=f->failed_index;
            d[4]=ticks32(); d[5]=f->irq96_b30_cnt; d[6]=(U)f->irq96_last_tick;
            d[7]=s->tg_seq; d[8]=s->g0_seq; d[9]=s->irq_contended;
            d[10]=word(PHOTO_REQUEST,0xa0); d[11]=half(PHOTO_REQUEST,0xb8);
            d[12]=word(PHOTO_REQUEST,0xbc); d[13]=octet(PHOTO_REQUEST+0x3cu);
            d[14]=s->exp_b8; d[15]=s->exp_bc; d[16]=s->exp_packet;
        }
        if (s->status < ST_NO_SRC || s->status == ST_PIPELINING || s->status == ST_FLUSHING) {
            s->status = failure_status(stage);
        }
        if (!s->log.err_detail) s->log.err_detail = ((stage & 0xffffu) << 16) | (reason & 0xffffu);
    } else if (stage == TWOF_ALLOCATED) s->status = ST_CAPTURING;
    push_custom_event(s, FRAME_STATE, cntpct(), v);
}

static void burst_lease_event(struct state *s, unsigned i, unsigned action_kind, U h, U backing) {
    U flags = (i < CAPTURE_FRAMES) ? (s->twof.frames[i].submitted | (s->twof.frames[i].notified << 1)) : 0u;
    U v[12] = {i, action_kind, h, backing, RAW_EXTENT, RAW_ALLOC_BYTES, 5600u, 3728u, 8400u, flags, CAPTURE_FRAMES, s->twof.stage};
    push_custom_event(s, 223u, cntpct(), v);
}

enum { SRC_OPEN, SRC_BUSY, SRC_CLOSED, SRC_FALLBACK };
static void burst_release_unsubmitted(struct state *s) {
    /* A posted worker is the sole owner of ring teardown, even on failure. */
    if (LOAD(s->worker_owns_raw)) return;
    struct twof_ctrl *f = &s->twof;
    if (f->allocation_ambiguous) return;
    for (unsigned i = 1u; i < RAW_COUNT; i++) {
        struct capture_frame *p = &f->frames[i];
        U h = s->raw_pool_h[i] ? s->raw_pool_h[i] : p->handle;
        U backing = s->raw_pool_bk[i] ? s->raw_pool_bk[i] : p->backing;
        if (h && !p->submitted) {
            RAW_FREE(h);
            burst_lease_event(s, i, 2u, h, backing);
            s->raw_pool_h[i] = 0u; s->raw_pool_bk[i] = 0u;
            p->handle = 0u; p->backing = 0u;
            if (i == 1u) { f->handle_b = 0u; f->backing_b = 0u; }
        }
    }
    if (f->handle_a_copy && (!f->a_copy_ready || f->stage >= TWOF_FAIL_ALLOC)) {
        U h = f->handle_a_copy, backing = f->backing_a_copy;
        RAW_FREE(h);
        burst_lease_event(s, RAW_COUNT, 2u, h, backing);
        s->raw_pool_h[0] = 0u; s->raw_pool_bk[0] = 0u;
        f->handle_a_copy = 0u; f->backing_a_copy = 0u; f->a_copy_ready = 0u;
    }
}

static void release_raw_ring(struct state *s) {
    struct twof_ctrl *f = &s->twof;
    if (f->allocation_ambiguous) return;
    for (unsigned i = 0u; i < RAW_COUNT; i++) {
        U h = s->raw_pool_h[i];
        if (h) {
            U backing = s->raw_pool_bk[i];
            RAW_FREE(h);
            burst_lease_event(s, i, 2u, h, backing);
            s->raw_pool_h[i] = 0u;
            s->raw_pool_bk[i] = 0u;
            if (i == 0u) { f->handle_a_copy = 0u; f->backing_a_copy = 0u; f->a_copy_ready = 0u; }
            else { f->frames[i].handle = 0u; f->frames[i].backing = 0u; }
        }
    }
    f->handle_b = 0u; f->backing_b = 0u;
}

static void burst_frame_event(struct state *s, unsigned slot, unsigned step) {
    const struct capture_frame *p = &s->twof.frames[slot];
    U v[12] = {slot, step, p->handle, p->backing, (U)p->edge, (U)(p->edge >> 32),
               (U)p->notification, (U)(p->notification >> 32),
               (U)p->frame_end, (U)(p->frame_end >> 32), p->submitted, p->notified};
    push_custom_event(s, 224u, cntpct(), v);
}

static int burst_allocate(struct state *s, U owner, U meta) {
    struct twof_ctrl *f = &s->twof;
    U r0_before = REMAIN(0u, 0u);
    s->log.pool0_before = r0_before;
    /* Frame A already holds 6 units; allocate 24 ring slots + 1 A_copy = 25 * 6 = 150 units */
    if (r0_before < 150u || r0_before > 163u) {
        U v[12] = {RAW_COUNT, 150u, r0_before};
        push_custom_event(s, 230u, cntpct(), v);
        return 0;
    }
    f->target_count = s->max_frames && s->max_frames < BURST_LIMIT ? s->max_frames : BURST_LIMIT;
    f->queued = 1u;
    f->active_index = 0u;
    f->frames[0].handle = f->handle_a;
    f->frames[0].backing = f->backing_a;
    f->frames[0].submitted = 1u;
    burst_lease_event(s, 0u, 1u, f->handle_a, f->backing_a);

    for (unsigned i = 1u; i <= RAW_COUNT; i++) {
        U h = RAW_ALLOC(owner ? owner : 1u, meta);
        U backing = word(h, 0x34);
        if (i < RAW_COUNT) {
            f->frames[i].handle = h;
            f->frames[i].backing = backing;
            s->raw_pool_h[i] = h;
            s->raw_pool_bk[i] = backing;
        } else {
            f->handle_a_copy = h;
            f->backing_a_copy = backing;
            s->raw_pool_h[0] = h;
            s->raw_pool_bk[0] = backing;
        }
        burst_lease_event(s, i, 1u, h, backing);
        f->failed_index = i;
        if (!h) return 0;
        if (!raw_layout(h)) { f->allocation_ambiguous = 1u; return 0; }
        if (overlap(backing, f->backing_a)) { f->allocation_ambiguous = 1u; return 0; }
        for (unsigned j = 1u; j < i && j < RAW_COUNT; j++) {
            if (h == s->raw_pool_h[j] || overlap(backing, s->raw_pool_bk[j])) {
                f->allocation_ambiguous = 1u;
                return 0;
            }
        }
        if (i < RAW_COUNT) {
            f->frames[i].leaf[2] = 1u;
            f->frames[i].leaf[3] = h;
            if (i == 1u) { f->handle_b = h; f->backing_b = backing; }
        }
    }

    U r0_after = REMAIN(0u, 0u);
    s->log.pool0_after = r0_after;
    if (r0_after > 163u) return 0;
    f->failed_index = 0u;
    U v[12] = {RAW_COUNT, (U)PERIOD_TICKS, PERIOD_LINES, LINE_CYCLES, RAW_COUNT * RAW_EXTENT,
               RAW_COUNT + 1u, (RAW_COUNT + 1u) * RAW_ALLOC_BYTES, (RAW_COUNT - 1u) * (U)PERIOD_TICKS,
               r0_before, r0_after, 5600u, 3728u};
    push_custom_event(s, 226u, cntpct(), v);
    return 1;
}

__attribute__((used, noinline)) void twof_dma_program_trace(struct state *s, U base, U source) {
    if (!s || read_phase(s) != RECORDING || s->twof.stage != TWOF_ALLOCATED ||
        (base != 0x20069850u && base != 0x20069860u)) return;
    unsigned bank = (base - 0x20069850u) / 16u;
    if (source && ram(source, 16u)) {
        for (unsigned i = 0u; i < 4u; i++) s->twof.programmed_bank[bank][i] = word(source, i * 4u);
        s->twof.programmed_mask |= 1u << bank;
    }
    const U *p = s->twof.programmed_bank[bank];
    U h = (p[0] == s->twof.backing_b) ? s->twof.handle_b : s->twof.handle_a;
    for (unsigned i = 0u; i < RAW_COUNT; i++) {
        if (p[0] == s->raw_pool_bk[i]) h = s->raw_pool_h[i];
    }
    U v[12] = {base, bank, p[0], p[1], p[2], p[3],
               octet(G0_MODE_BYTE), s->twof.backing_a, s->twof.backing_b,
               s->twof.b_submitted, half(h, 0x26), 0x80000000u | octet(h + 0x24u)};
    push_custom_event(s, DMA_READBACK, cntpct(), v);
}

__attribute__((used, noinline)) void twof_on_alloc_a(struct state *s, U image, U ha) {
    if (!s || read_phase(s) != RECORDING || s->twof.stage != TWOF_ARMED) return;
    U ticket = 1u;
    if (!__atomic_compare_exchange_n(&s->ticket, &ticket, 2u, 0, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) return;
    if (!LOAD(s->entered_main) || !LOAD(s->entered_jpg) || !LOAD(s->entered_jpg2) || !LOAD(s->entered_sd)) {
        s->status = ST_TASK_ERR;
        set_phase(s, OFF);
        __atomic_store_n(s->active_ptr, 0u, __ATOMIC_RELEASE);
        return;
    }
    if (!s->session) s->session = 1u;
    s->status = ST_CAPTURING;
    U meta = word(image, 0x3a4), owner = word(image, 0);
    if (!meta || !raw_layout(ha)) goto fail;
    s->twof.image_a = image;
    s->twof.meta = meta;
    s->twof.handle_a = ha;
    s->twof.backing_a = word(ha, 0x34);
    s->twof.alloc_tick = cntpct();
    s->twof.saved_mode = octet(G0_MODE_BYTE);
    s->twof.saved_cont = octet(PHOTO_REQUEST + 0x99u);
    if (!burst_allocate(s, owner, meta)) {
        burst_release_unsubmitted(s);
        goto fail;
    }
    {
        U v[12] = {ha, s->twof.backing_a, s->twof.handle_b, s->twof.backing_b, s->twof.handle_a_copy, s->twof.backing_a_copy,
                   RAW_EXTENT, RAW_ALLOC_BYTES, 5600u, 3728u, 8400u, CAPTURE_FRAMES};
        push_custom_event(s, BUFFER_LEASE, cntpct(), v);
    }
    frame_state(s, TWOF_ALLOCATED, 0u);
    __atomic_store_n(&s->twof.armed, 1u, __ATOMIC_RELEASE);
    return;
fail:
    frame_state(s, TWOF_FAIL_ALLOC, 1u);
    __atomic_store_n(&s->twof.armed, 0u, __ATOMIC_RELEASE);
    s->status = ST_FAIL;
}

static int frame_edge(struct state *s, U64 lower, U64 upper, U64 *edge, U *gap) {
    U n = __atomic_load_n(&s->tg_seq, __ATOMIC_ACQUIRE);
    if (s->irq_contended) return 0;
    U lo = (n > CAP_TG) ? (n - CAP_TG) : 0u;
    for (U i = lo; i < n; i++) {
        const struct irq_event *e = &s->tg_ring[i & (CAP_TG - 1u)];
        U64 t = ((U64)e->hi << 32) | e->lo;
        if ((e->tag & 65535u) != 87u || !(e->raw0 & 0x80u) || t <= lower || t > upper) continue;
        U match = 0u, delta = 0u;
        for (U j = lo; j < n; j++) {
            const struct irq_event *r = &s->tg_ring[j & (CAP_TG - 1u)];
            U64 u = ((U64)r->hi << 32) | r->lo;
            if ((r->tag & 65535u) == 86u && r->raw0 == 0x403u && u <= t && t - u < HZ / 1000u) {
                ++match; delta = (U)(t - u) + 1u;
            }
        }
        if (match) {
            if (gap) *gap = match == 1u ? delta : 0u;
            *edge = t;
            return 1;
        }
    }
    return 0;
}

static int a_witness(struct state *s, U64 irq) {
    if (irq > cntpct() || !s->twof.t_a_kick || !frame_edge(s, s->twof.t_a_kick, irq, &s->twof.t_tg1, &s->log.pre_gap[0])) return 0;
    if (irq <= s->twof.t_tg1) return 0;
    U gap0 = s->log.pre_gap[0];
    if (gap0 && gap0 - 1u >= 60u * 48u && gap0 - 1u <= 130u * 48u && !LOAD(s->irq_contended)) {
        s->witness.pre_min = s->twof.t_tg1 - (gap0 - 1u);
        s->witness.pre_min_ok = 1u;
    }
    return 1;
}

static void boundary_event(struct state *s, U which, U64 edge, U64 irq) {
    U prev_slot = which ? s->ctl.gen_slot[which - 1u] : 0u;
    U64 prev_edge = which ? s->twof.frames[prev_slot].edge : edge;
    U64 delta = which ? (edge - prev_edge) : 0u;
    U cur_lines = LOAD(s->tg_target_lines);
    if (!cur_lines) cur_lines = PERIOD_LINES;
    U64 cur_period = which ? (phase(which) - phase(which - 1u)) : PERIOD_TICKS;
    U v[12] = {which, (U)edge, (U)(edge >> 32), (U)irq, (U)(irq >> 32),
               (U)delta, (U)(delta >> 32), (U)cur_period, cur_lines, LINE_CYCLES,
               s->twof.b_submitted, s->twof.stage};
    push_custom_event(s, 219u, cntpct(), v);
}

__attribute__((used, noinline)) U twof_defer_normal_stop(struct state *s) {
    if (!s || read_phase(s)!=RECORDING || !LOAD(s->twof.armed) || !s->twof.a_candidate) return 0u;
    struct twof_ctrl *f=&s->twof;
    U n=LOAD(f->irq96_b30_cnt);
    if (LOAD(f->b_hold_stop) && f->b_submitted && f->b_program_ok &&
        !f->reserved && !LOAD(s->stream_stop_g0) && f->stage<TWOF_FAIL_ALLOC &&
        cntpct()<f->deadline_b && n==f->stop_deferred+1u && LOAD(f->queued)==n+1u) {
        f->stop_deferred++;
        return 1u;
    }
    /* The OEM call still executes when a witness is missing. */
    s->native.generation=n;
    s->native.mask_before=word(0xc26636a4u,0);
    __atomic_fetch_add(&s->native.count,1u,__ATOMIC_RELAXED);
    STORE(s->native.policy,cntpct());
    return 0u;
}

static int frame_error(struct state *s, U64 since) {
    if (s->twof.reserved) return 1;
    U n = __atomic_load_n(&s->g0_seq, __ATOMIC_ACQUIRE);
    if (s->irq_contended) return 1;
    U lo = (n > CAP_G0) ? (n - CAP_G0) : 0u;
    for (U i = lo; i < n; i++) {
        const struct irq_event *e = &s->g0_ring[i & (CAP_G0 - 1u)];
        U64 t = ((U64)e->hi << 32) | e->lo;
        if (t < since) continue;
        if ((e->tag & 65535u) == 94u && (e->raw0 & 8u)) return 1;
    }
    return 0;
}

static int b_error(struct state *s) { return s->twof.reserved || frame_error(s, s->twof.t_launch_b0); }

static int wait_a_dma(struct state *s, U64 *irq_out) {
    struct twof_ctrl *f = &s->twof;
    const U64 begin = cntpct(), due = f->t_a_kick + PERIOD_TICKS;
    U reason = 2u;
    s->status = ST_A_WAIT;
    for (;;) {
        if (frame_error(s, f->alloc_tick)) { reason = 26u; break; }
        U n = __atomic_load_n(&f->irq96_b30_cnt, __ATOMIC_ACQUIRE);
        U64 t = __atomic_load_n(&f->irq96_last_tick, __ATOMIC_ACQUIRE);
        if (n) {
            if (a_witness(s, t)) { *irq_out = t; reason = 0u; }
            break;
        }
        if (!f->t_a_kick || cntpct() >= due) { reason = 25u; break; }
        f->poll_tick = cntpct();
        SLEEP(1u);
    }
    U64 end = cntpct(), elapsed = end - begin;
    U v[12] = {reason, f->irq96_b30_cnt, (U)*irq_out, (U)(*irq_out >> 32),
               (U)due, (U)(due >> 32), (U)elapsed, (U)(elapsed >> 32),
               f->a_candidate, f->b_submitted, f->stage, 0u};
    push_custom_event(s, 218u, end, v);
    if (reason) { frame_state(s, TWOF_FAIL_DMA_A, reason); return 0; }
    return 1;
}

/* Inspect the final IRQ records in their hardware order. Earlier ACKs
 * invalidate the proof even if a later interrupt also carries bit 3. */
static U64 native_ack(struct state *s, U64 irq, U64 min_end, U64 request, U64 limit) {
    U n=LOAD(s->g0_seq);
    if (s->irq_contended || !request) return 0u;
    for (U i=n>CAP_G0 ? n-CAP_G0 : 0u;i<n;++i) {
        const struct irq_event *e=&s->g0_ring[i&(CAP_G0-1u)];
        U64 t=((U64)e->hi<<32)|e->lo;
        if (e->seq!=i || (e->tag&65535u)!=94u || !(e->raw0&8u) || t<=irq) continue;
        s->native.ack_raw=e->raw0;
        if (t<min_end || t<=request || t>=limit || (e->raw0&6u)) return 0u;
        return t;
    }
    return 0u;
}

static int burst_failure(struct state *s, unsigned i, U stage, U reason) {
    U slot = (i < BURST_LIMIT && s->ctl.gen_slot[i] < RAW_COUNT) ? s->ctl.gen_slot[i] : (i % RAW_COUNT);
    s->twof.failed_index = i;
    burst_frame_event(s, slot, 4u);
    frame_state(s, stage, reason);
    spin_lock(&s->ctl_lock);
    fail(&s->ctl, E_LATE);
    unlock(&s->ctl_lock);
    STORE(s->stream_stop_g0, 1u);
    return 0;
}

static U64 burst_find_end(struct state *s, unsigned slot, U64 upper) {
    U n = __atomic_load_n(&s->g0_seq, __ATOMIC_ACQUIRE);
    if (s->irq_contended) return 0u;
    U lo = (n > CAP_G0) ? (n - CAP_G0) : 0u;
    U64 lower = s->twof.frames[slot].edge + ACTIVE_TICKS;
    for (U j = lo; j < n; j++) {
        const struct irq_event *e = &s->g0_ring[j & (CAP_G0 - 1u)];
        U64 t = ((U64)e->hi << 32) | e->lo;
        if (e->seq==j && (e->tag & 65535u) == 94u && (e->raw0 & 6u) == 6u && t >= lower && t <= upper) return t;
    }
    return 0u;
}

/* Passive sample of A and its original metadata only. No task pointer is
 * followed from the global descriptor. A match is not an ISP fence. */
static void sample_early(struct state *s, unsigned i) {
    if (i >= LOG_FRAMES) return;
    U p = (U)(uintptr_t)ADDR_P;
    U flags = (word(p,8)==s->twof.handle_a ? 1u : 0u)
            | (word(p,0x380)==s->twof.image_a ? 2u : 0u)
            | (word(p,0x35c)==s->twof.meta+0x45cu ? 4u : 0u)
            | (ram(word(p,0x360),0x3a0cu) ? 8u : 0u)
            | (ram(word(p,0x364),8u) ? 16u : 0u)
            | (LOAD(s->p_tpl_ready) ? 32u : 0u)
            | (LOAD(s->writer_seen) ? 64u : 0u)
            | ((word(SW,0)&BITS)==BITS ? 128u : 0u);
    U image=s->twof.image_a,meta=s->twof.meta;
    if(word(image,0x1ec)==s->twof.handle_a)flags|=1u<<8;
    if(word(image,0x30cu))flags|=1u<<9;
    if(word(image,0x3a4u)==meta && ram(meta,0x31a0u)){
        flags|=1u<<10;
        U nz=0;
        if (i < RAW_COUNT) {
            for(U j=0;j<8;j++){
                U value=word(meta,0x45cu+j*4);
                s->meta_probe[i][j]=value;nz|=value;
            }
        }
        if(nz)flags|=1u<<11;
    }
    s->log.early[i]=0x80000000u|flags;
}
static int burst_queue(struct state *s, unsigned i) {
    struct twof_ctrl *f = &s->twof;
    U prev_slot = s->ctl.gen_slot[i - 1u];
    spin_lock(&s->ctl_lock);
    int allow0 = LOAD(s->frame0_end_seen) && LOAD(s->twof.a_copy_ready);
    U slot = alloc_free_raw_slot(&s->ctl, (prev_slot + 1u) % RAW_COUNT, allow0);
    unlock(&s->ctl_lock);
    if (slot >= RAW_COUNT) return burst_failure(s, i, TWOF_FAIL_LIFETIME, 48u);
    s->ctl.gen_slot[i] = (uint8_t)slot;
    struct capture_frame *p = &f->frames[slot];
    U64 due = f->t_tg1 + phase(i);
    U prev_bk = (i == 1u) ? f->backing_a : s->raw_pool_bk[prev_slot];
    p->handle = s->raw_pool_h[slot];
    p->backing = s->raw_pool_bk[slot];
    p->leaf[0] = 0u; p->leaf[1] = 0u;
    p->leaf[2] = 1u; p->leaf[3] = p->handle;
    p->submitted = 0u; p->notified = 0u;
    p->edge = 0u; p->notification = 0u; p->frame_end = 0u;
    s->frame_ended[slot] = 0u;

    if (octet(G0_MODE_BYTE) != f->saved_mode || !(f->saved_mode & 1u) ||
        octet(PHOTO_REQUEST + 0x99u) != f->saved_cont)
        return burst_failure(s, i, TWOF_FAIL_MODE, 42u);
    if (f->irq96_b30_cnt != i || cntpct() >= due - EDGE_TOLERANCE)
        return burst_failure(s, i, TWOF_FAIL_DEADLINE, 43u);
    const U *bank = f->programmed_bank[0];
    if (!(f->programmed_mask & 1u) || bank[0] != prev_bk || bank[1] || bank[2] || bank[3])
        return burst_failure(s, i, TWOF_FAIL_BANK, 44u);
    f->active_index = i; f->b_program_ok = 0u; f->b_hold_stop = 1u; f->b_submitted = 1u;
    p->submitted = 1u;
    p->launch_begin = cntpct();
    if (i == 1u) f->t_launch_b0 = p->launch_begin;
    U rc = GROUP0_PREPARE_LAUNCH(p->leaf, 0u);
    p->launch_end = cntpct();
    if (i == 1u) f->t_launch_b1 = p->launch_end;
    __asm__ volatile("dsb sy" ::: "memory");
    U v[12] = {i, p->handle, p->backing, (U)p->launch_begin, (U)(p->launch_begin >> 32),
               (U)p->launch_end, (U)(p->launch_end >> 32), bank[0], bank[1], bank[2], bank[3], rc};
    push_custom_event(s, 225u, cntpct(), v);
    if (rc != 1u || bank[0] != p->backing || bank[1] || bank[2] || bank[3] || !raw_layout(p->handle))
        return burst_failure(s, i, TWOF_FAIL_BANK, 45u);
    if (p->launch_end >= due - EDGE_TOLERANCE)
        return burst_failure(s, i, TWOF_FAIL_DEADLINE, 38u);
    if (i < LOG_FRAMES) s->log.launch[i] = (U)p->launch_end;
    f->b_program_ok = 1u;
    __atomic_store_n(&f->queued, i + 1u, __ATOMIC_RELEASE);
    return 1;
}

static void ctl_sync_ready(struct state *s) {
    for (U k = 0u; k < RAW_COUNT && !s->ctl.error; k++) {
        if (s->ctl.raw_state[k] != RSLOT_CAP) continue;
        if (!s->frame_ended[k]) continue;
        U g = s->ctl.raw_gen[k];
        if (s->frame_gen[k] != g) { fail(&s->ctl, E_REUSE); break; }
        if (g == 0u && !LOAD(s->twof.a_copy_ready)) continue;
        complete_slot(&s->ctl, READY, g, k, 0u, 1u, g);
    }
}

#include "phase_witness.h"

static int burst_wait_frame(struct state *s, unsigned i) {
    struct twof_ctrl *f = &s->twof;
    U slot = s->ctl.gen_slot[i], prev_slot = s->ctl.gen_slot[i - 1u];
    struct capture_frame *p = &f->frames[slot];
    U64 due = f->t_tg1 + phase(i);
    U64 span = phase(i + 1u) - phase(i);
    while (cntpct() < due + span) {
        /* An abort blocks the next launch, not the witness for this DMA. */
        if (octet(G0_MODE_BYTE) != f->saved_mode || octet(PHOTO_REQUEST + 0x99u) != f->saved_cont)
            return burst_failure(s, i, TWOF_FAIL_MODE, 34u);
        if (b_error(s)) return burst_failure(s, i, TWOF_FAIL_DMA_B, 23u);
        const U *bank = f->programmed_bank[0];
        if (bank[0] != p->backing || bank[1] || bank[2] || bank[3])
            return burst_failure(s, i, TWOF_FAIL_BANK, 41u);
        U n = __atomic_load_n(&f->irq96_b30_cnt, __ATOMIC_ACQUIRE);
        U64 t = __atomic_load_n(&f->irq96_last_tick, __ATOMIC_ACQUIRE), edge = 0u;
        U gap_val = 0u;
        if (n > i + 1u) return burst_failure(s, i, TWOF_FAIL_TIMING, 46u);
        if (n == i + 1u && t > cntpct()) return burst_failure(s, i, TWOF_FAIL_TIMING, 37u);
        if (n == i + 1u && t > p->launch_end && frame_edge(s, p->launch_end, t, &edge, &gap_val)) {
            s->log.proof.edge[i] = (U)edge;
            U64 error = (edge > due) ? (edge - due) : (due - edge);
            struct capture_frame *previous = &f->frames[prev_slot];
            previous->frame_end = burst_find_end(s, prev_slot, edge);
            if (!previous->frame_end) return burst_failure(s, i - 1u, (i == 1u) ? TWOF_FAIL_DMA_A : TWOF_FAIL_DMA_B, 47u);
            if (i < LOG_FRAMES) {
                s->log.pre_gap[i] = gap_val;
                s->log.edge[i] = (U)edge;
                s->log.notify[i] = (U)t;
            }
            s->log.proof.end[i-1u] = (U)previous->frame_end;
            if ((i-1u)<LOG_FRAMES) s->log.frame_end[i-1u]=(U)previous->frame_end;
            p->notification=t;p->edge=edge;
            if (!confirm_end(s,i-1u,previous->frame_end))
                return burst_failure(s,i-1u,TWOF_FAIL_TIMING,67u);
            U64 age=edge-f->t_tg1;
            if (error>EDGE_TOLERANCE &&
                !provisional_edge(s,i,due,edge,t,gap_val,p->launch_end,previous->frame_end,&age)) {
                s->log.diag[21] = (U)due; s->log.diag[22] = (U)edge;
                p->notification = t; p->edge = edge;
                return burst_failure(s, i, TWOF_FAIL_TIMING, 32u);
            } else if (error<=EDGE_TOLERANCE) {
                witness_note_pre(s, i, edge, gap_val);
            }
            if (i <= RAW_COUNT) f->end_mask |= 1u << (i - 1u);
            burst_frame_event(s, prev_slot, 3u);
            p->edge = edge; p->notification = t; p->notified = 1u;
            s->frame_gen[slot] = i;

            f->notified = i + 1u; f->t_tg2 = edge; f->t_irq96_b = t;

            spin_lock(&s->ctl_lock);
            if (LOAD(s->pipe_abort) || s->ctl.error) {
                unlock(&s->ctl_lock);
                return 0; /* current bank witnessed, never publish to failed pipeline */
            }
            s->frame_ended[prev_slot]=1u;
            if (i==1u) STORE(s->frame0_end_seen,1u);
            int adm_ok=admit_slot(&s->ctl,age,1u,1u,slot);
            if (adm_ok && !shutter_held(s) && !s->ctl.stop) s->ctl.stop = 1u;
            ctl_sync_ready(s);
            U ctl_err = s->ctl.error;
            unlock(&s->ctl_lock);
            if (!adm_ok || ctl_err) {
                s->log.diag[21] = (U)due; s->log.diag[22] = (U)edge;
                return burst_failure(s, i, TWOF_FAIL_TIMING, ctl_err ? (50u + ctl_err) : 52u);
            }

            sample_early(s, i);
            boundary_event(s, i, edge, t);
            burst_frame_event(s, slot, 2u);
            return 1;
        }
        f->poll_tick = cntpct();
        SLEEP(1u);
    }
    return burst_failure(s, i, TWOF_FAIL_DMA_B, 24u);
}

static void burst_stream(struct state *s) {
    struct twof_ctrl *f = &s->twof;
    for (U gen = 1u; gen < f->target_count; gen++) {
        {
            if (!shutter_held(s) || LOAD(s->ctl.stop) || LOAD(s->pipe_abort)) goto stop_burst;
            spin_lock(&s->ctl_lock);
            U in_flight = s->ctl.a - s->ctl.r;
            /* Hardware-grounded backpressure: let Pool 0 (23 RAW slots) absorb
             * spillover even when Pool 16 pauses MIPU via can_finish_yc(), so
             * Pool 16 (249 MB) + Pool 0 (23 RAW) sustain a full 5.0s (100F) burst! */
            int allow0 = LOAD(s->frame0_end_seen) && LOAD(s->twof.a_copy_ready);
            if (alloc_free_raw_slot(&s->ctl, 1u, allow0) >= RAW_COUNT) {
                s->ctl.stop = E_PRESSURE;
                unlock(&s->ctl_lock); goto stop_burst;
            }
            U err = s->ctl.error;
            unlock(&s->ctl_lock);
            if (err) goto stop_burst;
            if (in_flight >= RAW_LIMIT) {
                spin_lock(&s->ctl_lock);
                if (!s->ctl.stop) s->ctl.stop = E_PRESSURE;
                unlock(&s->ctl_lock);
                goto stop_burst;
            }
        }
        f->deadline_b = f->t_tg1 + phase(gen + 1u);
        if (!burst_queue(s, gen) || !burst_wait_frame(s, gen)) break;
    }
stop_burst:
    /* No 100cb7a4 call here. A normal stop is generated by the original
     * 100b0c00 -> 100b03d2 path after the last readout. Return right now
     * to 101172b6 so the original code clears event 4 and requests TG OFF. */
    STORE(s->stream_stop_g0,1u);
    STORE(f->b_hold_stop,0u);
    STORE(s->log.cross[0][0],ticks32());
    if ((LOAD(s->test_flags) & TF_CALL_G0_STOP) && f->b_submitted)
        ((void (*)(U))0x100cb7a5u)(0u);
    STORE(s->drain_after_off,1u);
}

/* Runs from the original task after TG OFF. Group0Task and IRQ handlers
 * remain runnable. In particular, never hold ctl_lock while polling. */
static void finish_native(struct state *s,U rc) {
    struct twof_ctrl *f=&s->twof;
    U n=f->notified;
    U64 edge=n>1u ? f->t_tg2 : f->t_tg1;
    U64 irq=n>1u ? f->t_irq96_b : f->t_irq96_a;
    U rejected=0u;
    if (f->stage==TWOF_FAIL_TIMING && s->log.diag[2]==32u &&
        f->failed_index==f->active_index && f->queued==f->active_index+1u) {
        U fslot = (f->active_index < BURST_LIMIT && s->ctl.gen_slot[f->active_index] < RAW_COUNT) ? s->ctl.gen_slot[f->active_index] : (f->active_index % RAW_COUNT);
        struct capture_frame *p=&f->frames[fslot];
        if (p->submitted && p->edge>edge && p->edge>p->launch_end &&
            p->notification>=p->edge && p->notification<=cntpct()) {
            edge=p->edge; irq=p->notification; rejected=1u;
        }
    }
    U observed=f->active_index;
    if (f->stage>=TWOF_FAIL_ALLOC && observed< f->queued && f->irq96_b30_cnt==observed+1u) {
        U oslot = (observed < BURST_LIMIT && s->ctl.gen_slot[observed] < RAW_COUNT) ? s->ctl.gen_slot[observed] : (observed % RAW_COUNT);
        struct capture_frame *bad=&f->frames[oslot];
        if (bad->edge>edge && bad->notification>=bad->edge && bad->notification<=cntpct()) {
            edge=bad->edge; irq=bad->notification; rejected=1u;
        }
    }
    U64 limit=edge+PERIOD_TICKS-EDGE_TOLERANCE, ack=0u;
    U slot=n ? s->ctl.gen_slot[n-1u] : 0u;
    U64 end=0u, req=0u;
    spin_lock(&s->ctl_lock);
    s->log.proof.jpeg_at_stop=s->ctl.j;
    s->log.proof.sd_at_stop=s->ctl.w;
    if (!s->ctl.stop) s->ctl.stop=1u;
    unlock(&s->ctl_lock);
    do {
        req=LOAD(s->native.request);
        ack=native_ack(s,irq,edge+ACTIVE_TICKS,req,limit);
        if (ack || s->native.ack_raw || LOAD(s->irq_contended) || cntpct()>=limit) break;
        SLEEP(1u);
    } while (1);
    if (n && !rejected && req) end=burst_find_end(s,slot,req);
    U *terminal=s->log.cross[23];
    terminal[0]=observed;terminal[1]=(U)edge;terminal[2]=(U)irq;
    {
        U oslot = (observed < BURST_LIMIT && s->ctl.gen_slot[observed] < RAW_COUNT) ? s->ctl.gen_slot[observed] : (observed % RAW_COUNT);
        terminal[3]=(U)(rejected && req ? burst_find_end(s,oslot,req) : end);
    }
    terminal[4]=f->queued;terminal[5]=f->irq96_b30_cnt;terminal[6]=rejected;
    terminal[7]=s->log.cross[0][1];
    s->log.proof.stop_request=(U)req;
    s->log.proof.stop_ack=(U)ack;
    U64 off=LOAD(s->native.off), policy=LOAD(s->native.policy);
    U why=rc || !off || off<=irq ? 60u :
          !policy || s->native.count!=1u || s->native.generation!=n || f->stop_deferred+1u!=n ? 61u :
          !req || s->native.req_count!=1u || s->native.stop_lr!=0x100b3ea7u ? 62u :
          !ack ? 63u :
          !end || !(off<end && end<=policy && policy<=req && req<ack) ? 64u :
          f->queued!=n || LOAD(f->irq96_b30_cnt)!=n || f->reserved || s->irq_contended || !n ? 65u : 0u;
    if (f->stage<TWOF_FAIL_ALLOC && !why) {
        U64 extra=0u;
        if (frame_edge(s,edge,ack,&extra,NULL)) why=66u;
    }
    if (f->stage<TWOF_FAIL_ALLOC && !why && !confirm_end(s,n-1u,end)) {
        frame_state(s,TWOF_FAIL_TIMING,67u);why=67u;
    }
    if (f->stage<TWOF_FAIL_ALLOC && !why) {
        s->log.proof.end[n-1u]=(U)end;
        f->frames[slot].frame_end=end;
        if (n<=LOG_FRAMES) s->log.frame_end[n-1u]=(U)end;
        f->b_candidate=f->b_submitted;
        f->pending_stage=TWOF_TWO_BOUNDARIES;
        frame_state(s,TWOF_TWO_BOUNDARIES,36u);
        spin_lock(&s->ctl_lock);
        s->frame_ended[slot]=1u;
        if (n==1u) STORE(s->frame0_end_seen,1u);
        s->log.proof.g0_ok=1u;
        ctl_sync_ready(s);
        unlock(&s->ctl_lock);
    } else {
        if (f->stage<TWOF_FAIL_ALLOC) frame_state(s,TWOF_FAIL_LIFETIME,why);
        spin_lock(&s->ctl_lock);
        fail(&s->ctl,E_G0);
        unlock(&s->ctl_lock);
    }
    STORE(f->armed,0u);
    STORE(s->stream_capture_done,1u);
}
    
/* Only post a worker. Never call the filesystem from capture or IRQ context. */
static void report_timing(struct state *s) {
    if (s->twof.stage != TWOF_FAIL_TIMING) return;
    U idle = 0u;
    if (__atomic_compare_exchange_n(&s->wake, &idle, 4u, 0, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) {
        if (TASK_POST(s->task_main, 1u)) STORE(s->wake, 0u);
    }
}

__attribute__((used, noinline)) void twof_run_burst(struct state *s, U original_photo_status) {
    if (!s || read_phase(s) != RECORDING || !s->twof.armed || s->twof.stage != TWOF_ALLOCATED) return;
    s->twof.original_photo_status = original_photo_status;
    if (original_photo_status) { frame_state(s, TWOF_FAIL_TRIGGER, 29u); goto out; }
    U64 irq = 0u;
    if (!wait_a_dma(s, &irq)) goto out;
    s->twof.t_irq96_a = irq;
    s->twof.a_candidate = 1u;
    s->twof.pending_stage = TWOF_A_SNAPSHOT;
    s->twof.saved_mode = octet(G0_MODE_BYTE);
    s->twof.saved_cont = octet(PHOTO_REQUEST + 0x99u);
    U64 due = s->twof.t_tg1 + PERIOD_TICKS;
    sample_early(s, 0u);
    boundary_event(s, 0u, s->twof.t_tg1, irq);
    if (s->twof.a_tg_mask != 3u || s->twof.a_tg_ctrl_mask != 3u ||
        s->twof.a_tg_cycles[0] != LINE_CYCLES || s->twof.a_tg_cycles[1] != LINE_CYCLES ||
        s->twof.a_tg_period[0] != PERIOD_LINES || s->twof.a_tg_period[1] != PERIOD_LINES ||
        s->twof.a_tg_ctrl[0] != 0x11022u || s->twof.a_tg_ctrl[1] != 0x11122u) {
        frame_state(s, TWOF_FAIL_TIMING, 30u); goto out;
    }
    if (!exposure_bound(s)) { frame_state(s, TWOF_FAIL_TIMING, 51u); goto out; }
    if (!s->twof.t_a_kick || cntpct() >= due ||
        octet(PHOTO_REQUEST) != 5u || half(PHOTO_REQUEST, 0xa8) != 490u ||
        (word(PHOTO_REQUEST, 0xa0) != 4896u && word(PHOTO_REQUEST, 0xa0) != PERIOD_LINES) ||
        !word(0xc18e4fecu, 0x14)) {
        frame_state(s, TWOF_FAIL_DEADLINE, 10u); goto out;
    }

    s->twof.frames[0].edge = s->twof.t_tg1;
    s->twof.frames[0].notification = irq;
    s->twof.frames[0].notified = 1u;
    s->twof.notified = 1u;
    s->frame_gen[0] = 0u;
    s->frame_ended[0] = 0u;
    s->log.proof.edge[0] = (U)s->twof.t_tg1;
    s->log.edge[0] = (U)s->twof.t_tg1;
    s->log.notify[0] = (U)irq;
    burst_frame_event(s, 0u, 2u);

    spin_lock(&s->ctl_lock);
    int adm0 = admit_slot(&s->ctl, 0ull, 1u, 1u, 0u);
    unlock(&s->ctl_lock);
    if (!adm0) {
        frame_state(s, TWOF_FAIL_TIMING, 52u);
        goto out;
    }

    /* Processing overlaps capture. Only the original firmware owns display control. */
    if (LOAD(s->test_flags) & TF_NO_POST_TASK) {
        burst_stream(s);
        return;
    }
    STORE(s->worker_owns_raw, 1u);
    STORE(s->wake, 1u);
    if (TASK_POST(s->task_main, 1u)) {
        s->status = ST_WAKE_ERR;
        STORE(s->worker_owns_raw, 0u);
        STORE(s->wake, 0u);
        frame_state(s, TWOF_FAIL_LIFETIME, 50u);
        goto out;
    }

    burst_stream(s);
    return; /* after_tg_off owns the source/consumer rendezvous */
out:
    if (s->twof.stage >= TWOF_FAIL_ALLOC) burst_release_unsubmitted(s);
    s->twof.b_hold_stop = 0u;
    STORE(s->stream_stop_g0, 1u);
    STORE(s->stream_capture_done, 1u);
    __atomic_store_n(&s->twof.armed, 0u, __ATOMIC_RELEASE);
    if (!LOAD(s->worker_owns_raw)) report_timing(s);
}

/* Stock 0x101172fc, task context only. NEVER sleep/poll here: blocking the
 * OEM task right after TG OFF leaves Group0 stuck at [0xd40,0xd40,1,1] and
 * c18a6300 stuck at 0x1020201 (Err). finish_native() runs on c30_worker. */
__attribute__((used,noinline)) void after_tg_off(struct state *s,U rc) {
    if (!s || !__atomic_exchange_n(&s->drain_after_off,0u,__ATOMIC_ACQ_REL)) return;
    /* Read-only snapshot of OEM status words consumed by 100efa74.
     * Preserve status and all original error dispatch. */
    s->log.cross[6][0]=word(0xc18a6380u,0);
    s->log.cross[6][1]=word(0xc18a637cu,0);
    s->log.cross[6][2]=s->twof.original_photo_status;
    STORE(s->log.cross[0][2],rc);
    STORE(s->log.cross[0][1],ticks32());
    STORE(s->off_rc,rc);
    STORE(s->off_done,rc ? 2u : 1u);
    if (LOAD(s->test_flags) & TF_NO_POST_TASK) {
        STORE(s->twof.armed, 0u);
        STORE(s->stream_capture_done, 1u);
        burst_release_unsubmitted(s);
        release_raw_ring(s);
        if (read_phase(s) == RECORDING) {
            if (s->active_ptr) __atomic_store_n(s->active_ptr, 0u, __ATOMIC_RELEASE);
            set_phase(s, FROZEN);
        }
    }
}

/* Post-A callback: verifies Frame A's backing stayed live while IDMAC_1 runs on c30_worker */
__attribute__((used, noinline)) void twof_on_post_a(struct state *s, U image) {
    if (!s || read_phase(s) != RECORDING || LOAD(s->returned) || !s->twof.a_candidate || image != s->twof.image_a) return;
    if (s->twof.stage >= TWOF_FAIL_ALLOC) {
        burst_release_unsubmitted(s);
        s->status = failure_status(s->twof.stage);
        return;
    }
    if (word(image, 0x1ec) != s->twof.handle_a || !raw_layout(s->twof.handle_a) ||
        word(s->twof.handle_a, 0x34) != s->twof.backing_a || !s->twof.handle_a_copy) {
        frame_state(s, TWOF_FAIL_LIFETIME, 7u);
        burst_release_unsubmitted(s);
        s->status = ST_FAIL;
        return;
    }
    if (s->twof.stage == TWOF_ALLOCATED || s->twof.stage == TWOF_TWO_BOUNDARIES) {
        frame_state(s, s->twof.b_candidate ? TWOF_PAIR_PENDING : s->twof.pending_stage, 8u);
    }
}

static int clone_meta_contract(U src, U dst, U dst_bytes) {
    if (!ram(src, 0x31a0u) || !ram(dst, 0x31a0u) || dst_bytes < 0x31a0u) return 0;
    for (unsigned i = 0u; i < 31u; i++) {
        U len = word(src, 0x2948u + 8u * i);
        U sp = word(src, 0x294cu + 8u * i);
        U cap = word(0xc26645f4u, 4u + 4u * i);
        U dp = word(dst, 0x294cu + 8u * i);
        if (len && (!ram(sp, len) || len > cap || dp < dst + 0x31a0u ||
                    cap > dst_bytes || dp > dst + dst_bytes - cap)) {
            return 0;
        }
    }
    return 1;
}

static void publish_isp_tpl(struct state *s, U mc, U mbytes, const void *src360,
                            const void *src364, U tag_bit) {
    s->m_clone = mc;
    s->m_clone_bytes = mbytes;
    memset(s->i_fake, 0, sizeof(s->i_fake));
    *(U *)(s->i_fake + 0x3a4u) = mc;
    B *m_scr = align64_ptr(s->mipu_scratch);
    B *m_364 = align64_ptr(s->mipu_364);
    MEMCPY(m_scr, src360, 0x3a0cu);
    CLEAN(m_scr, 0x3a0cu);
    MEMCPY(m_364, src364, 8u);
    CLEAN(m_364, 64u);
    U m45c = mc + 0x45cu;
    U m45c_a = m45c & ~63u;
    U m45c_n = ((m45c + 2048u + 63u) & ~63u) - m45c_a;
    cache_op((B *)(uintptr_t)m45c_a, m45c_n, 0);
    MEMCPY(s->qparams_tpl, ADDR_QPARAMS_DFT, sizeof(s->qparams_tpl));
    memset(s->jpg_flags_tpl, 0, sizeof(s->jpg_flags_tpl));
    JPEG_PREP(s->i_fake, 0u, 0u, s->qparams_tpl, s->jpg_flags_tpl);
    s->log.template_ready = ticks32();
    STORE(s->p_tpl_ready, 1u);
    s->log.rsvd[0] |= tag_bit;
}

/* Build early ISP template on cloned/synthetic buffers after Frame 0 without waiting for OEM Frame A */
__attribute__((used, noinline)) U build_early_isp_tpl(struct state *s) {
    if (!s) return 1u;
    U img_a = s->twof.image_a;
    U meta_a = s->twof.meta;
    U mbytes = word(0xc26645f4u, 0u);
    if (!ram(img_a, 0x1280u) || word(img_a, 0x3a4u) != meta_a ||
        !ram(meta_a, 0x31a0u) || mbytes < 0x31a0u || mbytes > 0x100000u) return 1u;
    if (!POOL_ON(3u) || REMAIN(3u, 0u) < 1u) return 2u;

    U mc = M_ALLOC(1u, 1u);
    if (!mc) return 3u;
    if (!clone_meta_contract(meta_a, mc, mbytes)) { M_FREE(mc); return 4u; }
    M_COPY(meta_a, mc);

    if (octet(0xc18c9480u + 3u) != 2u) {
        LENS_PREP1(mc + 0x2184u, mc + 0x216cu);
        LENS_PREP2(mc + 0x2184u, mc + 0x124u, mc + 0x2384u);
    }
    {
        U lens_arg[3] = { mc + 0x2184u, word(0xc239e6fcu, 0u), octet(mc + 0x216cu) };
        (void)LENS_PREP3(lens_arg, mc + 0x3164u);
    }

    U synth_aux = AUX_ALLOC(1u, mc);
    if (!ram(synth_aux, 0xd98u)) {
        if (synth_aux) AUX_FREE(synth_aux);
        M_FREE(mc);
        return 5u;
    }
    U src_aux = word(img_a, 0x264u);
    if (ram(src_aux, 0xd98u)) {
        U saved_aux4 = *(volatile U *)(uintptr_t)(synth_aux + 4u);
        U saved_aux2c = *(volatile U *)(uintptr_t)(synth_aux + 0x2cu);
        MEMCPY((void *)(uintptr_t)synth_aux, (const void *)(uintptr_t)src_aux, 0xd98u);
        *(volatile U *)(uintptr_t)(synth_aux + 4u) = saved_aux4;
        *(volatile U *)(uintptr_t)(synth_aux + 0x2cu) = saved_aux2c;
    }

    B *synth_img = (B *)(uintptr_t)RTOS_MALLOC(0x1300u, 0u);
    B *synth_task = (B *)(uintptr_t)RTOS_MALLOC(0x5000u, 0u);
    if (!ram((U)(uintptr_t)synth_img, 0x1300u) || !ram((U)(uintptr_t)synth_task, 0x5000u)) {
        if (synth_task) RTOS_FREE((U)(uintptr_t)synth_task);
        if (synth_img) RTOS_FREE((U)(uintptr_t)synth_img);
        AUX_FREE(synth_aux);
        M_FREE(mc);
        return 6u;
    }

    MEMCPY(synth_img, (const void *)(uintptr_t)img_a, 0x1280u);
    for (U off = 0x1acu; off <= 0x1ccu; off += 4u) *(U *)(synth_img + off) = 0u;
    *(U *)(synth_img + 0x1d4u) = 0u;
    *(U *)(synth_img + 0x1e4u) = 0u;
    IMG_RESET(synth_img);
    *(U *)(synth_img + 0x264u) = synth_aux;
    *(U *)(synth_img + 0x3a4u) = mc;

    memset(synth_task, 0, 0x5000u);
    *(U *)(synth_task + 0u) = 1u;
    *(U *)(synth_task + 0xcu) = (U)(uintptr_t)synth_img;

    (void)ISP_PREP_RUN(synth_task);

    U nz = 0u;
    for (U off = 0u; off < 0x3a0cu; off += 4u) nz |= *(const U *)(synth_task + 0x588u + off);
    if (nz) {
        publish_isp_tpl(s, mc, mbytes, synth_task + 0x588u, synth_task + 0x3f94u, 0x0200u);
    }

    RTOS_FREE((U)(uintptr_t)synth_task);
    RTOS_FREE((U)(uintptr_t)synth_img);
    AUX_FREE(synth_aux);
    if (!nz) {
        M_FREE(mc);
        return 7u;
    }
    return 0u;
}

static U plane_word(U p,U off) {
    if ((p&3u) || off>0xb0u || !(ram(p,0xb4u) ||
        (p>=0xcd700000u && p<=0xcd900000u-0xb4u))) return 0;
    return *(const volatile U *)(uintptr_t)(p+off);
}
/* Read-only: count actual opportunities while sampling and during drain.
 * Never issue display commands, touch GPU surfaces or call the RTOS from these taps. */
__attribute__((used,noinline)) void obs_display(struct state *s,U desc,U kind) {
    if (!s || read_phase(s)!=RECORDING || !LOAD(s->twof.a_candidate)) return;
    U phase=LOAD(s->returned) ? 2u : LOAD(s->stream_stop_g0) ? 1u : 0u;
    U *d=s->log.cross[11u+phase];
    __atomic_fetch_add(&d[kind],1u,__ATOMIC_RELAXED);
    U ui=octet(0xc181f6fcu),view=octet(0xc18292acu);
    U flags=ui|(view<<8)|((word(0xc181b278u,0)&255u)<<16)|((word(0xc237c7b4u,0)&1u)<<24);
    STORE(d[2],flags);
    if (kind!=0u || !ram(desc,24u) || (desc&3u) || word(desc,0)!=0xa03u) return;
    U plane=word(desc,0x14u);
    if (plane_word(plane,0x88u)!=720u || plane_word(plane,0x8cu)!=480u ||
        (plane_word(plane,0xb0u)>>28)!=0xeu) return;
    __atomic_fetch_add(&d[3],1u,__ATOMIC_RELAXED);
    if ((ui==1u||ui==2u) && view==0u && !word(0xc2016904u,0) && !word(0xc20168f8u,0) &&
        word(0xc181b278u,0)==1u && (word(0xc237c7b4u,0)&1u) && (word(0xc18200c0u,0)>>28)==0xdu) {
        U tick=ticks32();
        if (!__atomic_fetch_add(&d[4],1u,__ATOMIC_RELAXED)) STORE(d[5],tick);
        STORE(d[6],tick);
        STORE(d[7],word(0xc18200c0u,0));
    }
}

/* Read-only observations at the two OEM dispatchers. Neither the result
 * nor the error callback is filtered, acknowledged or replaced here. */
__attribute__((used,noinline)) void obs_oem_result(struct state *s,U bits,U caller,U which) {
    if (!s || read_phase(s)!=RECORDING || !s->twof.a_candidate) return;
    U pending=which==1u ? word(0xc18a6380u,0) : 0u;
    if (!bits && !pending) return;
    struct NativeTail *n=&s->native;
    if (!__atomic_fetch_add(&n->errors,1u,__ATOMIC_RELAXED)) {
        n->first_error_tick=ticks32();
        n->first_error_site=caller;
        n->first_error_bits=bits;
        n->first_error_aux=pending;
        n->dispatcher=which;
        n->aux=word(0xc18a637cu,0);
        n->camera_phase=octet(0xc18a6300u);
    }
}

/* Short bursts leave both ISP channels alone until the stock image
 * has been processed. The source belongs to the stock task only here. */
static void stock_template(struct state *s,B *p,B *img) {
    U idle=0u;
    if (!__atomic_compare_exchange_n(&s->tpl_state,&idle,1u,0,
            __ATOMIC_ACQ_REL,__ATOMIC_ACQUIRE)) return;
    U meta=word((U)img,0x3a4u), bytes=word(0xc26645f4u,0);
    U a=word((U)p,0x360u), b=word((U)p,0x364u);
    if (!LOAD(s->p_tpl_ready) && meta==s->twof.meta && ram(meta,0x31a0u) && bytes>=0x31a0u &&
        bytes<=0x100000u && ram(a,0x3a0cu) && ram(b,8u) &&
        POOL_ON(3u) && REMAIN(3u,0u)) {
        U mc=M_ALLOC(1u,1u);
        if (mc && clone_meta_contract(meta,mc,bytes)) {
            M_COPY(meta,mc);
            publish_isp_tpl(s,mc,bytes,(const void *)a,(const void *)b,0x100u);
        } else if(mc) M_FREE(mc);
    }
    STORE(s->tpl_state,2u);
}

/* Observe the OEM return, leaving the original BL and its return PC intact. */
__attribute__((used,noinline)) U hook_mipu(struct state *s,U rc,B *p,B *img_obj) {
    if (s && (LOAD(s->returned) || LOAD(s->off_done)) && read_phase(s)==RECORDING) {
        if (img_obj!=(B *)(uintptr_t)s->twof.image_a || p!=ADDR_P) {
            STORE(s->new_photo,1u);
        } else {
            STORE(s->log.cross[1][0],ticks32());
            if (rc==1u && !LOAD(s->new_photo) && !LOAD(s->native.errors) &&
                !LOAD(s->p_tpl_ready) && LOAD(s->off_done) && LOAD(s->wake)==2u) {
                stock_template(s,p,img_obj);
            }
            STORE(s->native.m_rc,rc);
            STORE(s->oem_m_done,rc==1u?1u:2u);
        }
    }
    return *(volatile U *)(p+0x374u);
}

__attribute__((used,noinline)) void obs_wait_in(struct state *s,U rc) {
    (void)rc;
    if(s && read_phase(s)==RECORDING) STORE(s->evf_wait_enter,ticks32());
}
__attribute__((used,noinline)) void obs_wait_out(struct state *s,U rc) {
    if(s && read_phase(s)==RECORDING) {
        STORE(s->evf_wait_rc,rc);STORE(s->evf_wait_exit,ticks32());
    }
}
__attribute__((used,noinline)) void obs_resume_in(struct state *s,U ctx) {
    if(!ctx && s && read_phase(s)==RECORDING) STORE(s->evf_resume_enter,ticks32());
}
__attribute__((used,noinline)) void obs_resume_out(struct state *s,U rc) {
    if(s && read_phase(s)==RECORDING) {
        STORE(s->evf_resume_ret,rc);STORE(s->evf_resume_exit,ticks32());
    }
}
__attribute__((used,noinline)) void obs_evf_cfg_enter(struct state *s) {
    if (s && read_phase(s) == RECORDING) {
        __atomic_fetch_add(&s->evf_cfg_cnt, 1u, __ATOMIC_RELAXED);
        STORE(s->evf_cfg_tick, ticks32());
    }
}
__attribute__((used,noinline)) void obs_evf_cb(struct state *s, U ev, U flags) {
    if (!s || read_phase(s) != RECORDING) return;
    if (!LOAD(s->returned) && !LOAD(s->off_done) && !(LOAD(s->test_flags) & TF_KEEP_OBS)) return;
    if (!__atomic_fetch_add(&s->cb_cnt, 1u, __ATOMIC_RELAXED))
        STORE(s->cb_first_tick, ticks32());
    STORE(s->cb_last_r0, ev);
    STORE(s->cb_last_r1, flags);
    if ((ev & 0xfffffff0u) == 0x42180800u)
        __atomic_fetch_add(&s->cb_80x_cnt, 1u, __ATOMIC_RELAXED);
    if (flags & 0x1000u)
        __atomic_fetch_add(&s->cb_frame_cnt, 1u, __ATOMIC_RELAXED);
}
__attribute__((used,noinline)) void obs_de2a(struct state *s, U ctx) {
    if (!s || read_phase(s) != RECORDING) return;
    if (!LOAD(s->returned) && !LOAD(s->off_done) && !(LOAD(s->test_flags) & TF_KEEP_OBS)) return;
    __atomic_fetch_add(&s->de2a_cnt, 1u, __ATOMIC_RELAXED);
    STORE(s->de2a_last_tick, ticks32());
    if (!ram(ctx, 0x80u)) return;
    U r6 = word(ctx, 0xcu);
    U r5_64 = word(ctx, 0x64u);
    U r5_74 = octet(ctx + 0x74u);
    U r6_d = 0u, r6_64 = 0u, r6_270 = 0u;
    if (ram(r6, 0x274u)) {
        r6_d = octet(r6 + 0xdu);
        r6_64 = word(r6, 0x64u);
        r6_270 = word(r6, 0x270u);
    }
    STORE(s->de2a_info, (r6_d & 0xffu) | ((r5_64 & 0xffu) << 8) | ((r5_74 & 0xffu) << 16) |
          ((ram(r6, 0x274u) ? 1u : 0u) << 24));
    STORE(s->de2a_r6_64, r6_64);
    STORE(s->de2a_r6_270, r6_270);
}
__attribute__((used,noinline)) U hook_evf_update(struct state *s,U ctx_idx,void *evf_state) {
    if (s && !ctx_idx && read_phase(s)==RECORDING && LOAD(s->wake)==2u &&
        !LOAD(s->returned) && !LOAD(s->off_done) && LOAD(s->p_tpl_ready) && *ADDR_EVF_Q0)
        STORE(s->early_evf,1u);
    U observe=s && ctx_idx==0u && (LOAD(s->evf_reinit_frames) || LOAD(s->off_done));
    if (observe && !__atomic_fetch_add(&s->hook_d_count,1u,__ATOMIC_RELAXED))
        STORE(s->evf_ticks[2],ticks32());
    U ret=EVF_UPDATE(ctx_idx,evf_state);
    if (observe && ret==1u) {
        if (!LOAD(s->evf_valid)) STORE(s->log.cross[1][1],ticks32());
        __atomic_fetch_add(&s->evf_valid,1u,__ATOMIC_RELEASE);
    }
    return ret;
}

/* Dedicated C20 mode hooks:
 *  - hook_ui_is_cont (0x10457dbe): returns 1 while C20 is armed/capturing so S mode
 *    borrows H+'s non-blackout display pipeline (0x102af08a + Display cmd 0x28).
 *  - hook_cap_suppress_cont (0x102224fe): returns 1 once C20 owns Frame A so stock
 *    H+/CH/CL follow-up firing (0x10225914 -> 0x46) can NEVER hijack the burst! */
__attribute__((used,noinline)) U hook_ui_is_cont(struct state *s) {
    if (!s || (LOAD(s->test_flags) & TF_NO_UI_CONT)) return 0u;
    if (read_phase(s) == RECORDING && !LOAD(s->returned) && !LOAD(s->pipe_abort)) {
        __atomic_fetch_add(&s->ui_cont_hits, 1u, __ATOMIC_RELAXED);
        return 1u;
    }
    return 0u;
}
__attribute__((used,noinline)) U hook_cap_is_cont(struct state *s, U rel, U sub) {
    U stock = (rel >= 1u && rel <= 3u && sub != 5u && sub != 6u) ? 1u : 0u;
    if (!s || (LOAD(s->test_flags) & TF_NO_CAP_SUPP)) return stock;
    if (read_phase(s) != RECORDING) return stock;
    U stg = LOAD(s->twof.stage);
    if (stg == TWOF_ARMED) {
        /* Armed before Frame A allocates: borrow H+ non-blackout display even in S mode! */
        return 1u;
    }
    if (stg >= TWOF_ALLOCATED) {
        /* C20 owns the burst: suppress stock H+/CH/CL follow-up firing! */
        __atomic_fetch_add(&s->cap_supp_hits, 1u, __ATOMIC_RELAXED);
        return 0u;
    }
    return stock;
}

static int p16_owned(const P16Slot *x) {
    return x->h && x->rec && word(x->h, 0) == 1u && word(x->h, 4) == x->rec &&
           word(x->rec, 0) == x->base && word(x->rec, 4) == x->span && word(x->rec, 8) == x->h &&
           x->base >= 0xd4e00000u && x->base <= 0xe55e8000u - x->span && !(x->base & 511u);
}

/* Enforce single-segment 68-unit Pool 16 FIFO (no 38+38 split / START_TAIL).
 * A malformed ownership record is quarantined, never released through a guessed handle. */
static int get_part(P16Slot *x,U units) {
    x->span=units*OUT_UNIT;
    x->h=POOL_GET(1u,16u,x->span);
    if(!x->h)return 0;
    x->rec=word(x->h,4);
    x->base=word(x->rec,0);
    return p16_owned(x)?1:-1;
}
static int acquire_p16_slots(struct state *s) {
    P16Slot *x=s->parts;
    memset(s->parts,0,sizeof(s->parts));
    int ok=get_part(&x[0],OUT_UNITS);
    if(ok==1 && !jq_init(&s->ctl.q,x[0].base,0u))ok=-1;
    if(ok<0) { s->quarantine=1; return 0; }
    if(ok!=1) return 0;
    /* Optional 2-unit Pool 16 staging buffer for secondary hardware JPEG_ENC (0x114). */
    s->ctl.jpg2_addr = 0u;
    s->ctl.jpg2_mode = LOAD(s->dual_jpg_mode) & 3u;
    if (s->ctl.jpg2_mode < 2u && REMAIN(16u, 0u) >= 10u) {
        int ok2 = get_part(&x[1], 2u);
        if (ok2 == 1) {
            s->ctl.jpg2_addr = x[1].base;
        } else if (ok2 < 0) {
            s->quarantine = 1;
            return 0;
        }
    }
    return 1;
}
static int owns_window(struct state *s,U dst) {
    const P16Slot *x=&s->parts[0];
    return x->h && p16_owned(x) && dst>=x->base &&
           dst-x->base<=x->span-OUT_WINDOW && !(dst&511u);
}

static int acquire_yc_ring(struct state *s, U meta) {
    /* 4-slot Y/C ring during FAST: slots 0,2 from Pool 8, slots 1,3 from Pool 9.
     * Eliminates f[0] 2-pass JPEG stall (57.6 ms) and MIPU gap stalls! */
    for (unsigned i = 0u; i < RING_SLOTS; i++) {
        U h = ((i & 1u) == 0u) ? YC_ALLOC_P8(1u, meta) : YC_ALLOC_P9(1u, meta);
        if (!h) return 0;
        for (unsigned j = 0u; j < i; j++) {
            if (h == s->yc_ring[j]) { s->quarantine = 1u; return 0; }
        }
        s->yc_ring[i] = h;
        if (!word(h,0x18) || !word(h,0x2c)) return 0;
    }
    return REMAIN(8u,0u)>=1u && REMAIN(9u,0u)>=1u;
}

static void view_disarm(struct state *s);
static void shrink_yc_ring_for_handoff(struct state *s) {
    /* Return extra FAST-mode slots [2..3] and 0x114 staging lease before OEM handoff
     * so REMAIN(8)>=2, REMAIN(9)>=2, and REMAIN(16)>=10. */
    for (unsigned i = YC_TAIL_COUNT; i < RING_SLOTS; i++) {
        if (s->yc_ring[i]) {
            (void)POOL_FREE_YC16(s->yc_ring[i]);
            s->yc_ring[i] = 0u;
        }
    }
    if (s->parts[1].h && p16_owned(&s->parts[1])) {
        (void)POOL_FREE_YC16(s->parts[1].h);
        memset(&s->parts[1], 0, sizeof(s->parts[1]));
        s->ctl.jpg2_addr = 0u;
    }
}
static void release_yc_ring(struct state *s) {
    while (LOAD(s->view_busy)) SLEEP(1u);
    view_disarm(s);
    for (unsigned i = 0u; i < RING_SLOTS; i++) {
        if (s->yc_ring[i]) {
            (void)POOL_FREE_YC16(s->yc_ring[i]);
            s->yc_ring[i] = 0u;
        }
    }
}

static void release_p16_slots(struct state *s) {
    if (s->parts[1].h && !s->quarantine && !(s->ctl.active & (START_J2 | START_TAIL))) {
        if (p16_owned(&s->parts[1])) {
            (void)POOL_FREE_YC16(s->parts[1].h);
            memset(&s->parts[1], 0, sizeof(s->parts[1]));
            s->ctl.jpg2_addr = 0u;
        } else {
            s->quarantine = 1u;
            return;
        }
    }
    if(s->quarantine || s->ctl.q.pending || s->ctl.q.put!=s->ctl.q.pop)return;
    P16Slot *x=&s->parts[0];
    if(!x->h)return;
    if(!p16_owned(x) || s->parts[1].h){s->quarantine=1;return;}
    (void)POOL_FREE_YC16(x->h);
    memset(s->parts,0,sizeof(s->parts));
}

/* Sample outside the programmed window, inside the same owned allocation.
 * Probe both sides of the C3B007 excess length and the physical tail. */
static U guard(B *base, U cap, U span, U check) {
    U mask = 0;
    for (U k=0; k<7; ++k) {
        U off = k==0 ? cap : k==1 ? cap+4096 : k==2 ? cap+372736 :
                k==3 ? cap+372800 : k==4 ? span-64 : k==5 ? cap-64 : cap+65536u-64u;
        /* Bit 5 is a positive control immediately INSIDE frame 0's window. */
        if (k==5 && cap!=7340032u) continue;
        if (off > span-64) continue;
        U bytes = k ? 64 : 512;
        volatile U *p = (volatile U *)(base + off);
        if (check) {
            INVALIDATE(base+off, bytes);
            __asm__ volatile("dsb sy" ::: "memory");
        }
        for (U t=0; t<bytes/4; ++t) {
            U pattern = 0xa53cf19bu ^ (U)(uintptr_t)(p+t);
            if (!check) p[t]=pattern;
            else if (p[t]!=pattern) mask |= 1u<<k;
        }
        if (!check) CLEAN(base+off, bytes);
    }
    __asm__ volatile("dsb sy" ::: "memory");
    return mask;
}

static void pump_ctl(struct state *s) {
    if (LOAD(s->p_tpl_ready)) s->ctl.template_ready = 1u;
    ctl_sync_ready(s);
    U64 now = (s->twof.t_tg1 && cntpct() >= s->twof.t_tg1) ? (cntpct() - s->twof.t_tg1) : 0ull;
    if (LOAD(s->pipe_abort)) return;
    if (s->allow_bg) {
        if (s->ctl.mode==FAST && LOAD(s->stream_stop_g0)) s->ctl.mode=BARRIER;
        plan_handoff(&s->ctl);
    }
    for (unsigned k = 0u; k < 6u; k++) {
        Command c = issue(&s->ctl, now);
        if (!c.type) break;
        if (c.type == START_M) { s->cmd_m = c; STORE(s->has_cmd_m, 1u); }
        else if (c.type == START_J) { s->cmd_j = c; STORE(s->has_cmd_j, 1u); }
        else if (c.type == START_J2) { s->cmd_j2 = c; STORE(s->has_cmd_j2, 1u); }
        else if (c.type == START_TAIL) { s->cmd_tail = c; STORE(s->has_cmd_tail, 1u); }
        else if (c.type == START_SD) { s->cmd_sd = c; STORE(s->has_cmd_sd, 1u); }

        else { fail(&s->ctl, E_CLOCK); break; }
    }
}

static __attribute__((noinline)) B *mipu_job(struct state *s,U raw_h,U yc_h,U tail) {
    B *m_scr = align64_ptr(s->mipu_scratch);
    B *m_364 = align64_ptr(s->mipu_364);
    if (!LOAD(s->mipu_done_idx)) {
        CLEAN(m_scr, 0x3a0cu);
        CLEAN(m_364, 64u);
    }
    B *job = align64_ptr(s->work_p);
    memset(job, 0, 0x3c0u);
    *(U *)(job + 4u) = 1u;
    job[0x378u] = 1u;
    *(U *)(job + 8u) = raw_h;
    MEMCPY(job + 0x1acu, (const void *)(uintptr_t)yc_h, 0x68u);
    *(U *)(job + 0x35cu) = s->m_clone + 0x45cu;
    *(U *)(job + 0x360u) = (U)(uintptr_t)m_scr;
    *(U *)(job + 0x364u) = (U)(uintptr_t)m_364;
    *(U *)(job + 0x374u) = tail ? 0u : 1u;
    *(U *)(job + 0x380u) = (U)(uintptr_t)s->i_fake;
    CLEAN(job, 0x3c0u);
    __asm__ volatile("dsb sy" ::: "memory");

    return job;
}

/* Live View is active when UI state is 1 or 2 AND camera phase low byte == 0x08.
 * Entering Nikon Menu or Playback sets ui == 4, cam_ph & 0xff == 0x01, EVF_Q0 = 0, HW0 = 0. */
static int in_live_view(void) {
    U ui = octet(0xc181f6fcu);
    U cph = octet(0xc18a6300u);
    return (ui == 1u || ui == 2u) && cph == 0x08u;
}
static int non_lv_ui_idle(void) {
    return !in_live_view() && !*ADDR_EVF_Q0 && !*ADDR_HW_BUSY0;
}

static int stock_live(struct state *s) {
    return LOAD(s->returned) && LOAD(s->oem_m_done)==1u &&
        LOAD(s->writer_seen) && !LOAD(s->native.writer_rc) &&
        !LOAD(s->native.errors) && !LOAD(s->new_photo) &&
        LOAD(s->evf_valid)>=2u && *ADDR_EVF_Q0 && software_idle();
}

/* Post-job ownership check: EVF_Q0 == 0 in Live View means stock EVF is idle between
 * frames, and ui == 4 / cph == 0x01 means user intentionally entered Menu or Playback
 * (where MIPU Q1, JPEG 0x113, and SD writes remain 100% safe and active). */
static int stock_live_post(struct state *s) {
    return LOAD(s->returned) && LOAD(s->oem_m_done)==1u &&
        LOAD(s->writer_seen) && !LOAD(s->native.writer_rc) &&
        !LOAD(s->native.errors) && !LOAD(s->new_photo) &&
        (LOAD(s->evf_valid)>=2u || non_lv_ui_idle()) && software_idle();
}

/* Same submit endpoint as 100aa1e0(queue=1), isolated command storage.
 * Pair=0, no writes to Q0 or the OEM Q1 command buffer. */
static int tail_job(struct state *s,const Command *c) {
    U i=c->gen, h=s->raw_pool_h[c->slot], yc=s->yc_ring[c->addr];
    U *owner=(U *)0xc236c488u;
    for (U n=0; n<100u && (LOAD(*owner) || *ADDR_HW_BUSY1); n++) SLEEP(2u);
    if (!stock_live_post(s) || !yc || !raw_layout(h) || word(h,0x34)!=s->raw_pool_bk[c->slot] ||
        LOAD(*owner) || *ADDR_HW_BUSY1) {
        U *tw_tj = (U *)(uintptr_t)(s->view.tone + 0x138u);
        tw_tj[0] = i; tw_tj[1] = 0xdead0001u; tw_tj[2] = *ADDR_HW_BUSY1;
        tw_tj[3] = (LOAD(s->returned) ? 1u : 0u) |
                   ((LOAD(s->oem_m_done) == 1u) ? 2u : 0u) |
                   (LOAD(s->writer_seen) ? 4u : 0u) |
                   (!LOAD(s->native.writer_rc) ? 8u : 0u) |
                   (!LOAD(s->native.errors) ? 16u : 0u) |
                   (!LOAD(s->new_photo) ? 32u : 0u) |
                   ((LOAD(s->evf_valid) >= 2u) ? 64u : 0u) |
                   (*ADDR_EVF_Q0 ? 128u : 0u) |
                   (software_idle() ? 256u : 0u);
        tw_tj[4] = LOAD(s->evf_valid); tw_tj[5] = LOAD(*owner);
        tw_tj[6] = word(SW, 0); tw_tj[7] = PHOTO_PHASE();
        return 0;
    }
    B *job=mipu_job(s,h,yc,1u);
    PrivateBank *pb=(PrivateBank *)align64_ptr(s->priv_q0_raw);
    memset(pb,0,sizeof(*pb));
    MIPU_PREP(job,pb->cmd,pb->payload);
    CLEAN_INVALIDATE(pb,sizeof(*pb));
    __asm__ volatile("dsb sy" ::: "memory");
    U free=0u;
    for (U n=0; n<100u && (LOAD(*owner) || *ADDR_HW_BUSY1); n++) SLEEP(2u);
    if (!stock_live_post(s) || *ADDR_HW_BUSY1 ||
        !__atomic_compare_exchange_n(owner,&free,1u,0,__ATOMIC_ACQ_REL,__ATOMIC_ACQUIRE)) {
        U *tw_tj = (U *)(uintptr_t)(s->view.tone + 0x138u);
        tw_tj[0] = i; tw_tj[1] = 0xdead0002u; tw_tj[2] = *ADDR_HW_BUSY1;
        tw_tj[3] = (LOAD(s->returned) ? 1u : 0u) |
                   ((LOAD(s->oem_m_done) == 1u) ? 2u : 0u) |
                   (LOAD(s->writer_seen) ? 4u : 0u) |
                   (!LOAD(s->native.writer_rc) ? 8u : 0u) |
                   (!LOAD(s->native.errors) ? 16u : 0u) |
                   (!LOAD(s->new_photo) ? 32u : 0u) |
                   ((LOAD(s->evf_valid) >= 2u) ? 64u : 0u) |
                   (*ADDR_EVF_Q0 ? 128u : 0u) |
                   (software_idle() ? 256u : 0u);
        tw_tj[4] = LOAD(s->evf_valid); tw_tj[5] = LOAD(*owner);
        tw_tj[6] = word(SW, 0); tw_tj[7] = PHOTO_PHASE();
        return 0;
    }
    U t=ticks32();
    if (!s->log.cross[1][2]) s->log.cross[1][2]=t;
    U rc=((U (*)(void *,U))0x100c9f25u)(pb->cmd,3000u);
    __asm__ volatile("dsb sy" ::: "memory");
    STORE(*owner,0u);
    U finish=ticks32();
    if (i<LOG_FRAMES) {
        C3BFrame *f=&s->log.f[i];
        f->mipu_t0=t; f->mipu_t1=finish; f->mipu_ticks=finish-t;
        f->mipu_ret=!rc; f->ring_slot=c->addr; f->ring_occ=1u;
    }
    for(U n=0;!rc && *ADDR_HW_BUSY1 && n<80u;n++) SLEEP(1u);
    if (rc || *ADDR_HW_BUSY1 || !stock_live_post(s)) {
        U *tw_tj = (U *)(uintptr_t)(s->view.tone + 0x138u);
        tw_tj[0] = i;
        tw_tj[1] = rc;
        tw_tj[2] = *ADDR_HW_BUSY1;
        tw_tj[3] = (LOAD(s->returned) ? 1u : 0u) |
                   ((LOAD(s->oem_m_done) == 1u) ? 2u : 0u) |
                   (LOAD(s->writer_seen) ? 4u : 0u) |
                   (!LOAD(s->native.writer_rc) ? 8u : 0u) |
                   (!LOAD(s->native.errors) ? 16u : 0u) |
                   (!LOAD(s->new_photo) ? 32u : 0u) |
                   ((LOAD(s->evf_valid) >= 2u) ? 64u : 0u) |
                   (*ADDR_EVF_Q0 ? 128u : 0u) |
                   (software_idle() ? 256u : 0u);
        tw_tj[4] = LOAD(s->evf_valid);
        tw_tj[5] = LOAD(s->new_photo);
        tw_tj[6] = word(SW, 0);
        tw_tj[7] = PHOTO_PHASE();
        s->log.err_detail=0x51010000u|i;return 0;
    }
    s->log.cross[1][3]++;
    STORE(s->mipu_done_idx, LOAD(s->mipu_done_idx) + 1u);
    return 1;
}
static int run_mipu_job(struct state *s, const Command *c) {
    U i = c->gen;
    if (LOAD(s->returned)) return tail_job(s,c);
    U yc_h=s->yc_ring[c->addr];
    U raw_h=s->raw_pool_h[c->slot];
    B *job=mipu_job(s,raw_h,yc_h,0u);
    volatile U *busy=ADDR_MIPU0_BUSY, *bank=ADDR_HW_BUSY0;
    /* Bounded wait for any transient 1-2 ms clear of previous MIPU job. */
    for (U n = 0u; n < 20u && (*busy || *bank || *ADDR_HW_BUSY1 || word(0xc236bb98u,0) || word(0xc236c488u,0)); ++n)
        SLEEP(1u);
    U busy_flags = (*busy ? 1u : 0u) | (*bank ? 2u : 0u);
    U64 mt0 = cntpct();
    if (busy_flags || *ADDR_HW_BUSY1 || word(0xc236bb98u,0) ||
        word(0xc236c488u,0) || LOAD(s->early_evf) || *ADDR_EVF_Q0 ||
        !raw_layout(raw_h) || word(raw_h,0x34)!=s->raw_pool_bk[c->slot]){
        s->log.err_detail=0x39010000u|i;return 0;
    }
    if (!LOAD(s->q0_snap_done)) {
        for (U k = 0u; k < 4u; k++) s->q0_hdr_snap[k] = word(0xc236bb98u, k * 4u);
        s->q0_hdr_snap[4] = word(0xc236bb98u, 0x24u);
        s->q0_hdr_snap[5] = word(0xc236bb98u, 0x28u);
        s->q0_hdr_snap[6] = word(0xc236bb98u, 0x34u);
        s->q0_hdr_snap[7] = word(0xc236bb98u, 0x108u);
        STORE(s->q0_snap_done, 1u);
    }
    /* Build command into 64B-aligned private storage so OEM's EVF Q0 descriptor
     * at 0xc236bb98 + 0x34 .. +0x8f0 is never overwritten by still jobs. */
    PrivateBank *pb = (PrivateBank *)align64_ptr(s->priv_q0_raw);
    memset(pb, 0, sizeof(*pb));
    MIPU_PREP(job, pb->cmd, pb->payload);
    CLEAN_INVALIDATE(pb, sizeof(*pb));
    __asm__ volatile("dsb sy" ::: "memory");
    /* Re-check after building the private command. Do not overwrite a
     * concurrently claimed OEM flag. */
    U free=0u;
    if (*ADDR_EVF_Q0 || *ADDR_HW_BUSY0 || *ADDR_HW_BUSY1 || *ADDR_MIPU0_BUSY ||
        word(0xc236c488u,0) || LOAD(s->early_evf) ||
        !__atomic_compare_exchange_n((U *)0xc236bb98u,&free,1u,0,__ATOMIC_ACQ_REL,__ATOMIC_ACQUIRE)) {
        s->log.err_detail=0x47010000u|i;
        return 0;
    }
    __asm__ volatile("dsb sy" ::: "memory");
    U sub_rc = MIPU_SUBMIT_Q0(pb->cmd, 3000u);
    *(volatile U *)0xc236bb98u = 0u;
    __asm__ volatile("dsb sy" ::: "memory");
    U mret = (sub_rc == 0u) ? 1u : 0u;
    STORE(s->priv_submit_used, 1u);
    if (*ADDR_EVF_Q0 || LOAD(s->early_evf)){
        s->log.err_detail=0x39020000u|i;return 0;
    }
    U64 mt1 = cntpct();
    busy_flags |= (*busy ? 4u : 0u) | (*bank ? 8u : 0u);
    for (unsigned n = 0u; (*busy || *bank || *ADDR_HW_BUSY1) && n < 80u; ++n) {
        SLEEP(1u);
        busy_flags += 16u;
    }
    if (*busy || *bank || *ADDR_HW_BUSY1) busy_flags |= 0x80000000u;

    if (i < LOG_FRAMES) {
        s->log.busy[i] = busy_flags;
        s->log.f[i].mipu_t0 = (U)mt0;
        s->log.f[i].mipu_t1 = (U)mt1;
        s->log.f[i].mipu_ticks = (U)(mt1 - mt0);
        s->log.f[i].mipu_ret = mret;
        s->log.f[i].ring_slot = c->addr;
        U jdone = LOAD(s->ctl.j);
        U occ = (i >= jdone) ? (i - jdone + 1u) : 1u;
        s->log.f[i].ring_occ = occ;
        if (occ > s->log.max_ring_occ) s->log.max_ring_occ = occ;
    }
    if (mret != 1u || (busy_flags & 0x80000000u)) {
        s->log.err_detail = (i << 16) | 1u;
        return 0;
    }
    STORE(s->mipu_done_idx, LOAD(s->mipu_done_idx) + 1u);
    return 1;
}

static int run_jpeg_job(struct state *s, const Command *c, U *bytes_out) {
    U i = c->gen, seq = c->seq;
    U yc_h = s->yc_ring[c->slot];
    if (LOAD(s->returned) && !stock_live_post(s)) return 0;
    U pos = c->addr;
    if (!pos || !owns_window(s, pos)) {
        if (i < LOG_FRAMES) s->log.f[i].jpg_rc = 0xdead0020u;
        s->log.err_detail = 0x51000000u | (i & 0xffffffu);
        s->quarantine = 1u;
        return 0;
    }
    B *dst = (B *)(uintptr_t)pos;
    JpgJob *q = &s->jpg_job;
    memset(q, 0, sizeof(*q));
    U *a = q->args, *j = q->j;
    U span = OUT_WINDOW, max_bytes = seq ? 3u * OUT_UNIT - 65536u : 7340032u;
    cache_op(dst, max_bytes, 1);
    guard(dst, max_bytes, span, 0u);
    q->out[2] = (U)(uintptr_t)dst;
    a[0] = yc_h + 0x18u;
    a[1] = (U)(uintptr_t)q->out;
    a[2] = max_bytes;
    a[3] = 0u;
    U qual = (s->jpg_flags_tpl[3] >> 16) & 0xffu;
    if (qual == 0u || qual > 2u) qual = 1u;
    a[7] = (qual << 16);
    for (unsigned k = 0u; k < 6u; k++) j[40u + k] = a[4u + k];
    U prof = qual;
    if (seq && qual == 1u) {
        if (s->prev_final_scale >= 4259u && s->prev_final_scale <= 65535u &&
            s->prev_jpg_bytes >= 4127628u && s->prev_jpg_bytes <= 6711180u) {
            j[46] = j[41] = 1u;
            j[47] = j[42] = 0x80000000u;
            j[48] = s->prev_final_scale;
            j[49] = s->prev_jpg_bytes;
            j[45] = (U)(uintptr_t)&j[46];
            prof |= 0x100u;
        }
    }
    JPEG_BUILD(a, j + 40u, j);
    if (j[7] != (U)(uintptr_t)dst) {
        if (i < LOG_FRAMES) s->log.f[i].jpg_rc = 0xdead0001u;
        return 0;
    }
    j[8] = max_bytes;

    U64 t0 = cntpct();
    /* JPEG 0x113 is independent of MIPU Q0: during off_done -> BARRIER -> returned
     * handoff, OEM may legitimately wake EVF_Q0 before returned==1. */
    if (LOAD(s->returned) ? !stock_live_post(s) : (!LOAD(s->off_done) && (*ADDR_EVF_Q0 || LOAD(s->early_evf)))) {
        s->log.err_detail = 0x39030000u | i; return 0;
    }
    U rc = JPEG_SYNC(j, 50u);
    if (LOAD(s->returned) ? !stock_live_post(s) : (!LOAD(s->off_done) && (*ADDR_EVF_Q0 || LOAD(s->early_evf)))) {
        s->log.err_detail = 0x39040000u | i; return 0;
    }
    U64 t1 = cntpct();
    U n = j[18];
    if (i < LOG_FRAMES) {
        C3BFrame *row = &s->log.f[i];
        row->profile = prof;
        row->jpg_t0 = (U)t0;
        row->jpg_t1 = (U)t1;
        row->jpg_ticks = (U)(t1 - t0);
        row->jpg_rc = rc;
        row->jpg_bytes = n;
        row->attempts = j[19];
        row->first_scale = j[20];
        row->first_bytes = j[21];
        row->final_scale = j[17];
        s->log.output[i] = pos;
    }
    if (rc != 0u || j[16] != 0u || !j[17] || n < 600u || n > max_bytes || n > OUT_MAX) {
        s->log.err_detail = ((j[16] & 0xffffu) << 16) | ((a[7] >> 16) & 0xffu) | ((n > max_bytes ? 1u : 0u) << 8);
        if (rc || j[16] || n>max_bytes) STORE(s->bad_window,1u);
        if (i < LOG_FRAMES && !s->log.f[i].jpg_rc) {
            s->log.f[i].jpg_rc = (n > max_bytes) ? 0xdead0004u : (j[16] ? 0xdead0002u : 0xdead0005u);
        }
        return 0;
    }
    U sampled = guard(dst, max_bytes, span, 1u);
    U changed = sampled & 95u;
    if (i < LOG_FRAMES) {
        if (sampled & 32u) s->log.f[i].profile |= 0x400u;
        s->log.f[i].profile |= 0x200u | (changed << 16);
    }
    if (changed) {
        STORE(s->bad_window,1u);
        if (i < LOG_FRAMES) s->log.f[i].jpg_rc = 0xdead0010u;
        s->log.err_detail = 0x47000000u | ((i & 0xffffu) << 8) | changed;
        return 0;
    }
    INVALIDATE(dst, 64u);
    INVALIDATE(dst + ((n - 2u) & ~63u), (((n - 2u) & 63u) == 63u) ? 128u : 64u);
    __asm__ volatile("dsb sy" ::: "memory");
    if (dst[0] != 0xffu || dst[1] != 0xd8u || dst[n - 2u] != 0xffu || dst[n - 1u] != 0xd9u) {
        if (i < LOG_FRAMES) s->log.f[i].jpg_rc = 0xdead0003u;
        return 0;
    }
    s->prev_final_scale = j[17];
    s->prev_jpg_bytes = n;
    *bytes_out = n;
    s->log.cross[2][4]=ticks32();
    STORE(s->jpg_done_idx, LOAD(s->jpg_done_idx) + 1u);
    return 1;
}

/* One consumer per command kind. No codec or filesystem call under ctl_lock. */
static int run_sd_write(struct state *, const Command *, unsigned);
static void consume(struct state *s, U kind) {
    volatile U *flag = kind == START_J ? &s->has_cmd_j : &s->has_cmd_sd;
    while (!LOAD(s->pipe_abort) && !LOAD(s->stream_done)) {
        spin_lock(&s->ctl_lock);
        if (LOAD(s->off_done) && !LOAD(s->returned) && *ADDR_EVF_Q0 && s->ctl.mode != SUSTAIN && s->ctl.mode != WAIT_ACK)
            s->ctl.mode = BARRIER;
        s->ctl.prefer_latest = (s->ctl.mode == FAST) ? 1u : 0u;
        pump_ctl(s);
        int take = LOAD(*flag) && !s->ctl.error;
        Command c = take ? (kind == START_J ? s->cmd_j : s->cmd_sd) : (Command){0};
        if (take) STORE(*flag, 0u);
        unlock(&s->ctl_lock);
        if (!take) { SLEEP(1u); continue; }
        U n = c.n;
        int ok = kind == START_J ? run_jpeg_job(s,&c,&n) : run_sd_write(s,&c,s->batch);
        spin_lock(&s->ctl_lock);
        complete_slot(&s->ctl, kind == START_J ? J_DONE : FILE_CLOSED, c.gen, c.slot, n, (u32)ok, c.seq);
        if (kind==START_J && ok && c.seq<BURST_LIMIT && s->ctl.q.put==c.seq+1u) {
            const Ticket *x=&s->ctl.q.ticket[c.seq&OUT_MASK];
            if (x->addr!=c.addr || x->length!=n || x->frame_gen!=c.gen) {
                STORE(s->bad_window,1u);
                fail(&s->ctl,E_LEASE);
            } else s->sealed[c.seq]=*x;
        }
        if (!ok) {
            if (kind == START_J) STORE(s->unsafe_engine, 1u);
            else STORE(s->sd_fault,1u);
            s->status = kind == START_J ? ST_JPEG_ERR : ST_IO;
            STORE(s->pipe_abort, 1u);
        }
        pump_ctl(s);
        unlock(&s->ctl_lock);
    }
}
/* Secondary hardware JPEG_ENC (0x114, lane=1, sync=0x10125caf) into isolated
 * 2-unit Pool 16 staging buffer s->parts[1]. On any error, returns 0 so
 * controller cleanly falls back to 0x113 without failing the burst! */
static int run_jpeg2_job(struct state *s, const Command *c, U *bytes_out) {
    U i = c->gen;
    U yc_h = s->yc_ring[c->slot];
    if (LOAD(s->returned) || !yc_h || !p16_owned(&s->parts[1]) || c->addr != s->parts[1].base) {
        STORE(s->j2_last_rc, 0xdead0101u);
        return 0;
    }
    B *dst = (B *)(uintptr_t)c->addr;
    U max_bytes = OUT_MAX;
    JpgJob *q = &s->jpg2_job;
    memset(q, 0, sizeof(*q));
    U *a = q->args, *j = q->j;
    cache_op(dst, max_bytes, 1);
    q->out[2] = (U)(uintptr_t)dst;
    a[0] = yc_h + 0x18u;
    a[1] = (U)(uintptr_t)q->out;
    a[2] = max_bytes;
    a[3] = 1u; /* Hardware lane 1: JPEG_ENC (0x114) */
    U qual = (s->jpg_flags_tpl[3] >> 16) & 0xffu;
    if (qual == 0u || qual > 2u) qual = 1u;
    a[7] = (qual << 16);
    for (unsigned k = 0u; k < 6u; k++) j[40u + k] = a[4u + k];
    /* Warm 1-pass feedback from lane 1 history (or lane 0 on lane 1's first frame). */
    U p_scale = s->prev_jpg2_scale ? s->prev_jpg2_scale : LOAD(s->prev_final_scale);
    U p_bytes = s->prev_jpg2_bytes ? s->prev_jpg2_bytes : LOAD(s->prev_jpg_bytes);
    if (qual == 1u && p_scale >= 4259u && p_scale <= 65535u &&
        p_bytes >= 4127628u && p_bytes <= 6711180u) {
        j[46] = j[41] = 1u;
        j[47] = j[42] = 0x80000000u;
        j[48] = p_scale;
        j[49] = p_bytes;
        j[45] = (U)(uintptr_t)&j[46];
    }
    JPEG_BUILD(a, j + 40u, j);
    if (j[7] != (U)(uintptr_t)dst) {
        STORE(s->j2_last_rc, 0xdead0102u);
        return 0;
    }
    j[8] = max_bytes;
    U64 t0 = cntpct();
    U rc = JPEG_ENC_SYNC(j, 50u);
    U64 t1 = cntpct();
    U n = j[18];
    if (rc != 0u || j[16] != 0u || !j[17] || n < 600u || n > max_bytes) {
        STORE(s->j2_last_rc, rc ? rc : (0xdead0200u | (j[16] & 0xffu)));
        return 0;
    }
    INVALIDATE(dst, 64u);
    INVALIDATE(dst + ((n - 2u) & ~63u), (((n - 2u) & 63u) == 63u) ? 128u : 64u);
    __asm__ volatile("dsb sy" ::: "memory");
    if (dst[0] != 0xffu || dst[1] != 0xd8u || dst[n - 2u] != 0xffu || dst[n - 1u] != 0xd9u) {
        STORE(s->j2_last_rc, 0xdead0103u);
        return 0;
    }
    if (i < LOG_FRAMES) {
        C3BFrame *row = &s->log.f[i];
        row->profile = qual | 0x800u; /* bit 11 marks JPEG_ENC (0x114) lane 1 */
        row->jpg_t0 = (U)t0;
        row->jpg_t1 = (U)t1;
        row->jpg_ticks = (U)(t1 - t0);
        row->jpg_rc = 0u;
        row->jpg_bytes = n;
        row->attempts = j[19];
        row->first_scale = j[20];
        row->first_bytes = j[21];
        row->final_scale = j[17];
    }
    s->prev_jpg2_scale = j[17];
    s->prev_jpg2_bytes = n;
    *bytes_out = n;
    return 1;
}

static int run_jpeg2_commit(struct state *s, const Command *c) {
    U n = c->n;
    if (!p16_owned(&s->parts[1]) || !owns_window(s, c->addr) || n < 600u || n > OUT_MAX) return 0;
    B *src = (B *)(uintptr_t)s->parts[1].base;
    B *dst = (B *)(uintptr_t)c->addr;
    /* Invalidate DMA-written staging buffer before CPU copy, then clean JQueue dst for SD DMA. */
    cache_op(src, (n + 63u) & ~63u, 1);
    MEMCPY(dst, src, n);
    cache_op(dst, (n + 63u) & ~63u, 0);
    if (dst[0] != 0xffu || dst[1] != 0xd8u || dst[n - 2u] != 0xffu || dst[n - 1u] != 0xd9u) return 0;
    if (c->gen < LOG_FRAMES) s->log.output[c->gen] = c->addr;
    STORE(s->jpg_done_idx, LOAD(s->jpg_done_idx) + 1u);
    return 1;
}

__attribute__((used,noinline)) void jpg2_worker(struct state *s, U event) {
    if (!s || !(event & 1u)) return;
    while (!LOAD(s->pipe_abort) && !LOAD(s->stream_done)) {
        spin_lock(&s->ctl_lock);
        pump_ctl(s);
        int take_tail = LOAD(s->has_cmd_tail) && !s->ctl.error;
        Command ct = take_tail ? s->cmd_tail : (Command){0};
        if (take_tail) STORE(s->has_cmd_tail, 0u);
        int take_j2 = !take_tail && LOAD(s->has_cmd_j2) && !s->ctl.error;
        Command c2 = take_j2 ? s->cmd_j2 : (Command){0};
        if (take_j2) STORE(s->has_cmd_j2, 0u);
        unlock(&s->ctl_lock);
        if (take_tail) {
            int ok = run_jpeg2_commit(s, &ct);
            spin_lock(&s->ctl_lock);
            complete_slot(&s->ctl, J2_COMMIT, ct.gen, 0u, ct.n, (u32)ok, ct.seq);
            if (ok && ct.seq < BURST_LIMIT && s->ctl.q.put == ct.seq + 1u) {
                const Ticket *x = &s->ctl.q.ticket[ct.seq & OUT_MASK];
                if (x->addr != ct.addr || x->length != ct.n || x->frame_gen != ct.gen) {
                    STORE(s->bad_window, 1u);
                    fail(&s->ctl, E_LEASE);
                } else {
                    s->sealed[ct.seq] = *x;
                }
            }
            if (!ok) {
                STORE(s->unsafe_engine, 1u);
                s->status = ST_JPEG_ERR;
                STORE(s->pipe_abort, 1u);
            }
            pump_ctl(s);
            unlock(&s->ctl_lock);
        } else if (take_j2) {
            U n = 0u;
            int ok = run_jpeg2_job(s, &c2, &n);
            spin_lock(&s->ctl_lock);
            complete_slot(&s->ctl, J2_DONE, c2.gen, c2.slot, n, (u32)ok, 0u);
            pump_ctl(s);
            unlock(&s->ctl_lock);
        } else {
            SLEEP(1u);
        }
    }
    STORE(s->jpg2_worker_done, 1u);
}

__attribute__((used,noinline)) void jpg2_entry(struct state *s) {
    if (s) { STORE(s->entered_jpg2, 1u); TASK_DISPATCH(s->task_jpg2); }
}

__attribute__((used,noinline)) void jpeg_worker(struct state *s,U event) {
    if (!s || !(event & 1u)) return;
    consume(s, START_J);
    STORE(s->jpg_worker_done, 1u);
}
__attribute__((used,noinline)) void sd_worker(struct state *s,U event) {
    if (!s || !(event & 1u)) return;
    consume(s, START_SD);
    STORE(s->sd_worker_done, 1u);
}

#include "preview/bridge.h"

static void fmt_batch_dir(char *path, unsigned batch_idx) {
    /* "A:\\Z30\\B000" .. "A:\\Z30\\B999" (clean empty FAT32 directory per burst!) */
    path[0] = 'A'; path[1] = ':'; path[2] = '\\';
    path[3] = 'Z'; path[4] = '3'; path[5] = '0'; path[6] = '\\';
    path[7] = 'B';
    path[8] = (char)('0' + (batch_idx / 100u) % 10u);
    path[9] = (char)('0' + (batch_idx / 10u) % 10u);
    path[10] = (char)('0' + (batch_idx % 10u));
    path[11] = '\0';
}

static void fmt_stream_jpg(char *path, unsigned batch_idx, unsigned frame_idx) {
    /* "A:\\Z30\\B000\\J0000.JPG" .. "A:\\Z30\\B999\\J0103.JPG" (all valid 8.3 FAT) */
    fmt_batch_dir(path, batch_idx);
    path[11] = '\\';
    path[12] = 'J';
    path[13] = (char)('0' + (frame_idx / 1000u) % 10u);
    path[14] = (char)('0' + (frame_idx / 100u) % 10u);
    path[15] = (char)('0' + (frame_idx / 10u) % 10u);
    path[16] = (char)('0' + (frame_idx % 10u));
    path[17] = '.'; path[18] = 'J'; path[19] = 'P'; path[20] = 'G'; path[21] = '\0';
}

static void fmt_batch_log_point(char *path, unsigned batch_idx, unsigned point) {
    /* "A:\\Z30\\B000\\C3B.BIN" (point=0) or "C3D..J.BIN" (point>=1) */
    fmt_batch_dir(path, batch_idx);
    path[11] = '\\';
    path[12] = 'C'; path[13] = '3';
    path[14] = point ? (char)('C' + point) : 'B';
    path[15] = '.'; path[16] = 'B'; path[17] = 'I'; path[18] = 'N'; path[19] = '\0';
}

static int find_free_batch_slot_from(unsigned start, unsigned *out_idx) {
    char logp[32];
    char jpgp[32];
    for (unsigned b = start; b < 1000u; b++) {
        fmt_batch_log_point(logp, b, 0u);
        if (exists_file(logp)) continue;
        fmt_stream_jpg(jpgp, b, 0u);
        if (exists_file(jpgp)) continue;
        fmt_stream_jpg(jpgp, b, 1u);
        if (exists_file(jpgp)) continue;
        *out_idx = b;
        return 1;
    }
    return 0;
}

static int find_free_batch_slot(unsigned *out_idx) {
    return find_free_batch_slot_from(0u, out_idx);
}

static int write_direct_file(struct state *s, const char *path, B *buf, U len,
                             int clean_cache, U *open_t, U *write_t, U *close_t, U *rc_out) {
    if (!close_fd(s)) { *rc_out = 0xdead0010u; return 0; }
    U to0 = ticks32();
    int32_t fd = OPEN(path, 0x101u, 0u);
    *open_t = ticks32() - to0;
    if (fd < 0) { *rc_out = (U)fd; return 0; }
    s->fd = fd;

    if (clean_cache) cache_op(buf, len, 0);
    U tw0 = ticks32();
    U off = 0u;
    while (off < len) {
        U got = 0u;
        U rc = WRITE(fd, buf + off, len - off, &got);
        if (rc != 0u || !got || got > len - off || (got<len-off && (got&63u))) {
            *write_t = ticks32() - tw0;
            *rc_out = rc ? rc : 0xdead0011u;
            close_fd(s);
            return 0;
        }
        off += got;
    }
    *write_t = ticks32() - tw0;

    U tc0 = ticks32();
    U cl = CLOSE(fd);
    *close_t = ticks32() - tc0;
    s->fd = -1;
    if (cl != 0u) { *rc_out = cl; return 0; }
    *rc_out = 0u;
    return 1;
}

/* C3D/E/F/G/H: distinct, independently closed snapshots; C3B: final. */
static int snapshot(struct state *s, unsigned batch_idx, unsigned point) {
    C3BLog *L = &s->log;
    record_witness(s);
    view_record(s);
    L->magic = 0x31423343u; /* 'C3B1' */
    L->version = 29u;
    struct twof_ctrl *f = &s->twof;
    U *d = L->diag;
    d[0] = point;
    d[23] = f->a_tg_mask; d[24] = f->a_tg_ctrl_mask;
    for (unsigned i = 0u; i < 2u; i++) {
        d[25 + i] = f->a_tg_cycles[i]; d[27 + i] = f->a_tg_period[i]; d[29 + i] = f->a_tg_ctrl[i];
    }
    d[31] = f->queued; d[32] = f->notified; d[33] = f->end_mask;
    d[34] = ticks32(); d[35] = *ADDR_EVF_Q0; d[36] = *ADDR_SW_Q0;
    d[37] = *ADDR_HW_BUSY0; d[38] = *ADDR_MIPU0_BUSY;
    d[39] = LOAD(s->hook_d_count); d[40] = LOAD(s->hook_d_recfg_wait);
    d[41] = LOAD(s->hook_d_recfg_done); d[42] = s->trace.dropped;
    d[43] = (U)PERIOD_TICKS; d[44] = EDGE_TOLERANCE;
    for (unsigned i = 0u; i < 8u; i++) L->evf_timeline[i] = LOAD(s->evf_ticks[i]);
    d[45] = (U)f->t_tg1; d[46] = f->reserved;
    d[47] = (d[47] & 255u) | (LOAD(s->evf_valid) << 8) | (LOAD(s->evf_peak) << 16) |
            (LOAD(s->evf_reinit_frames) << 24);
    /* Never use post-stop evidence to authorize another submission. */
    if (f->stage == TWOF_FAIL_TIMING) {
        U fi = f->failed_index;
        U slot = fi % RAW_COUNT;
        if (fi < LOG_FRAMES && f->frames[slot].edge)
            L->end_probe[fi] = (U)burst_find_end(s, slot, f->frames[slot].edge + PERIOD_TICKS);
    }
    struct NativeTail *t=&s->native;
    U *nt=L->cross[8];
    nt[0]=(U)LOAD(t->off); nt[1]=(U)LOAD(t->policy); nt[2]=(U)LOAD(t->request);
    nt[3]=t->count; nt[4]=t->generation; nt[5]=t->req_count;
    nt[6]=t->stop_lr; nt[7]=f->stop_deferred;
    nt=L->cross[9];
    nt[0]=t->mask_before; nt[1]=t->mask_after; nt[2]=t->ack_raw;
    nt[3]=LOAD(t->m_enter); nt[4]=LOAD(t->m_rc); nt[5]=LOAD(t->writer_rc);
    nt[6]=s->log.writer_ready; nt[7]=LOAD(t->errors);
    nt=L->cross[10];
    nt[0]=t->first_error_site;nt[1]=t->first_error_tick;nt[2]=t->first_error_bits;
    nt[3]=t->first_error_aux;nt[4]=t->dispatcher;nt[5]=t->aux;nt[6]=t->camera_phase;
    nt[7]=s->log.template_ready;
    L->cross[4][0]=LOAD(s->early_evf);
    L->cross[4][1]=word(0xc236bb98u,0);
    L->cross[4][2]=word(0xc236c488u,0);
    L->cross[4][3]=word(0xc236bc98u,0);
    L->queue[0] = s->ctl.q.base[0]; L->queue[1] = s->ctl.q.base[1];
    L->queue[2] = s->ctl.q.span;    L->queue[3] = s->ctl.q.high;
    L->queue[4] = s->ctl.q.put;     L->queue[5] = s->ctl.q.pop;
    L->queue[6] = s->ctl.q.used;    L->queue[7] = s->quarantine;
    L->sus.sustain_magic = 0x53555331u;
    L->sus.frames_admitted = s->ctl.a;
    L->sus.frames_visible = s->ctl.visible;
    L->sus.frames_mipu = s->ctl.m;
    L->sus.frames_retired = s->ctl.r;
    L->sus.frames_jpg = s->ctl.j;
    L->sus.frames_sd = s->ctl.w;
    L->sus.ctl_mode = s->ctl.mode;
    L->sus.ctl_stop = s->ctl.stop;
    L->sus.ctl_error = s->ctl.error;
    L->sus.max_raw_depth = s->ctl.maxraw;
    L->sus.max_yc_depth = s->ctl.maxyc;
    L->sus.max_jpg_depth = s->ctl.maxjpeg;
    L->sus.rate_switch_gen = s->rate_switch_gen;
    L->sus.tg_target_lines = LOAD(s->tg_target_lines);
    L->sus.fifo_wraps = s->ctl.q.switches;
    L->build = BUILD;
    L->status = s->status;
    L->frames_target = f->target_count;
    L->hook_d_rebuilt = LOAD(s->hook_d_rebuilt);
    L->hook_d_recfg_ret = LOAD(s->hook_d_recfg_ret);
    L->batch_idx = batch_idx;
    L->crc = ~crc32_step(~0u, (const B *)L, sizeof(C3BLog) - 4u);

    B *dma = (B *)(((U)(uintptr_t)s->io_buf + 63u) & ~63u);
    MEMCPY(dma, L, sizeof(C3BLog));
    U t0, t1, t2, rc;
    char path[32];
    fmt_batch_log_point(path, batch_idx, point);
    return write_direct_file(s, path, dma, sizeof(C3BLog), 1, &t0, &t1, &t2, &rc);
}

/* Independent 128-byte records. Sole SD owner writes points 1/2 only
 * after image close. The main owner writes point 3 after the workers join.
 * Never use a checkpoint to grant permission to reuse a buffer. */
static int progress_record(struct state *s,U batch,U point) {
    U *a=(U *)(uintptr_t)(((U)(uintptr_t)s->io_buf + 63u)&~63u);
    char path[32];
    fmt_batch_log_point(path,batch,point);
    if (exists_file(path)) return 0;
    memset(a,0,128u);
    a[0]=0x31503243u; a[1]=BUILD; a[2]=batch; a[3]=point;
    spin_lock(&s->ctl_lock);
    a[4]=ticks32(); a[5]=(U)s->twof.t_tg1;
    a[6]=s->ctl.a; a[7]=s->ctl.visible; a[8]=s->ctl.m; a[9]=s->ctl.r;
    a[10]=s->ctl.j; a[11]=s->log.frames_done; a[12]=s->ctl.error;
    a[13]=s->ctl.mode; a[14]=s->ctl.q.used; a[15]=s->ctl.q.high;
    unlock(&s->ctl_lock);
    a[16]=LOAD(s->twof.irq96_b30_cnt); a[17]=LOAD(s->twof.queued);
    a[18]=LOAD(s->twof.notified); a[19]=LOAD(s->twof.stage);
    a[20]=LOAD(s->log.diag[2]); a[21]=LOAD(s->log.diag[3]);
    a[22]=LOAD(s->log.diag[21]); a[23]=LOAD(s->log.diag[22]);
    a[24]=LOAD(s->log.proof.stop_request); a[25]=LOAD(s->log.proof.stop_ack);
    a[26]=LOAD(s->off_done); a[27]=LOAD(s->returned);
    a[28]=LOAD(s->evf_valid); a[29]=LOAD(s->writer_seen); a[30]=LOAD(s->status);
    a[31]=~crc32_step(~0u,(const B*)a,124u);
    U o,w,c,rc;
    return write_direct_file(s,path,(B*)a,128u,1,&o,&w,&c,&rc);
}

/* Extended 128-byte handoff/EVF checkpoint ('C2P2') for C3G/C3H/C3I.
 * Survives hard hangs where C3B000.BIN is never written. */
static int progress_evf(struct state *s, U batch, U point) {
    U *a=(U *)(uintptr_t)(((U)(uintptr_t)s->io_buf + 63u)&~63u);
    char path[32];
    fmt_batch_log_point(path, batch, point);
    if (exists_file(path)) return 0;
    memset(a,0,128u);
    a[0]=0x32503243u; a[1]=BUILD; a[2]=batch; a[3]=point; /* 'C2P2' */
    spin_lock(&s->ctl_lock);
    a[4]=ticks32(); a[5]=(U)s->twof.t_tg1;
    a[6]=s->ctl.a; a[7]=s->ctl.j; a[8]=s->log.frames_done;
    unlock(&s->ctl_lock);
    a[9]=LOAD(s->returned);
    a[10]=LOAD(s->oem_m_done);
    a[11]=LOAD(s->writer_seen);
    a[12]=LOAD(s->evf_valid);
    a[13]=LOAD(s->hook_d_count);
    a[14]=*ADDR_EVF_Q0;
    a[15]=*ADDR_SW_Q0;
    a[16]=*ADDR_HW_BUSY0;
    a[17]=*ADDR_MIPU0_BUSY;
    a[18]=word(0xc236bb98u,0);
    a[19]=word(0xc236c488u,0);
    a[20]=LOAD(s->early_evf);
    a[21]=LOAD(s->evf_wait_enter);
    a[22]=LOAD(s->evf_wait_exit);
    a[23]=LOAD(s->evf_wait_rc);
    a[24]=LOAD(s->evf_resume_enter);
    a[25]=LOAD(s->evf_resume_exit);
    a[26]=LOAD(s->evf_resume_ret);
    a[27]=LOAD(s->evf_cfg_cnt);
    a[28]=LOAD(s->native.errors);
    a[29]=LOAD(s->native.first_error_bits);
    U p16r=REMAIN(16u,0u);
    a[30]=((p16r & 0xffffu) << 16) | ((s->quarantine & 0xffu) << 8) | (s->status & 0xffu);
    a[31]=~crc32_step(~0u,(const B*)a,124u);
    U o,w,c,rc;
    return write_direct_file(s,path,(B*)a,128u,1,&o,&w,&c,&rc);
}

static int progress_probe(struct state *s, U batch, U point) {
    U *a=(U *)(uintptr_t)(((U)(uintptr_t)s->io_buf + 63u)&~63u);
    char path[32];
    fmt_batch_log_point(path, batch, point); /* point 7 -> 'J' */
    if (exists_file(path)) return 0;
    memset(a,0,128u);
    a[0]=0x33503243u; a[1]=BUILD; a[2]=batch; a[3]=point; /* 'C2P3' */
    a[4]=ticks32(); a[5]=(U)s->twof.t_tg1;
    a[6]=LOAD(s->cb_cnt);
    a[7]=LOAD(s->cb_frame_cnt);
    a[8]=LOAD(s->cb_80x_cnt);
    a[9]=LOAD(s->cb_last_r0);
    a[10]=LOAD(s->cb_last_r1);
    a[11]=LOAD(s->cb_first_tick);
    a[12]=LOAD(s->de2a_cnt);
    a[13]=LOAD(s->de2a_last_tick);
    a[14]=LOAD(s->de2a_info);
    a[15]=LOAD(s->de2a_r6_64);
    a[16]=LOAD(s->de2a_r6_270);
    a[17]=LOAD(s->hook_d_count);
    a[18]=LOAD(s->evf_valid);
    a[19]=*ADDR_EVF_Q0;
    a[20]=*ADDR_SW_Q0;
    a[21]=*ADDR_HW_BUSY0;
    a[22]=*ADDR_MIPU0_BUSY;
    a[23]=LOAD(s->evf_ticks[4]);
    a[24]=LOAD(s->evf_ticks[5]);
    a[25]=LOAD(s->evf_ticks[6]);
    a[26]=LOAD(s->evf_ticks[7]);
    a[27]=word(0xc18a6380u,0);
    a[28]=word(0xc18a637cu,0);
    a[29]=octet(0xc18a6300u);
    a[30]=LOAD(s->status) | ((LOAD(s->quarantine) & 0xffu) << 8);
    a[31]=~crc32_step(~0u,(const B*)a,124u);
    U o,w,c,rc;
    return write_direct_file(s,path,(B*)a,128u,1,&o,&w,&c,&rc);
}

static int export_c3b_log(struct state *s, unsigned batch) {
    return snapshot(s, batch, 0u);
}

static void menu_action(struct state *s, U row, volatile U *active_slot);

static int run_sd_write(struct state *s, const Command *c, unsigned batch_idx) {
    U i = c->gen, seq = c->seq;
    if (LOAD(s->returned) && (!LOAD(s->writer_seen) || LOAD(s->native.writer_rc) || !software_idle())) return 0;
    U n = c->n;
    char jpath[32];
    fmt_stream_jpg(jpath, batch_idx, i);
    /* Ticket remains owned until FILE_CLOSED. Only read it under lock. */
    spin_lock(&s->ctl_lock);
    const Ticket *file = jq_front(&s->ctl.q, seq);
    /* After a bad image, the live FIFO stays pinned at the hole.
     * Only the joined, read-only scan may visit subsequent tickets. */
    if (!file && LOAD(s->stream_done) && LOAD(s->sd_worker_done) &&
        LOAD(s->jpg_worker_done) && seq>s->ctl.q.pop && seq<s->ctl.q.put)
        file=&s->ctl.q.ticket[seq&OUT_MASK];
    int valid = file && i<BURST_LIMIT && seq<BURST_LIMIT &&
                file->length == n && file->addr == c->addr && file->frame_gen == i &&
                s->sealed[seq].addr==c->addr && s->sealed[seq].length==n &&
                s->sealed[seq].debit==file->debit && s->sealed[seq].frame_gen==i;
    unlock(&s->ctl_lock);
    if (!valid || !owns_window(s, c->addr) || s->log.proof.closed[i]) {
        s->quarantine = 1u;
        s->log.err_detail = 0x53000000u | (i & 0xffffffu);
        return 0;
    }
    B *dst = (B *)(uintptr_t)c->addr;
    U o_t = 0u, w_t = 0u, c_t = 0u, rc = 0u;
    if (!seq) s->log.proof.first_sd = ticks32();
    if (i < LOG_FRAMES) s->log.sd_begin[i] = ticks32();
    int ok = write_direct_file(s, jpath, dst, n, 0, &o_t, &w_t, &c_t, &rc);
    if (i < LOG_FRAMES) {
        s->log.f[i].sd_open_ticks = o_t;
        s->log.f[i].sd_write_ticks = w_t;
        s->log.f[i].sd_close_ticks = c_t;
        s->log.f[i].sd_rc = rc;
        s->log.sd_end[i] = ticks32();
    }
    if (!ok) {
        s->quarantine = 1u;
        s->log.err_detail = (i << 16) | 2u;
        return 0;
    }
    if (!LOAD(s->returned)) s->log.cross[7][3]=ticks32();
    s->log.proof.size[i] = n;
    s->log.proof.closed[i] = ticks32();
    s->log.proof.last_sd = s->log.proof.closed[i];
    s->log.total_jpg_bytes += n;
    ++s->log.frames_done;
    if ((LOAD(s->test_flags) & TF_DEBUG_CKPT) &&
        (seq==0u || seq==7u) && !LOAD(s->returned) && !LOAD(s->stream_capture_done)) {
        if (!progress_record(s,batch_idx,seq?2u:1u)) {
            s->log.err_detail=0x53010000u|seq;
            return 0;
        }
    }
    return 1;
}

/* Called only after the last bank, both codecs and the SD writer are
 * quiescent. Keep only unfinished RAW and two privately leased Y/C slots. OEM can now finish Frame A and resume its own EVF. */
static __attribute__((noinline)) int release_foreground_core(struct state *s, int allow_mid) {
    U rf_why = 0u;
    for (U n=0; n<100u && !LOAD(s->off_done); ++n) SLEEP(1u);
    if (!LOAD(s->stream_capture_done) || LOAD(s->twof.armed) ||
        (!allow_mid && s->ctl.mode!=WAIT_ACK) ||
        (!allow_mid && s->ctl.active) || s->ctl.error || !s->ctl.stop ||
        s->ctl.a!=s->twof.notified ||
        !s->ctl.a || s->ctl.a>BURST_LIMIT || s->ctl.r>s->ctl.a ||
        s->ctl.a-s->ctl.r>RAW_LIMIT || s->ctl.q.put!=s->ctl.j ||
        s->ctl.q.pop!=s->ctl.w || s->ctl.w!=s->log.frames_done ||
        !s->yc_ring[0] || !s->yc_ring[1] || s->yc_ring[0]==s->yc_ring[1]) { rf_why = 1u; goto rf_fail; }
    if (s->ctl.r!=s->ctl.m || s->ctl.j!=s->ctl.m || s->twof.allocation_ambiguous ||
        LOAD(s->unsafe_engine) || s->quarantine || s->bad_window || s->fd>=0 ||
        s->yc_ring[2] || s->yc_ring[3]) { rf_why = 2u; goto rf_fail; }
    {
        U busy_raw = 0u;
        for (U i = 0u; i < RAW_COUNT; i++) {
            U st = s->ctl.raw_state[i];
            if (st == RSLOT_FREE) {
                if (s->ctl.raw[i]) { rf_why = 3u; goto rf_fail; }
            } else if (st == RSLOT_READY) {
                U g = s->ctl.raw_gen[i];
                if (s->ctl.raw[i] != g + 1u || g >= s->ctl.a || !s->raw_pool_h[i] ||
                    s->frame_gen[i] != g || !s->frame_ended[i]) { rf_why = 3u; goto rf_fail; }
                busy_raw++;
            } else { rf_why = 3u; goto rf_fail; }
        }
        if (busy_raw != s->ctl.a - s->ctl.r) { rf_why = 3u; goto rf_fail; }
    }
    for (U i = 0u; i < YC_COUNT; i++) if (s->ctl.yc[i] || s->ctl.yc_state[i] != YSLOT_FREE) { rf_why = 4u; goto rf_fail; }
    for (U n=0; n<200u && s->ctl.q.pending; ++n) SLEEP(2u);
    /* Because after_tg_off() is non-blocking, on long bursts (e.g. 33F/60F) OEM
     * may already have restarted EVF_Q0 before c30_worker finishes its Q0 pass. */
    if (LOAD(s->off_done)!=1u || LOAD(s->early_evf) || !s->log.proof.g0_ok ||
        s->ctl.visible!=s->ctl.a || s->ctl.r!=s->ctl.m || s->ctl.m!=s->ctl.j ||
        s->ctl.q.pending || !p16_owned(&s->parts[0])) { rf_why = 5u; goto rf_fail; }
    /* Bounded wait for any transient engine job started during view_disarm / handoff. */
    for (U n=0; n<200u; ++n) {
        if (!*ADDR_EVF_Q0) {
            if (!*ADDR_HW_BUSY0 && !*ADDR_HW_BUSY1 && !*ADDR_MIPU0_BUSY) break;
        } else {
            if (!*ADDR_HW_BUSY1 && !word(0xc236c488u,0)) break;
        }
        SLEEP(2u);
    }
    if (!*ADDR_EVF_Q0) {
        if (*ADDR_HW_BUSY0 || *ADDR_HW_BUSY1 || *ADDR_MIPU0_BUSY) { rf_why = 6u; goto rf_fail; }
    } else {
        if (*ADDR_HW_BUSY1 || word(0xc236c488u,0)) { rf_why = 7u; goto rf_fail; }
    }
    for (U i=0;i<RAW_COUNT;i++) {
        if (s->ctl.raw[i]) continue;
        U h=s->raw_pool_h[i];
        if (h) RAW_FREE(h);
        s->raw_pool_h[i]=s->raw_pool_bk[i]=0u;
    }
    if (s->ctl.m==s->ctl.a) release_yc_ring(s);
    for (U k = 0u; k < 400u; ++k) {
        s->log.cross[2][0]=REMAIN(0u,0u);
        s->log.cross[2][1]=REMAIN(8u,0u);
        s->log.cross[2][2]=REMAIN(9u,0u);
        s->log.cross[2][3]=REMAIN(16u,0u);
        if (s->log.cross[2][0]>=6u && s->log.cross[2][1]>=2u &&
            s->log.cross[2][2]>=2u && s->log.cross[2][3]>=8u) break;
        SLEEP(2u);
    }
    if (s->log.cross[2][0]<6u || s->log.cross[2][1]<2u ||
        s->log.cross[2][2]<2u || s->log.cross[2][3]<8u) return 0;
    s->log.cross[0][3]=ticks32();
    s->log.cross[0][4]=s->ctl.m;
    s->log.cross[0][5]=s->ctl.w;
    STORE(s->evf_ticks[3], LOAD(s->evf_cfg_cnt));
    if (!(LOAD(s->test_flags) & TF_KEEP_OBS) && !*ADDR_EVF_Q0) {
        STORE(s->evf_wait_enter, 0u);
        STORE(s->evf_wait_exit, 0u);
        STORE(s->evf_wait_rc, 0u);
        STORE(s->evf_resume_enter, 0u);
        STORE(s->evf_resume_exit, 0u);
        STORE(s->evf_resume_ret, 0u);
        STORE(s->evf_cfg_cnt, 0u);
        STORE(s->evf_cfg_tick, 0u);
    }
    if (!LOAD(s->p_tpl_ready)) STORE(s->source_gate,SRC_FALLBACK);
    STORE(s->evf_reinit_frames,1u);
    s->status=ST_FLUSHING;
    STORE(s->returned,1u);
    return 1;
rf_fail:
    {
        U *tw_rf = (U *)(uintptr_t)(s->view.tone + 0x158u);
        tw_rf[0] = rf_why;
        tw_rf[1] = *ADDR_EVF_Q0;
        tw_rf[2] = *ADDR_HW_BUSY0;
        tw_rf[3] = *ADDR_HW_BUSY1;
        tw_rf[4] = *ADDR_MIPU0_BUSY;
        tw_rf[5] = word(0xc236c488u,0);
        tw_rf[6] = LOAD(s->off_done);
        tw_rf[7] = LOAD(s->early_evf) | (s->ctl.q.pending << 8) | ((allow_mid ? 1u : 0u) << 16);
    }
    return 0;
}

static int give_camera_back_core(struct state *s, int allow_mid) {
    /* Disarm LCD bank 1 and release extra FAST YC slots [2..3] before OEM handoff. */
    while (LOAD(s->view_busy)) SLEEP(1u);
    view_disarm(s);
    shrink_yc_ring_for_handoff(s);
    if (!release_foreground_core(s, allow_mid)) return 0;
    /* No stock/patch overlap before the writer. If RAW remains, wait
     * for positive live-view evidence (or clean Menu/Playback UI idle) before SUSTAIN. */
    for (U n=0;n<4000u;n++) {
        if (LOAD(s->oem_m_done)==2u ||
            (LOAD(s->writer_seen) && LOAD(s->native.writer_rc))) return 0;
        if (LOAD(s->writer_seen) && software_idle()) {
            s->log.idle_ready=ticks32();
            if ((LOAD(s->test_flags) & TF_DEBUG_CKPT) && !progress_evf(s,s->batch,4u)) {
                s->sd_fault=1u; s->status=ST_IO; return 0;
            }
            if (LOAD(s->new_photo)) return 0;
            if(s->ctl.m==s->ctl.a) return 1;
            /* Wait up to 600*2ms (~1.2s) for OEM EVF update or clean Menu/Playback UI idle. */
            for(U k=0;k<600u;k++) {
                if(LOAD(s->new_photo) || LOAD(s->native.errors) || LOAD(s->oem_m_done)==2u) return 0;
                if((stock_live(s) || (stock_live_post(s) && non_lv_ui_idle())) &&
                   !*ADDR_HW_BUSY1 && !word(0xc236c488u,0)) {
                    if(!LOAD(s->p_tpl_ready) || !s->m_clone) {s->status=ST_META_ERR;return 0;}
                    s->log.cross[25][1]=LOAD(s->evf_valid);
                    return 1;
                }
                SLEEP(2u);
            }
            s->status=!LOAD(s->oem_m_done) ? ST_OEM_ERR :
                (LOAD(s->evf_valid)<2u || !*ADDR_EVF_Q0) ? ST_DISPLAY_WAIT : ST_EVF_BUSY;
            return 0;
        }
        SLEEP(2u);
    }
    return 0;
}

static int give_camera_back(struct state *s) {
    return give_camera_back_core(s, 0);
}

static U display_receipt(struct state *s) {
    for (U n=0;n<600u;n++) {
        if (LOAD(s->new_photo) || LOAD(s->native.errors) || LOAD(s->oem_m_done)==2u) return ST_OEM_ERR;
        if (LOAD(s->oem_m_done)==1u &&
            ((LOAD(s->evf_valid)>=2u && *ADDR_EVF_Q0) || non_lv_ui_idle())) return ST_SAVED;
        SLEEP(2u);
    }
    return !LOAD(s->oem_m_done) ? ST_OEM_ERR : ST_DISPLAY_WAIT;
}

/* Recovery runs on the main worker after both consumers have joined.
 * Only the already-published FIFO prefix is eligible; never encode here.
 * No recovery write before handoff, no resubmission after an SD error. */
enum { REC_NONE, REC_DONE, REC_STORAGE, REC_UNOWNED, REC_NO_WRITER,
       REC_CONFLICT, REC_BAD_JPEG, REC_IO, REC_OFF, REC_UNJOINED };
static __attribute__((noinline)) U rescue_jpegs(struct state *s) {
    Control *c=&s->ctl;
    JQueue *q=&c->q;
    if (!LOAD(s->sd_worker_done) || !LOAD(s->jpg_worker_done) ||
        !LOAD(s->stream_done) || !LOAD(s->stream_capture_done) || LOAD(s->twof.armed)) return REC_UNJOINED;
    if (s->sd_fault || s->fd>=0 || c->error==E_WRITE || s->status==ST_IO) return REC_STORAGE;
    if (s->bad_window || s->quarantine || !p16_owned(&s->parts[0]) ||
        s->parts[1].h || q->base[0]!=s->parts[0].base || q->base[1] ||
        q->span!=OUT_BYTES || q->span!=s->parts[0].span ||
        q->used>q->span || q->pop!=c->w || q->put!=c->j || c->w!=s->log.frames_done ||
        c->w>c->j || c->j>BURST_LIMIT || c->j>LOAD(s->jpg_done_idx)) return REC_UNOWNED;
    if (!LOAD(s->returned) || LOAD(s->off_done)!=1u) return REC_OFF;
    if (!LOAD(s->writer_seen) || LOAD(s->native.writer_rc)) return REC_NO_WRITER;
    U hole=0;
    for (U seq=c->w;seq<c->j;seq++) {
        /* If a follow-on OEM shot fired while the shutter was still held,
         * wait until the camera returns idle rather than dropping sealed JPEGs. */
        if (LOAD(s->new_photo) || !software_idle()) {
            U idle_ok = 0u;
            for (U wt=0u; wt<1600u; wt++) {
                if (LOAD(s->native.errors)) return REC_CONFLICT;
                if (software_idle()) { idle_ok = 1u; break; }
                SLEEP(5u);
            }
            if (!idle_ok) return REC_CONFLICT;
        }
        const Ticket *x=&q->ticket[seq&OUT_MASK];
        U g = x->frame_gen;
        if (g>=BURST_LIMIT || s->sealed[seq].addr!=x->addr || s->sealed[seq].length!=x->length ||
            s->sealed[seq].debit!=x->debit || s->sealed[seq].frame_gen!=g ||
            !owns_window(s,x->addr) || x->length<600u || x->length>OUT_MAX ||
            x->debit<x->length || x->debit>q->used || (x->debit&511u) ||
            s->log.proof.size[g] || s->log.proof.closed[g]) return REC_UNOWNED;
        B *data=(B *)(uintptr_t)x->addr;
        U n=x->length;
        INVALIDATE(data,64u);
        INVALIDATE(data+((n-2u)&~63u),((n-2u)&63u)==63u ? 128u:64u);
        __asm__ volatile("dsb sy" ::: "memory");
        if (data[0]!=0xffu || data[1]!=0xd8u || data[n-2]!=0xffu || data[n-1]!=0xd9u)
        {
            s->log.cross[7][g/32u]|=1u<<(g%32u);
            hole=1u;
            continue;
        }
        Command cmd={START_SD,g,0,x->addr,n,seq};
        if (!run_sd_write(s,&cmd,s->batch)) { STORE(s->sd_fault,1u); return REC_IO; }
        if (!hole && !jq_retire(q,seq,n,1)) return REC_UNOWNED;
        ++c->w;
    }
    return hole ? REC_BAD_JPEG : REC_DONE;
}

/* Only worker-owned, unprogrammed spares. A failed or submitted bank
 * stays pinned; not even the frame-A copy is released on this path. */
static void free_unissued_spares(struct state *s) {
    struct twof_ctrl *f=&s->twof;
    if (!LOAD(s->stream_capture_done) || f->armed || f->allocation_ambiguous ||
        f->queued>=RAW_COUNT || LOAD(s->unsafe_engine)) return;
    for (U k=1u;k<RAW_COUNT;k++) {
        struct capture_frame *p=&f->frames[k];
        U h=s->raw_pool_h[k];
        if (k<f->queued || k<=f->active_index || p->submitted || !h ||
            h!=p->handle || p->backing!=s->raw_pool_bk[k] || !raw_layout(h) ||
            word(h,0x34)!=p->backing || s->ctl.raw[k]) continue;
        RAW_FREE(h); s->raw_pool_h[k]=s->raw_pool_bk[k]=0u;
        p->handle=p->backing=0u;
    }
}
static void observe_failed_return(struct state *s) {
    if (!LOAD(s->worker_owns_raw) || LOAD(s->returned) ||
        !LOAD(s->stream_capture_done) || LOAD(s->twof.armed) || LOAD(s->off_done)!=1u ||
        LOAD(s->unsafe_engine) || s->sd_fault || s->fd>=0 || s->bad_window ||
        *ADDR_HW_BUSY0 || *ADDR_HW_BUSY1 || *ADDR_MIPU0_BUSY || s->ctl.active ||
        LOAD(s->source_gate)==SRC_BUSY) return;
    free_unissued_spares(s);
    release_yc_ring(s);
    if (!s->ctl.q.pending && s->ctl.q.put==s->ctl.q.pop) release_p16_slots(s);
    s->log.cross[2][0]=REMAIN(0u,0u);
    s->log.cross[2][1]=REMAIN(8u,0u);
    s->log.cross[2][2]=REMAIN(9u,0u);
    s->log.cross[2][3]=REMAIN(16u,0u);
    s->log.cross[0][3]=ticks32();
    s->log.cross[0][4]=s->ctl.m; s->log.cross[0][5]=s->ctl.w;
    STORE(s->writer_seen,0u);
    STORE(s->evf_reinit_frames,1u);
    STORE(s->returned,1u);
    for (U i=0;i<400u;i++) {
        if (LOAD(s->new_photo) || (LOAD(s->writer_seen) && LOAD(s->evf_valid)>=2u && software_idle())) break;
        SLEEP(5u);
    }
}
static void recover_published(struct state *s) {
    U *v=s->log.cross[5];
    v[0]=s->ctl.j;v[1]=s->ctl.w;v[2]=s->status;v[3]=s->log.err_detail;v[7]=s->ctl.q.used;
    if (v[0]<=v[1] || s->sd_fault || s->fd>=0) { if (s->sd_fault) v[4]=REC_STORAGE; return; }
    if (!LOAD(s->returned) && s->allow_bg && s->twof.b_submitted) {
        /* Early stop: keep suspect DMA leases isolated. Let the stock
         * camera finish Frame A before attempting any further file IO. */
        for (U k=0;k<100u && !LOAD(s->off_done);++k) SLEEP(1u);
        for (U k=0;k<200u && LOAD(s->off_done)==1u && !LOAD(s->unsafe_engine) &&
             (*ADDR_HW_BUSY0 || *ADDR_HW_BUSY1 || *ADDR_MIPU0_BUSY);++k) SLEEP(2u);
        if (LOAD(s->off_done)==1u && !*ADDR_HW_BUSY0 && !*ADDR_HW_BUSY1 &&
            !*ADDR_MIPU0_BUSY && !LOAD(s->unsafe_engine)) {
            release_yc_ring(s);
            if (s->log.proof.g0_ok) release_raw_ring(s);
            STORE(s->writer_seen,0u);
            s->log.cross[0][3]=ticks32();
            s->log.cross[0][4]=s->ctl.m;
            s->log.cross[0][5]=s->ctl.w;
            STORE(s->evf_reinit_frames,1u);
            STORE(s->returned,1u);
            for (U k=0;k<600u && !LOAD(s->new_photo);++k) {
                if (LOAD(s->writer_seen) && software_idle()) break;
                SLEEP(5u);
            }
        }
    }
    v[4]=rescue_jpegs(s);
    s->log.cross[7][4]=s->ctl.q.pop;
    v[5]=s->ctl.w-v[1]; v[6]=ticks32(); v[7]=s->ctl.q.used;
    if (v[5]) {
        U64 finish=cntpct();
        s->log.sd_t1_lo=(U)finish; s->log.sd_t1_hi=(U)(finish>>32);
    }
}

/* Proven c20_cache_fix (0x261225c1) / c20_sustain (0x261225d1) sequence,
 * executed ONLY after all encoded JPEGs are flushed, all pools are returned,
 * and 0x1009df20 is unhooked (clean stock dual-entry path). */
static void recover_evf_clean(struct state *s) {
    /* CRITICAL: NEVER call EVF_CFG / EVF_RESUME when user is in Menu or Playback
     * (ui == 4, cam_ph == 0x01, EVF_Q0 == 0) — calling EVF_CFG outside Live View
     * deadlocks Nikon's display/ISP state machine and triggers watchdog reboot! */
    if (!in_live_view()) return;
    if (!s || !LOAD(s->returned) || !s->log.proof.g0_ok ||
        LOAD(s->oem_m_done)!=1u || !LOAD(s->writer_seen) ||
        LOAD(s->native.writer_rc) || LOAD(s->native.errors) ||
        !software_idle() || *ADDR_EVF_Q0 ||
        *ADDR_HW_BUSY0 || *ADDR_HW_BUSY1 || *ADDR_MIPU0_BUSY ||
        word(0xc236bb98u,0) || word(0xc236c488u,0) ||
        s->parts[0].h || s->parts[1].h || s->yc_ring[0] || s->yc_ring[1] ||
        s->yc_ring[2] || s->yc_ring[3] ||
        s->m_clone || LOAD(s->unsafe_engine) || s->sd_fault || s->fd>=0) return;
    if (LOAD(s->new_photo)) {
        U idle_ok = 0u;
        for (U wt=0u; wt<600u; wt++) {
            if (LOAD(s->native.errors)) return;
            if (software_idle() && !*ADDR_HW_BUSY0 && !*ADDR_HW_BUSY1 && !*ADDR_MIPU0_BUSY &&
                !word(0xc236bb98u,0) && !word(0xc236c488u,0)) { idle_ok = 1u; break; }
            SLEEP(5u);
        }
        if (!idle_ok || *ADDR_EVF_Q0) return;
    }
    void *saved_cb  = *ADDR_EVF_CB  ? (void *)(uintptr_t)*ADDR_EVF_CB  : ADDR_EVF_DFT_CB;
    void *saved_cfg = *ADDR_EVF_CFG ? (void *)(uintptr_t)*ADDR_EVF_CFG : ADDR_EVF_DFT_CFG;
    STORE(s->cb_cnt, 0u); STORE(s->cb_frame_cnt, 0u); STORE(s->cb_80x_cnt, 0u);
    STORE(s->cb_last_r0, 0u); STORE(s->cb_last_r1, 0u); STORE(s->cb_first_tick, 0u);
    STORE(s->de2a_cnt, 0u); STORE(s->de2a_last_tick, 0u); STORE(s->de2a_info, 0u);
    STORE(s->de2a_r6_64, 0u); STORE(s->de2a_r6_270, 0u);
    U rt0 = ticks32();
    STORE(s->evf_ticks[4], 1u);
    U cfg = 0u, ready = 1u, res = 0xffu;
    if (!(LOAD(s->test_flags) & TF_NO_CFG_IN_RECOVER)) {
        *ADDR_SW_Q0 = 0u;
        STORE(s->evf_ticks[0], rt0);
        cfg = EVF_CFG(0u, saved_cfg, saved_cb);
        STORE(s->evf_ticks[1], ticks32());
        STORE(s->evf_ticks[5], cfg);
        STORE(s->evf_ticks[4], 3u);
        for (U k=0u; k<50u && !*ADDR_SW_Q0; ++k) SLEEP(1u);
        ready = *ADDR_SW_Q0;
    } else {
        ready = *ADDR_SW_Q0;
    }
    if (ready) STORE(s->evf_ticks[4], 7u);
    if (!cfg && ready) {
        STORE(s->evf_reinit_frames, 1u);
        res = EVF_RESUME(0u, saved_cb);
        STORE(s->evf_ticks[6], res);
        STORE(s->evf_ticks[4], 15u);
    }
    STORE(s->hook_d_recfg_ret, 0x02000000u | ((ready & 255u) << 16) | ((res & 255u) << 8) | (cfg & 255u));
    STORE(s->hook_d_recfg_done, (!cfg && ready && res == 1u) ? 1u : 0u);
    s->log.evf_recfg_ticks = ticks32() - rt0;
    s->log.evf_return = ticks32();
    for (U k=0u; k<120u && LOAD(s->evf_valid) < 2u; ++k) SLEEP(5u);
    STORE(s->evf_ticks[7], (*ADDR_EVF_Q0 & 1u) | ((*ADDR_SW_Q0 & 1u) << 8) |
          ((*ADDR_HW_BUSY0 & 1u) << 16) | ((LOAD(s->evf_valid) & 255u) << 24));
    if (!cfg && ready && res == 1u && *ADDR_EVF_Q0 && LOAD(s->evf_valid) >= 2u) {
        STORE(s->evf_ticks[4], 31u);
        if (s->ctl.w == s->ctl.a && !s->quarantine && s->ctl.r == s->ctl.a &&
            s->ctl.j == s->ctl.w && !s->ctl.error) {
            s->status = ST_SAVED;
            s->log.err_detail = 0u;
        } else if (s->status == ST_DISPLAY_WAIT || s->status == ST_EVF_BUSY) {
            s->log.err_detail = 0x29040000u | (s->ctl.w & 0xffffu);
        }
    } else if (s->status == ST_DISPLAY_WAIT || s->status == ST_EVF_BUSY) {
        s->log.err_detail = 0x29030000u | ((cfg & 15u) << 12) | ((res & 15u) << 8) | (LOAD(s->evf_valid) & 255u);
    }
}

/* Task 0 owns MIPU jobs and the OEM handoff. */
__attribute__((used, noinline)) void c30_worker(struct state *s, U event) {
    if (!s || !(event & 1u) || !LOAD(s->wake)) return;
    for (unsigned i = 0u; !claim(&s->u_lock); i++) {
        if (i >= 100u) {
            s->status = ST_BUSY;
            /* No ownership of u_lock: cancel only an unclaimed source.
             * Leave all leases quarantined, never impersonate completion. */
            U open = SRC_OPEN;
            if (LOAD(s->wake) == 1u &&
                __atomic_compare_exchange_n(&s->source_gate, &open, SRC_CLOSED, 0,
                                            __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) {
                STORE(s->quarantine, 1u);
                STORE(s->pipe_abort, 1u);
            }
            STORE(s->wake,0u);
            return;
        }
        SLEEP(10u);
    }
    unsigned batch_idx = 0u;
    if (LOAD(s->wake) == 4u) {
        unsigned stable = 0u;
        for (unsigned n = 0u; n < 300u; ++n) {
            SLEEP(50u);
            if (!s->twof.armed && software_idle()) {
                if (++stable == 2u) break;
            } else stable = 0u;
        }
        if (stable == 2u && s->twof.stage == TWOF_FAIL_TIMING) {
            menu_action(s, 1u, s->active_ptr);
            if (read_phase(s) == FROZEN && find_free_batch_slot(&batch_idx)) {
                char bdir[32];
                fmt_batch_dir(bdir, batch_idx);
                (void)MKDIR(bdir, 0u);
                (void)export_c3b_log(s, batch_idx);
            }
        }
        STORE(s->wake, 0u);
        goto done;
    }
    if (read_phase(s) != RECORDING || !s->twof.a_candidate || LOAD(s->wake) != 1u) goto done;
    STORE(s->wake, 2u);

    U st_t0 = ticks32();
    int used_pre = 0;
    int have_slot = 0;
    if (LOAD(s->pre_batch_ok)) {
        batch_idx = LOAD(s->pre_batch_idx);
        STORE(s->pre_batch_ok, 0u);
        have_slot = 1;
        used_pre = 1;
    } else {
        have_slot = find_free_batch_slot_from(LOAD(s->batch_hint), &batch_idx);
    }
    if (have_slot) {
        STORE(s->batch_hint, batch_idx + 1u);
        char bdir[32];
        fmt_batch_dir(bdir, batch_idx);
        (void)MKDIR(bdir, 0u);
    }
    U st_t1 = ticks32();
    if (!have_slot) {
        s->status = ST_IO;
        goto fail_abort;
    }

    /* Overlap pool acquisition + early ISP template construction with Frame 0
     * exposure/readout (0..26.8 ms), saving ~45 ms off first-frame preview! */
    U st_t4 = st_t1;
    U et0 = 0u, et1 = 0u, n_at = 0u, erc = 0u;
    if (!(LOAD(s->test_flags) & TF_NO_PROCESS)) {
        if (!POOL_ON(8u) || !POOL_ON(9u) || !POOL_ON(16u)) {
            s->status = ST_POOL_ERR;
            goto fail_abort;
        }
        U p8r = 0u, p9r = 0u, p16r = 0u;
        for (U k = 0u; k < 160u; ++k) {
            p8r = REMAIN(8u, 0u); p9r = REMAIN(9u, 0u); p16r = REMAIN(16u, 0u);
            if (p8r >= 3u && p9r >= 3u && p16r >= 80u) break;
            if (LOAD(s->pipe_abort)) break;
            SLEEP(5u);
        }
        st_t4 = ticks32();
        s->log.pool8_before = p8r;
        s->log.pool9_before = p9r;
        s->log.pool16_before = p16r;
        if (p8r < 3u || p9r < 3u || p16r < 80u) {
            s->status = ST_POOL_ERR;
            goto fail_abort;
        }
        s->log.jpg_units = OUT_UNITS;
        if (!acquire_yc_ring(s, s->twof.meta) || !acquire_p16_slots(s)) {
            s->status = ST_POOL_ERR;
            goto fail_abort;
        }
        if (!(LOAD(s->test_flags) & TF_NO_EARLY_ISP) &&
            !LOAD(s->stream_stop_g0) && !LOAD(s->pipe_abort) && !LOAD(s->ctl.error)) {
            et0 = ticks32();
            n_at = LOAD(s->twof.notified);
            erc = build_early_isp_tpl(s);
            et1 = ticks32();
        }
    }

    /* Detect Frame 0 hardware DMA END directly (~26.8 ms) instead of waiting until
     * Frame 1 arrives (~51 ms)! */
    STORE(s->frame0_hw_end_seen, 0u);
    while (!LOAD(s->frame0_end_seen) && !LOAD(s->frame0_hw_end_seen) && !LOAD(s->pipe_abort) &&
           !(LOAD(s->stream_capture_done) && !LOAD(s->frame0_end_seen))) {
        if (s->twof.frames[0].edge && burst_find_end(s, 0u, cntpct()) != 0ull) {
            STORE(s->frame0_hw_end_seen, 1u);
            break;
        }
        if (LOAD(s->off_done) && !LOAD(s->stream_capture_done)) {
            if (LOAD(s->test_flags) & TF_NO_FINISH_NATIVE) {
                STORE(s->twof.armed, 0u);
                STORE(s->stream_capture_done, 1u);
            } else {
                finish_native(s, LOAD(s->off_rc));
            }
            continue;
        }
        SLEEP(1u);
    }
    U st_t2 = ticks32();
    if ((!LOAD(s->frame0_end_seen) && !LOAD(s->frame0_hw_end_seen)) || s->twof.stage >= TWOF_FAIL_ALLOC) {
        if (s->status < ST_FAIL) s->status = ST_FAIL;
        goto wait_capture;
    }

    /* Offloaded IDMAC_1 copy of Frame 0 starting immediately at DMA END (~27 ms) */
    U open = SRC_OPEN;
    if (!__atomic_compare_exchange_n(&s->source_gate, &open, SRC_BUSY, 0,
                                     __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) goto wait_capture;
    if (LOAD(s->test_flags) & TF_NO_PROCESS) {
        STORE(s->source_gate, SRC_CLOSED);
        while (!LOAD(s->stream_capture_done) || LOAD(s->twof.armed)) {
            if (LOAD(s->off_done) && !LOAD(s->stream_capture_done)) {
                if (LOAD(s->test_flags) & TF_NO_FINISH_NATIVE) {
                    STORE(s->twof.armed, 0u);
                    STORE(s->stream_capture_done, 1u);
                } else {
                    finish_native(s, LOAD(s->off_rc));
                }
                continue;
            }
            SLEEP(1u);
        }
        goto export_only;
    }
    if (!(LOAD(s->test_flags) & TF_NO_COPY_A)) {
        U64 copy_begin = cntpct();
        U ac_t0 = ticks32();
        U ac_t1 = ticks32();
        IdmacDesc *d = &s->idmac_desc;
        memset(d, 0, sizeof(*d));
        d->mode_2d = 1u;
        d->src_stride = 8400u;
        d->dst_stride = 8400u;
        d->width_bytes = 8400u;
        d->height = 3728u;
        d->src_addr = s->twof.backing_a;
        d->dst_addr = s->twof.backing_a_copy;
        U drc = IDMAC1(d, 0xffffffffu);
        U ac_t2 = ticks32();
        if (drc != 0u) {
            MEMCPY((void *)(uintptr_t)s->twof.backing_a_copy,
                   (const void *)(uintptr_t)s->twof.backing_a, RAW_EXTENT);
            cache_op((B *)(uintptr_t)s->twof.backing_a_copy, RAW_ALLOC_BYTES, 0);
        }
        U ac_t3 = ticks32();
        {
            U *tw_ac = (U *)(uintptr_t)(s->view.tone + 0x128u);
            tw_ac[0] = ac_t1 - ac_t0;
            tw_ac[1] = ac_t2 - ac_t1;
            tw_ac[2] = ac_t3 - ac_t2;
            tw_ac[3] = drc;
        }
        U copy_ticks = (U)(cntpct() - copy_begin);
        s->log.a_copy_ticks = copy_ticks;
        s->log.a_copy_rc = drc;
        STORE(s->twof.a_copy_ready, 1u);
        {
            U v[12] = {0u, s->twof.backing_a, s->twof.backing_a_copy, RAW_EXTENT,
                       5600u, 3728u, 8400u, copy_ticks, drc, 0u, 0u, 0u};
            push_custom_event(s, RAW_SNAPSHOT, cntpct(), v);
        }
    }
    spin_lock(&s->ctl_lock);
    s->frame_ended[0] = 1u;
    ctl_sync_ready(s);
    unlock(&s->ctl_lock);

    U st_t3 = ticks32();
    if (s->twof.stage >= TWOF_FAIL_ALLOC || LOAD(s->ctl.error)) goto wait_capture;

    /* Never stop or reconfigure OEM live view. If OEM already restarted EVF_Q0
     * after non-blocking after_tg_off(), hand off cleanly to SUSTAIN (Q1) later. */
    if (!LOAD(s->off_done) && (*ADDR_EVF_Q0 || *ADDR_HW_BUSY0 || *ADDR_HW_BUSY1 || *ADDR_MIPU0_BUSY ||
        word(0xc236bb98u,0) || word(0xc236c488u,0))) {
        s->status=ST_EVF_BUSY;s->log.err_detail=0x39000001u;goto fail_abort;
    }
    /* Fallback retry for early ISP template if the t=1ms overlapped attempt failed. */
    if (!LOAD(s->p_tpl_ready) && !(LOAD(s->test_flags) & TF_NO_EARLY_ISP) &&
        !LOAD(s->stream_stop_g0) && !LOAD(s->pipe_abort) && !LOAD(s->ctl.error)) {
        while (LOAD(s->twof.notified)<2u && !LOAD(s->stream_stop_g0) &&
               !LOAD(s->pipe_abort) && !LOAD(s->ctl.error)) SLEEP(1u);
        if (!LOAD(s->stream_stop_g0) && !LOAD(s->pipe_abort) && !LOAD(s->ctl.error)) {
            et0 = ticks32();
            n_at = LOAD(s->twof.notified);
            erc = build_early_isp_tpl(s);
            et1 = ticks32();
        }
    }
    {
        U *tw_t = (U *)(uintptr_t)(s->view.tone + 0x100u);
        tw_t[0] = et1 - et0;
        tw_t[1] = n_at;
        tw_t[2] = st_t3 - s->log.proof.edge[0];
        tw_t[3] = erc;
        tw_t[4] = st_t1 - st_t0;
        tw_t[5] = st_t2 - st_t4;
        tw_t[6] = st_t3 - st_t2;
        tw_t[7] = st_t4 - st_t1;
        tw_t[8] = (U)used_pre;
        tw_t[9] = batch_idx;
        if (erc && !LOAD(s->p_tpl_ready)) {
            s->log.err_detail=0xa4700000u|erc;
            s->log.rsvd[0] = (s->log.rsvd[0] & 0xffff0fffu) | ((erc & 0xfu) << 12u);
        }
    }

    if(!LOAD(s->p_tpl_ready)) s->log.cross[25][5]=1u;
    STORE(s->source_gate,SRC_CLOSED);
    if (s->twof.stage>=TWOF_FAIL_ALLOC || LOAD(s->ctl.error)) goto wait_capture;
    s->status = ST_PIPELINING;
    STORE(s->mipu_done_idx, 0u);
    STORE(s->jpg_done_idx, 0u);
    if(LOAD(s->pipe_abort)) goto wait_capture;
    STORE(s->stream_done, 0u);
    spin_lock(&s->ctl_lock);
    s->allow_bg = 1u;

    unlock(&s->ctl_lock);
    s->batch = batch_idx;
    STORE(s->sd_worker_done, 0u);
    STORE(s->jpg_worker_done, 0u);
    STORE(s->jpg2_worker_done, 0u);
    if (TASK_POST(s->task_jpg, 1u)) {
        s->status = ST_WAKE_ERR;
        goto fail_abort;
    }
    if (TASK_POST(s->task_jpg2, 1u)) {
        STORE(s->stream_done, 1u);
        while (!LOAD(s->jpg_worker_done)) SLEEP(1u);
        s->status = ST_WAKE_ERR;
        goto fail_abort;
    }

    if (TASK_POST(s->task_sd, 1u)) {
        STORE(s->stream_done, 1u);
        while (!LOAD(s->jpg_worker_done) || !LOAD(s->jpg2_worker_done)) SLEEP(1u);
        s->status = ST_WAKE_ERR;
        goto fail_abort;
    }
    U64 pt0 = cntpct();
    s->log.pipe_t0_lo = (U)pt0;
    s->log.pipe_t0_hi = (U)(pt0 >> 32);
    s->log.sd_t0_lo = (U)pt0;
    s->log.sd_t0_hi = (U)(pt0 >> 32);

    for (;;) {
        if (LOAD(s->off_done) && !LOAD(s->stream_capture_done)) {
            if (LOAD(s->test_flags) & TF_NO_FINISH_NATIVE) {
                STORE(s->twof.armed, 0u);
                STORE(s->stream_capture_done, 1u);
            } else {
                finish_native(s, LOAD(s->off_rc));
            }
        }
        spin_lock(&s->ctl_lock);
        if (LOAD(s->off_done) && !LOAD(s->returned) && *ADDR_EVF_Q0 && s->ctl.mode != SUSTAIN && s->ctl.mode != WAIT_ACK)
            s->ctl.mode = BARRIER;
        s->ctl.prefer_latest = (s->ctl.mode == FAST) ? 1u : 0u;
        pump_ctl(s);
        int take_m = LOAD(s->has_cmd_m);
        Command cm = take_m ? s->cmd_m : (Command){0};
        if (take_m) STORE(s->has_cmd_m, 0u);
        U err = s->ctl.error;
        int park = !err && s->ctl.mode==BARRIER && LOAD(s->stream_capture_done) &&
                   !LOAD(s->twof.armed) && !s->ctl.active && s->ctl.j==s->ctl.m &&
                   !s->ctl.j2_pending_n &&
                   !LOAD(s->has_cmd_m) && !LOAD(s->has_cmd_j) && !LOAD(s->has_cmd_j2) &&
                   !LOAD(s->has_cmd_tail) && !LOAD(s->has_cmd_sd);
        if (park) s->ctl.mode=WAIT_ACK;
        int finished = err || (s->ctl.stop && LOAD(s->stream_capture_done) &&
                               !s->ctl.active && !s->ctl.j2_pending_n &&
                               s->ctl.w == s->ctl.a && s->ctl.r == s->ctl.a &&
                               !LOAD(s->has_cmd_m) && !LOAD(s->has_cmd_j) &&
                               !LOAD(s->has_cmd_j2) && !LOAD(s->has_cmd_tail) &&
                               !LOAD(s->has_cmd_sd));
        unlock(&s->ctl_lock);

        if (err || LOAD(s->pipe_abort)) { STORE(s->pipe_abort, 1u); break; }
        if (park) {
            if (!give_camera_back(s)) {
                if (s->status==ST_FLUSHING || s->status==ST_PIPELINING) s->status=!LOAD(s->returned) ? ST_EVF_BUSY :
                    (LOAD(s->oem_m_done)==2u || LOAD(s->native.writer_rc) || LOAD(s->new_photo) || LOAD(s->native.errors)) ? ST_OEM_ERR : ST_WRITER_WAIT;
                s->log.err_detail=0x29020000u | LOAD(s->oem_m_done)<<8 | LOAD(s->writer_seen);
                STORE(s->pipe_abort,1u);
                break;
            }
            spin_lock(&s->ctl_lock);
            s->ctl.mode=SUSTAIN;
            pump_ctl(s);
            unlock(&s->ctl_lock);
            continue;
        }
        if (take_m) {
            if (!LOAD(s->returned) && LOAD(s->off_done) && *ADDR_EVF_Q0) {
                while (!LOAD(s->stream_capture_done) || LOAD(s->twof.armed)) {
                    if (LOAD(s->off_done) && !LOAD(s->stream_capture_done))
                        finish_native(s, LOAD(s->off_rc));
                    SLEEP(1u);
                }
                while (s->ctl.j != s->ctl.m || LOAD(s->has_cmd_j) || LOAD(s->has_cmd_j2) ||
                       LOAD(s->has_cmd_tail) || s->ctl.j2_pending_n ||
                       (s->ctl.active & (START_J | START_J2 | START_TAIL))) SLEEP(1u);
                if (!give_camera_back_core(s, 1)) {
                    if (s->status==ST_FLUSHING || s->status==ST_PIPELINING)
                        s->status = !LOAD(s->returned) ? ST_EVF_BUSY :
                            (LOAD(s->oem_m_done)==2u || LOAD(s->native.writer_rc) || LOAD(s->new_photo) || LOAD(s->native.errors)) ? ST_OEM_ERR : ST_WRITER_WAIT;
                    s->log.err_detail = 0x29020000u | (LOAD(s->oem_m_done) << 8) | LOAD(s->writer_seen);
                    STORE(s->pipe_abort, 1u);
                    break;
                }
                spin_lock(&s->ctl_lock);
                s->ctl.mode = SUSTAIN;
                unlock(&s->ctl_lock);
            }
            if (LOAD(s->view_busy) && LOAD(s->view_slot) == cm.addr) {
                U ws0 = ticks32();
                while (LOAD(s->view_busy) && LOAD(s->view_slot) == cm.addr) SLEEP(1u);
                s->view.desc[17] += (ticks32() - ws0);
            }
            int mok = run_mipu_job(s, &cm);
            if (mok && !LOAD(s->returned)) view_kick_yc(s, cm.addr, cm.gen);
            spin_lock(&s->ctl_lock);
            complete_slot(&s->ctl, M_DONE, cm.gen, cm.addr, 0u, (u32)mok, cm.seq);
            if (mok) complete_slot(&s->ctl, M_RETIRED, cm.gen, cm.slot, 0u, 1u, cm.seq);
            s->ctl.prefer_latest = (s->ctl.mode == FAST) ? 1u : 0u;
            pump_ctl(s);
            unlock(&s->ctl_lock);
            if (!mok) { STORE(s->unsafe_engine, 1u); s->status = ST_MIPU_ERR; STORE(s->pipe_abort, 1u); break; }
        } else if (finished) {
            break;
        } else {
            SLEEP(1u);
        }
    }

    STORE(s->stream_done, 1u);
    while (!LOAD(s->jpg_worker_done) || !LOAD(s->jpg2_worker_done) || !LOAD(s->sd_worker_done)) SLEEP(1u);
    U64 pt1 = cntpct();
    s->log.pipe_t1_lo = (U)pt1;
    s->log.pipe_t1_hi = (U)(pt1 >> 32);
    s->log.sd_t1_lo = (U)pt1;
    s->log.sd_t1_hi = (U)(pt1 >> 32);

    while (!LOAD(s->stream_capture_done) || LOAD(s->twof.armed)) {
        if (LOAD(s->off_done) && !LOAD(s->stream_capture_done))
            finish_native(s, LOAD(s->off_rc));
        SLEEP(1u);
    }
    if ((LOAD(s->test_flags) & TF_DEBUG_CKPT) && have_slot && !s->sd_fault && s->fd < 0 &&
        (!LOAD(s->returned) || (LOAD(s->writer_seen) && software_idle())))
        (void)progress_evf(s, batch_idx, 5u); /* C3H: post-give_camera_back */
    if (s->status == ST_MIPU_ERR || LOAD(s->pipe_abort) || s->ctl.error) {
        if (s->twof.stage>=TWOF_FAIL_ALLOC) free_unissued_spares(s);
        recover_published(s);
        if (have_slot && !s->sd_fault && s->fd < 0 &&
            (!LOAD(s->returned) || (LOAD(s->writer_seen) && software_idle())))
            (void)progress_evf(s, batch_idx, 6u); /* C3I: post-recover_published */
        /* Missing writer/EVF prevents starting the tail. Pending RAW is
         * not a lease on an idle FIFO. Retire only an empty verified P16
         * after consumers joined; still quarantine this incomplete shot. */
        if (LOAD(s->returned) && s->log.proof.g0_ok && !s->ctl.active &&
            !LOAD(s->unsafe_engine) && !s->bad_window && !s->sd_fault &&
            !s->ctl.error && !s->ctl.q.used && !s->ctl.q.pending &&
            s->ctl.q.put==s->ctl.j && s->ctl.q.pop==s->ctl.w &&
            s->ctl.j==s->ctl.w && s->fd<0) release_p16_slots(s);
        if (!s->log.proof.g0_ok || LOAD(s->unsafe_engine) || s->bad_window || s->sd_fault ||
            s->ctl.error || s->ctl.q.used || s->ctl.q.pending || s->ctl.w!=s->ctl.a ||
            s->ctl.j!=s->ctl.w || s->ctl.r!=s->ctl.a || s->fd>=0) s->quarantine = 1u;
        if (s->status == ST_PIPELINING || s->status == ST_FLUSHING) s->status = ST_JPEG_ERR;
        goto export_only;
    }
    release_yc_ring(s);
    if (!s->log.proof.g0_ok || s->ctl.visible != s->ctl.a || s->ctl.j != s->ctl.a || s->ctl.q.used || s->ctl.q.pending || s->ctl.w != s->ctl.a || s->ctl.r != s->ctl.a || s->ctl.error) {
        s->status = ST_JPEG_ERR;
        goto export_only;
    }
    /* A slow or absent display must not pin an already empty, retired FIFO. */
    release_p16_slots(s);
    s->status = LOAD(s->returned) ? display_receipt(s) : ST_EVF_BUSY;
    if (s->status!=ST_SAVED) s->log.err_detail=0x47020000u|LOAD(s->evf_valid);
    goto freeze_and_export;

fail_abort:
    STORE(s->pipe_abort, 1u);
    spin_lock(&s->ctl_lock);
    if (!s->ctl.stop) s->ctl.stop = 1u;
    unlock(&s->ctl_lock);
wait_capture:
    STORE(s->source_gate, SRC_CLOSED);
    while (!LOAD(s->stream_capture_done) || LOAD(s->twof.armed)) {
        if (LOAD(s->off_done) && !LOAD(s->stream_capture_done))
            finish_native(s, LOAD(s->off_rc));
        SLEEP(1u);
    }
    goto export_only;

freeze_and_export:
export_only:
    {
        U gate=SRC_FALLBACK;
        __atomic_compare_exchange_n(&s->source_gate,&gate,SRC_CLOSED,0,__ATOMIC_ACQ_REL,__ATOMIC_ACQUIRE);
        while(LOAD(s->source_gate)==SRC_BUSY || LOAD(s->tpl_state)==1u) SLEEP(1u);
    }
    if (have_slot && !LOAD(s->returned) && !s->sd_fault && s->status!=ST_IO && s->fd<0)
        (void)progress_record(s,batch_idx,3u);
    if (s->twof.stage>=TWOF_FAIL_ALLOC) observe_failed_return(s);
    while (LOAD(s->view_busy)) SLEEP(1u);
    view_disarm(s);
    if (!LOAD(s->unsafe_engine)) {
        release_yc_ring(s);
        if (!s->twof.b_submitted || s->log.proof.g0_ok) release_raw_ring(s);
        release_p16_slots(s);
        if (s->m_clone) { (void)M_FREE(s->m_clone); s->m_clone = 0u; }
    }
    /* C3I was written before EVF_CFG+EVF_RESUME; attempt clean recovery now
     * with all pools already returned and 0x1009df20 completely unhooked. */
    if (!(LOAD(s->test_flags) & TF_NO_RECOVER) && in_live_view() &&
        (s->status == ST_DISPLAY_WAIT || s->status == ST_EVF_BUSY ||
        (s->status == ST_OEM_ERR && LOAD(s->oem_m_done)==1u && LOAD(s->writer_seen) &&
         !LOAD(s->native.writer_rc) && !LOAD(s->native.errors)))) {
        if (have_slot && !s->sd_fault && s->fd<0 &&
            (!LOAD(s->returned) || (LOAD(s->writer_seen) && software_idle())))
            (void)progress_evf(s, batch_idx, 6u);
        recover_evf_clean(s);
        if (have_slot && !s->sd_fault && s->fd<0 && software_idle())
            (void)progress_probe(s, batch_idx, 7u); /* C3J: post-recover_evf_clean probe */
    }
    STORE(s->evf_reinit_frames,0u);
    U *bridge=s->log.cross[24];
    bridge[2]=s->evf_cfg_tick;bridge[3]=s->evf_wait_enter;bridge[4]=s->evf_wait_exit;
    bridge[5]=s->evf_wait_rc;bridge[6]=s->evf_resume_enter;bridge[7]=s->evf_resume_exit;
    bridge=s->log.cross[25];bridge[0]=s->evf_resume_ret;
    bridge[2]=s->log.cross[1][2];bridge[3]=s->log.cross[1][3];bridge[4]=s->log.cross[0][0];
    bridge[6]=*ADDR_EVF_Q0;bridge[7]=LOAD(s->source_gate);
    s->log.cross[1][4]=LOAD(s->evf_valid);
    s->log.cross[1][5]=LOAD(s->writer_seen);
    s->log.cross[1][6]=LOAD(s->new_photo);
    if (read_phase(s) == RECORDING) {
        __atomic_store_n(s->active_ptr, 0u, __ATOMIC_RELEASE);
        set_phase(s, FROZEN);
    }
    if (s->twof.a_candidate && !s->log.proof.g0_ok) s->quarantine = 1u;
    if (LOAD(s->unsafe_engine)) s->quarantine = 1u;
    s->log.proof.resources_returned = !s->quarantine && !s->parts[0].h &&
        !s->parts[1].h && !s->twof.allocation_ambiguous && !s->m_clone;
    for (U k=0;k<RAW_COUNT;k++) if(s->raw_pool_h[k]) s->log.proof.resources_returned=0u;
    for (U k=0;k<YC_COUNT;k++) if(s->yc_ring[k]) s->log.proof.resources_returned=0u;
    if (s->status == ST_SAVED && !s->log.proof.resources_returned) s->status = ST_POOL_ERR;
    if (s->log.diag[1] && (s->status==ST_META_ERR || s->status==ST_FAIL ||
        s->status==ST_PIPELINING || s->status==ST_FLUSHING))
        s->status=failure_status(s->log.diag[1]);
    if (s->status==ST_SAVED && LOAD(s->native.errors)) s->status=ST_OEM_ERR;
    if (!have_slot || s->fd>=0 || !export_c3b_log(s, batch_idx)) s->status = ST_IO;
    else if (s->status == ST_SAVED) set_phase(s, SAVED);
    if (!LOAD(s->pre_batch_ok)) {
        unsigned pbi = 0u;
        if (find_free_batch_slot_from(LOAD(s->batch_hint), &pbi)) {
            STORE(s->pre_batch_idx, pbi);
            STORE(s->batch_hint, pbi + 1u);
            STORE(s->pre_batch_ok, 1u);
        }
    }
    STORE(s->wake, 0u);
    goto done;
done:
    unlock(&s->u_lock);
}

__attribute__((used, noinline)) void c30_entry(struct state *s) {
    if (s) {
        STORE(s->entered_main, 1u);
        TASK_DISPATCH(s->task_main);
    }
}

__attribute__((used, noinline)) void jpg_entry(struct state *s) {
    if (s) {
        STORE(s->entered_jpg, 1u);
        TASK_DISPATCH(s->task_jpg);
    }
}

__attribute__((used,noinline)) void view_worker(struct state *s, U event) {
    (void)event;
    if (!s || !LOAD(s->view_busy)) return;
    U slot = LOAD(s->view_slot);
    U gen = LOAD(s->view_gen);
    if (slot < RING_SLOTS && gen < BURST_LIMIT && preview_active(s)) {
        U yc_h = s->yc_ring[slot];
        if (yc_h) (void)view_sample_yc(s, yc_h, gen + 1u, s->log.proof.edge[gen]);
    }
    STORE(s->view_busy, 0u);
}

__attribute__((used,noinline)) void view_entry(struct state *s) {
    if (s) { STORE(s->entered_view, 1u); TASK_DISPATCH(s->task_view); }
}

__attribute__((used,noinline)) void sd_entry(struct state *s) {
    if (s) { STORE(s->entered_sd, 1u); TASK_DISPATCH(s->task_sd); }
}

static int start_tasks(struct state *s, const U *entries) {
    if (s->task_state) return s->task_state == 1u;
    s->task_state = 2u;

    U *tm = s->task_main, *cm = s->conf_main;
    memset(cm, 0, sizeof(s->conf_main));
    cm[0] = 1u; cm[1] = 32u; cm[2] = 16384u; cm[4] = 0x42334357u; cm[5] = 0x3030u; /* 'WC3B00' */
    EV_CREATE(tm + 8u, cm + 4u);
    if ((int32_t)tm[8] <= 0) return 0;
    tm[11] = entries[1]; tm[12] = 1u;
    if (TASK_CREATE(tm, entries[0], cm) || (int32_t)tm[0] <= 0 || TASK_START(tm)) return 0;

    U *tj = s->task_jpg, *cj = s->conf_jpg;
    memset(cj, 0, sizeof(s->conf_jpg));
    cj[0] = 1u; cj[1] = 32u; cj[2] = 16384u; cj[4] = 0x4a334357u; cj[5] = 0x3031u; /* 'WC3J01' */
    EV_CREATE(tj + 8u, cj + 4u);
    if ((int32_t)tj[8] <= 0) return 0;
    tj[11] = entries[3]; tj[12] = 1u;
    if (TASK_CREATE(tj, entries[2], cj) || (int32_t)tj[0] <= 0 || TASK_START(tj)) return 0;

    U *ts = s->task_sd, *cs = s->conf_sd;
    memset(cs, 0, sizeof(s->conf_sd));
    cs[0] = 1u; cs[1] = 32u; cs[2] = 16384u; cs[4] = 0x53334357u; cs[5] = 0x3032u; /* 'WC3S02' */
    EV_CREATE(ts + 8u, cs + 4u);
    if ((int32_t)ts[8] <= 0) return 0;
    ts[11] = entries[5]; ts[12] = 1u;
    if (TASK_CREATE(ts, entries[4], cs) || (int32_t)ts[0] <= 0 || TASK_START(ts)) return 0;

    U *tv = s->task_view, *cv = s->conf_view;
    memset(cv, 0, sizeof(s->conf_view));
    cv[0] = 1u; cv[1] = 34u; cv[2] = 8192u; cv[4] = 0x56334357u; cv[5] = 0x3033u; /* 'WC3V03' */
    EV_CREATE(tv + 8u, cv + 4u);
    if ((int32_t)tv[8] > 0) {
        tv[11] = entries[7]; tv[12] = 1u;
        if (TASK_CREATE(tv, entries[6], cv) || (int32_t)tv[0] <= 0 || TASK_START(tv))
            memset(tv, 0, sizeof(s->task_view));
    }

    U *tj2 = s->task_jpg2, *cj2 = s->conf_jpg2;
    memset(cj2, 0, sizeof(s->conf_jpg2));
    cj2[0] = 1u; cj2[1] = 32u; cj2[2] = 16384u; cj2[4] = 0x32334357u; cj2[5] = 0x3034u; /* 'WC3204' */
    EV_CREATE(tj2 + 8u, cj2 + 4u);
    if ((int32_t)tj2[8] <= 0) return 0;
    tj2[11] = entries[11]; tj2[12] = 1u;
    if (TASK_CREATE(tj2, entries[10], cj2) || (int32_t)tj2[0] <= 0 || TASK_START(tj2)) return 0;

    s->task_state = 1u;
    return 1;
}

static void menu_action(struct state *s, U row, volatile U *active_slot) {
    if (!s || row > 1u) return;
    U p = read_phase(s);
    if (row == 0u && (p == OFF || p == FROZEN || p == SAVED)) {
        if (s->quarantine || s->parts[0].h || s->parts[1].h || s->fd>=0 || s->twof.allocation_ambiguous) {
            /* Preserve the first failure. Do not present a permanent
             * quarantine as an active job or bypass the lease guard. */
            if (s->log.diag[1]==TWOF_FAIL_TIMING) s->status=ST_TIMING;
            else if (!s->quarantine) s->status=ST_BUSY;
            return;
        }
        if (!software_idle()) { s->status = ST_WAIT; return; }
        struct trace *t = &s->trace;
        t->magic = 0x354f3343u; t->version = 7u; t->header = HEADER; t->stride = STRIDE; t->capacity = CAP;
        t->loader = LOADER; t->firmware = FW; t->build = BUILD; t->clock_hz = HZ;
        t->count = 0u; t->dropped = 0u; t->overflow = 0u; t->contention = 0u; t->overwrite = 0u; t->flags = 0u;
        s->session = 0u; s->next_gen = 0u; s->raw_uncertain = 0u;
        __atomic_store_n(&s->tg_seq, 0u, __ATOMIC_RELAXED);
        __atomic_store_n(&s->g0_seq, 0u, __ATOMIC_RELAXED);
        __atomic_store_n(&s->g0_overflow, 0u, __ATOMIC_RELAXED);
        __atomic_store_n(&s->irq_contended, 0u, __ATOMIC_RELAXED);
        memset(&s->twof, 0, sizeof(s->twof));
        memset(&s->ctl, 0, sizeof(s->ctl));
        s->ctl_lock = 0u;
        memset(s->raw_pool_h, 0, sizeof(s->raw_pool_h));
        memset(s->raw_pool_bk, 0, sizeof(s->raw_pool_bk));
        memset(s->frame_ended, 0, sizeof(s->frame_ended));
        memset(s->frame_gen, 0, sizeof(s->frame_gen));
        STORE(s->frame0_end_seen, 0u);
        STORE(s->unsafe_engine, 0u);
        STORE(s->worker_owns_raw, 0u);
        STORE(s->pipe_abort, 0u);
        STORE(s->source_gate, SRC_OPEN);
        STORE(s->drain_after_off,0u);
        memset(s->sealed,0,sizeof(s->sealed));
        s->sd_fault=s->bad_window=0u;
        s->allow_bg=s->returned=s->off_done=s->off_rc=s->tpl_state=s->oem_m_done=s->new_photo=0u;
        s->early_evf=s->evf_valid=s->evf_reinit_frames=s->hook_d_count=0u;
        s->evf_wait_enter=s->evf_wait_exit=s->evf_wait_rc=0u;
        s->evf_resume_enter=s->evf_resume_exit=s->evf_resume_ret=0u;
        s->evf_cfg_cnt=s->evf_cfg_tick=0u;
        s->cb_cnt=s->cb_frame_cnt=s->cb_80x_cnt=s->cb_last_r0=s->cb_last_r1=s->cb_first_tick=0u;
        s->de2a_cnt=s->de2a_last_tick=s->de2a_info=s->de2a_r6_64=s->de2a_r6_270=0u;
        memset(&s->native,0,sizeof(s->native));
        memset(&s->witness,0,sizeof(s->witness));
        s->q0_snap_done=s->priv_submit_used=0u;
        for (U i=0;i<8u;i++) { STORE(s->evf_ticks[i],0u); STORE(s->q0_hdr_snap[i],0u); }
        STORE(s->stream_stop_g0, 0u);
        STORE(s->stream_capture_done, 0u);
        STORE(s->stream_done, 0u);
        STORE(s->has_cmd_m, 0u);
        STORE(s->has_cmd_j, 0u);
        STORE(s->has_cmd_j2, 0u);
        STORE(s->has_cmd_tail, 0u);
        STORE(s->has_cmd_sd, 0u);
        STORE(s->has_cmd_sw, 0u);
        s->rate_switch_gen = 0u;
        s->rate_switch_tick = 0u;
        s->prev_jpg_bytes = 0u;
        s->prev_final_scale = 0u;
        s->prev_jpg2_bytes = 0u;
        s->prev_jpg2_scale = 0u;
        STORE(s->ui_cont_hits, 0u);
        STORE(s->cap_supp_hits, 0u);
        STORE(s->j2_last_rc, 0u);
        s->tg_delta_lines = 0u;
        STORE(s->tg_target_lines, PERIOD_LINES);
        s->exp_b8 = s->exp_bc = s->exp_packet = 0u;
        STORE(s->p_tpl_ready, 0u);
        s->m_clone = 0u;
        s->m_clone_bytes = 0u;
        memset(&s->log, 0, sizeof(s->log));
        s->twof.stage = TWOF_ARMED;
        __atomic_store_n(&s->twof.armed, 0u, __ATOMIC_RELEASE);
        set_phase(s, RECORDING);
        if (active_slot) __atomic_store_n(active_slot, (U)(uintptr_t)s, __ATOMIC_RELEASE);
        s->status = ST_ARMED;
    } else if (row == 1u && p == RECORDING) {
        if (!software_idle()) { s->status = ST_WAIT; return; }
        if (s->twof.armed) { s->status = ST_WAIT; return; }
        burst_release_unsubmitted(s);
        __atomic_store_n(&s->twof.armed, 0u, __ATOMIC_RELEASE);
        if (active_slot) __atomic_store_n(active_slot, 0u, __ATOMIC_RELEASE);
        if (!claim(&s->lock)) { s->status = ST_BUSY; return; }
        set_phase(s, FROZEN);
        unlock(&s->lock);
        if (s->twof.stage >= TWOF_FAIL_ALLOC) s->status = failure_status(s->twof.stage);
        else if (s->twof.a_copy_ready) s->status = ST_CAPTURED;
        else s->status = ST_FAIL;
    }
}

__attribute__((used, noinline)) void observer_action(struct state *s, U row, volatile U *active_slot, const U *entries);

__attribute__((used, noinline)) U usb_cmd(struct state *s, const U *args, volatile U *active_slot, const U *entries) {
    U cmd = args[0], arg0 = args[1], arg1 = args[2];
    U *out = (U *)(uintptr_t)args[3];
    for (U i = 0u; i < 8u; i++) out[i] = 0u;
    if (!s || !active_slot) return 0x2002u;
    if (cmd == 0u) {
        observer_action(s, 0u, active_slot, entries);
        out[0] = read_phase(s); out[1] = s->status; out[2] = *active_slot; out[3] = LOAD(s->twof.stage);
        return 0x2001u;
    }
    if (cmd == 1u) {
        observer_action(s, 1u, active_slot, entries);
        out[0] = read_phase(s); out[1] = s->status; out[2] = *active_slot;
        return 0x2001u;
    }
    if (cmd == 2u) {
        s->shutter_mode = 1u;
        STORE(s->test_shutter_held, arg0 ? 1u : 0u);
        if (arg1) s->max_frames = arg1;
        if (!s->session) s->session = 1u;
        out[0] = s->shutter_mode; out[1] = LOAD(s->test_shutter_held); out[2] = s->max_frames;
        return 0x2001u;
    }
    if (cmd == 3u) {
        s->shutter_mode = 0u;
        STORE(s->test_shutter_held, 0u);
        s->max_frames = 0u;
        out[0] = 0u;
        return 0x2001u;
    }
    if (cmd == 4u) {
        U blk = 0u;
        if (!software_idle()) blk |= 1u;
        if (LOAD(s->twof.armed)) blk |= 2u;
        if (LOAD(s->wake)) blk |= 4u;
        if (s->parts[0].h || s->parts[1].h) blk |= 8u;
        for (U i = 0u; i < RING_SLOTS; i++) if (s->yc_ring[i]) blk |= 16u;
        if (s->m_clone) blk |= 32u;
        if (s->quarantine) blk |= 64u;
        if (s->fd >= 0) blk |= 128u;
        if (*active_slot) blk |= 256u;
        for (U i = 0u; i < RAW_COUNT; i++) if (s->raw_pool_h[i]) blk |= 512u;
        if (s->twof.allocation_ambiguous) blk |= 1024u;
        out[0] = blk; out[1] = s->status; out[2] = read_phase(s);
        if (!blk && arg0 == 0u) {
            STORE(s->ticket, 0u);
            s->status = ST_OFF;
            set_phase(s, OFF);
            STORE(s->evf_reinit_frames, 0u);
            STORE(s->returned, 0u);
            out[3] = 1u;
        }
        return 0x2001u;
    }
    if (cmd == 5u) {
        out[0] = (U)(uintptr_t)s;
        out[1] = *active_slot;
        out[2] = s->status;
        out[3] = s->log.err_detail;
        out[4] = read_phase(s);
        out[5] = LOAD(s->wake);
        out[6] = LOAD(s->evf_valid);
        out[7] = LOAD(s->hook_d_count);
        return 0x2001u;
    }
    if (cmd == 6u) {
        if (!software_idle() || LOAD(s->twof.armed) || LOAD(s->wake)) {
            out[0] = 0xdead0001u;
            return 0x2001u;
        }
        if (arg0 == 0u || arg0 == 2u) {
            STORE(s->cb_cnt, 0u); STORE(s->cb_frame_cnt, 0u); STORE(s->cb_80x_cnt, 0u);
            STORE(s->cb_last_r0, 0u); STORE(s->cb_last_r1, 0u); STORE(s->cb_first_tick, 0u);
            STORE(s->de2a_cnt, 0u); STORE(s->de2a_last_tick, 0u); STORE(s->de2a_info, 0u);
            STORE(s->de2a_r6_64, 0u); STORE(s->de2a_r6_270, 0u);
            STORE(s->hook_d_count, 0u); STORE(s->evf_valid, 0u);
            if (arg0 == 2u) { out[0] = 0u; return 0x2001u; }
        }
        void *saved_cb  = *ADDR_EVF_CB  ? (void *)(uintptr_t)*ADDR_EVF_CB  : ADDR_EVF_DFT_CB;
        void *saved_cfg = *ADDR_EVF_CFG ? (void *)(uintptr_t)*ADDR_EVF_CFG : ADDR_EVF_DFT_CFG;
        U cfg = 0u, ready = *ADDR_SW_Q0, res = 0xffu;
        if (arg0 != 3u) {
            *ADDR_SW_Q0 = 0u;
            cfg = EVF_CFG(0u, saved_cfg, saved_cb);
            for (U k = 0u; k < 50u && !*ADDR_SW_Q0; ++k) SLEEP(1u);
            ready = *ADDR_SW_Q0;
        }
        if (arg0 != 4u && !cfg && ready) {
            STORE(s->evf_reinit_frames, 1u);
            res = EVF_RESUME(0u, saved_cb);
        }
        out[0] = cfg; out[1] = ready; out[2] = res;
        out[3] = *ADDR_EVF_Q0; out[4] = *ADDR_SW_Q0; out[5] = *ADDR_HW_BUSY0;
        out[6] = LOAD(s->hook_d_count); out[7] = LOAD(s->evf_valid);
        return 0x2001u;
    }
    if (cmd == 7u) {
        out[0] = LOAD(s->test_flags);
        STORE(s->test_flags, arg0);
        out[1] = arg0;
        return 0x2001u;
    }
    if (cmd == 8u) {
        out[0] = LOAD(s->cb_cnt);
        out[1] = LOAD(s->cb_frame_cnt);
        out[2] = LOAD(s->cb_80x_cnt);
        out[3] = LOAD(s->cb_last_r0);
        out[4] = LOAD(s->cb_last_r1);
        out[5] = LOAD(s->de2a_cnt);
        out[6] = LOAD(s->de2a_info);
        out[7] = (LOAD(s->de2a_r6_64) & 0xffffu) | ((LOAD(s->de2a_r6_270) & 0xffffu) << 16);
        return 0x2001u;
    }
    if (cmd == 9u) {
        out[0] = LOAD(s->returned);
        out[1] = LOAD(s->oem_m_done);
        out[2] = LOAD(s->writer_seen);
        out[3] = LOAD(s->new_photo);
        out[4] = LOAD(s->off_done);
        out[5] = LOAD(s->early_evf);
        out[6] = LOAD(s->hook_d_recfg_ret);
        out[7] = LOAD(s->evf_ticks[7]);
        return 0x2001u;
    }
    if (cmd == 10u) {
        if (arg0) {
            if (!software_idle() || LOAD(s->twof.armed) || LOAD(s->wake)) { out[0] = 1u; return 0x2001u; }
            s->twof.stage = TWOF_IDLE;
            STORE(s->cb_cnt, 0u); STORE(s->cb_frame_cnt, 0u); STORE(s->cb_80x_cnt, 0u);
            STORE(s->cb_last_r0, 0u); STORE(s->cb_last_r1, 0u); STORE(s->cb_first_tick, 0u);
            STORE(s->de2a_cnt, 0u); STORE(s->de2a_last_tick, 0u); STORE(s->de2a_info, 0u);
            STORE(s->de2a_r6_64, 0u); STORE(s->de2a_r6_270, 0u);
            STORE(s->hook_d_count, 0u); STORE(s->evf_valid, 0u);
            STORE(s->evf_cfg_cnt, 0u); STORE(s->evf_cfg_tick, 0u);
            STORE(s->evf_wait_enter, 0u); STORE(s->evf_wait_exit, 0u); STORE(s->evf_wait_rc, 0u);
            STORE(s->evf_resume_enter, 0u); STORE(s->evf_resume_exit, 0u); STORE(s->evf_resume_ret, 0u);
            STORE(s->returned, 1u);
            STORE(s->evf_reinit_frames, 1u);
            set_phase(s, RECORDING);
            __atomic_store_n(active_slot, (U)(uintptr_t)s, __ATOMIC_RELEASE);
            out[0] = 0u; out[1] = 1u;
        } else {
            __atomic_store_n(active_slot, 0u, __ATOMIC_RELEASE);
            set_phase(s, OFF);
            STORE(s->returned, 0u);
            STORE(s->evf_reinit_frames, 0u);
            out[0] = 0u; out[1] = 0u;
        }
        return 0x2001u;
    }
    if (cmd == 11u) {
        out[0] = s->ctl.a; out[1] = s->ctl.m; out[2] = s->ctl.j; out[3] = s->ctl.w;
        out[4] = s->quarantine; out[5] = s->log.proof.g0_ok;
        out[6] = s->log.proof.resources_returned; out[7] = s->batch;
        return 0x2001u;
    }
    if (cmd == 12u) {
        out[0] = LOAD(s->evf_cfg_cnt); out[1] = LOAD(s->evf_cfg_tick);
        out[2] = LOAD(s->evf_wait_enter); out[3] = LOAD(s->evf_wait_exit);
        out[4] = LOAD(s->evf_wait_rc); out[5] = LOAD(s->evf_resume_enter);
        out[6] = LOAD(s->evf_resume_exit); out[7] = LOAD(s->evf_resume_ret);
        return 0x2001u;
    }
    if (cmd == 13u) {
        struct View *v = &s->view;
        out[0] = LOAD(v->published); out[1] = LOAD(v->delivered);
        out[2] = LOAD(v->rendered); out[3] = LOAD(v->missed);
        out[4] = LOAD(v->expired); out[5] = LOAD(v->busy);
        out[6] = LOAD(v->cost_peak); out[7] = LOAD(v->age_peak);
        return 0x2001u;
    }
    if (cmd == 14u) {
        struct View *v = &s->view;
        out[0] = LOAD(v->calls); out[1] = LOAD(v->clears);
        out[2] = LOAD(v->context); out[3] = LOAD(v->timeout);
        out[4] = LOAD(v->context_miss); out[5] = LOAD(v->on_screen);
        out[6] = LOAD(v->reject); out[7] = s->batch;
        return 0x2001u;
    }
    if (cmd == 15u) {
        out[0] = s->ctl.maxraw; out[1] = s->ctl.maxyc;
        out[2] = s->ctl.maxjpeg; out[3] = s->ctl.q.high;
        out[4] = s->ctl.error; out[5] = s->ctl.stop;
        out[6] = s->twof.target_count; out[7] = s->ctl.a;
        return 0x2001u;
    }
    if (cmd == 16u) {
        out[0] = (U)s->twof.t_tg1; out[1] = (U)s->twof.t_tg2;
        out[2] = (U)(s->twof.t_tg2 - s->twof.t_tg1); out[3] = s->ctl.q.span;
        out[4] = s->log.cross[0][4]; out[5] = s->log.cross[0][5];
        out[6] = s->ctl.q.switches; out[7] = s->ctl.q.used;
        return 0x2001u;
    }
    if (cmd == 17u) {
        struct View *v = &s->view;
        const U *ta = (const U *)(uintptr_t)(v->tone + 0x178u);
        out[0] = v->first ? (v->first - s->log.proof.edge[0]) : 0u;
        out[1] = v->desc[16]; /* last IPU dur ticks */
        out[2] = ta[0];       /* min preview age ticks */
        out[3] = ta[1];       /* last preview age ticks */
        out[4] = ta[2];       /* sum preview age ms */
        out[5] = s->ctl.lff_picks;
        out[6] = v->desc[21]; /* flipped_cnt */
        out[7] = v->desc[22]; /* active_changed_cnt */
        return 0x2001u;
    }
    if (cmd == 18u) {
        if (arg0 != 0xffffffffu) {
            STORE(s->ipu_csc_mode, arg0 & 7u);
            STORE(s->ipu_skip_mode, (arg0 >> 4) & 3u);
            STORE(s->dual_jpg_mode, (arg0 >> 6) & 3u);
        }
        if (arg1 != 0xffffffffu) STORE(s->border_mode, arg1 & 3u);
        out[0] = LOAD(s->ipu_csc_mode) | (LOAD(s->ipu_skip_mode) << 4) | (LOAD(s->dual_jpg_mode) << 6);
        out[1] = LOAD(s->border_mode);
        out[2] = s->log.a_copy_ticks;
        out[3] = s->view.desc[17]; /* stall_tot */
        out[4] = s->view.desc[18]; /* bank1_en */
        out[5] = s->witness.late_count;
        out[6] = s->witness.confirmed;
        out[7] = s->witness.rejected;
        return 0x2001u;
    }
    if (cmd == 19u) {
        out[0] = s->ctl.j2_done_cnt;
        out[1] = s->ctl.j2_fallback_cnt;
        out[2] = LOAD(s->j2_last_rc);
        out[3] = LOAD(s->ipu_skip_used); /* active IPU skip_factor (4/2/1) */
        out[4] = LOAD(s->ui_cont_hits);
        out[5] = LOAD(s->cap_supp_hits);
        out[6] = LOAD(s->ipu_skip_mode);
        out[7] = LOAD(s->dual_jpg_mode);
        return 0x2001u;
    }
    return 0x201du;
}

__attribute__((used, noinline)) void observer_action(struct state *s, U row, volatile U *active_slot, const U *entries) {
    if (!s || !active_slot || row > 1u || !claim(&s->u_lock)) return;
    if (LOAD(s->wake)==4u) {unlock(&s->u_lock);return;}
    U p = read_phase(s);
    if (row == 0u && p == RECORDING && s->twof.stage >= TWOF_FAIL_ALLOC &&
        !s->twof.armed && !s->wake && software_idle()) {
        menu_action(s, 1u, active_slot);
        p = read_phase(s);
    }
    if (row == 0u && (p == OFF || ((p == FROZEN || p == SAVED) && !*active_slot && !s->twof.armed && !s->wake))) {
        if (!software_idle()) { s->status = ST_WAIT; }
        else if (!start_tasks(s, entries)) { s->status = ST_TASK_ERR; }
        else {
            s->active_ptr = active_slot;
            s->writer_seen = 0u;
            s->wake = 0u;
            s->contended[0] = s->contended[1] = 0u;
            memset(s->live, 0, sizeof(s->live));
            menu_action(s, 0u, active_slot);
            if (read_phase(s) == RECORDING) {
                unsigned pbi = 0u;
                if (find_free_batch_slot_from(LOAD(s->batch_hint), &pbi)) {
                    STORE(s->pre_batch_idx, pbi);
                    STORE(s->batch_hint, pbi + 1u);
                    STORE(s->pre_batch_ok, 1u);
                }
                view_arm(s, entries[8], (entries[9] + 63u) & ~63u);
                __atomic_store_n(&s->ticket, 1u, __ATOMIC_RELEASE);
            }
        }
    } else if (row == 1u && p == RECORDING && software_idle()) {
        U ticket = 1u;
        if (__atomic_compare_exchange_n(&s->ticket, &ticket, 0u, 0, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) {
            __atomic_store_n(active_slot, 0u, __ATOMIC_RELEASE);
            set_phase(s, OFF);
            s->status = ST_OFF;
        } else if (s->twof.stage >= TWOF_FAIL_ALLOC && !s->twof.armed) {
            menu_action(s, 1u, active_slot);
        }
    }
    unlock(&s->u_lock);
}


