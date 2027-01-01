#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <assert.h>
#include "stream/controller.h"

static void run_case(const char *name, double j1_ms, double j2_ms, double mipu_ms, double ipu_ms,
                     double sd_mbps, uint32_t j2_mode, int inject_j2_err) {
    Control ctl;
    memset(&ctl, 0, sizeof(ctl));
    assert(jq_init(&ctl.q, 0xd4e00000u, 0u));
    ctl.template_ready = 1;
    ctl.jpg2_addr = 0xe4a00000u;
    ctl.jpg2_mode = j2_mode;

    const double TICK_MS = 48000.0;
    uint64_t t_cap = 0, t_m = UINT64_MAX, t_j = UINT64_MAX, t_j2 = UINT64_MAX, t_tail = UINT64_MAX, t_sd = UINT64_MAX, t_ipu = UINT64_MAX;
    Command cm = {0}, cj = {0}, cj2 = {0}, ct = {0}, csd = {0};
    int view_busy = 0, view_gen = -1;
    uint64_t view_start_edge = 0;
    double age_sum = 0, age_max = 0, age_last = 0;
    int view_cnt = 0;
    uint64_t frame_edge[BURST_LIMIT] = {0};
    uint8_t written[BURST_LIMIT] = {0};
    int cap_next = 0, stopped = 0, err_injected = 0;

    for (int iter = 0; iter < 500000; iter++) {
        uint64_t now = UINT64_MAX;
        if (!stopped && cap_next < 100 && t_cap < now) now = t_cap;
        if (t_m < now) now = t_m;
        if (t_j < now) now = t_j;
        if (t_j2 < now) now = t_j2;
        if (t_tail < now) now = t_tail;
        if (t_sd < now) now = t_sd;
        if (t_ipu < now) now = t_ipu;
        if (now == UINT64_MAX) break;

        if (!stopped && cap_next < 100 && now == t_cap) {
            uint32_t sl = cap_next ? alloc_free_raw_slot(&ctl, (uint32_t)cap_next % RAW_COUNT, 1) : 0u;
            uint64_t due = phase((uint32_t)cap_next);
            int ok = admit_slot(&ctl, due, 1, 1, sl);
            if (!ok) { stopped = 1; }
            else {
                frame_edge[cap_next] = due;
                complete_slot(&ctl, READY, (uint32_t)cap_next, sl, 0, 1, (uint32_t)cap_next);
                cap_next++;
                if (cap_next < 100) t_cap = phase((uint32_t)cap_next);
                else { stopped = 1; ctl.stop = 1; plan_handoff(&ctl); }
            }
        }
        if (now == t_ipu) {
            t_ipu = UINT64_MAX;
            view_busy = 0;
            double age = (double)(now - view_start_edge) / TICK_MS;
            age_sum += age;
            if (age > age_max) age_max = age;
            age_last = age;
            view_cnt++;
            (void)view_gen;
        }
        if (now == t_m) {
            t_m = UINT64_MAX;
            if (!view_busy && ctl.mode == FAST) {
                view_busy = 1;
                view_gen = (int)cm.gen;
                view_start_edge = frame_edge[cm.gen];
                t_ipu = now + (uint64_t)(ipu_ms * TICK_MS);
            }
            complete_slot(&ctl, M_DONE, cm.gen, cm.addr, 0, 1, cm.seq);
            complete_slot(&ctl, M_RETIRED, cm.gen, cm.slot, 0, 1, cm.seq);
        }
        if (now == t_j) {
            t_j = UINT64_MAX;
            uint32_t sz = 5000000u;
            complete_slot(&ctl, J_DONE, cj.gen, cj.slot, sz, 1, cj.seq);
        }
        if (now == t_j2) {
            t_j2 = UINT64_MAX;
            int ok = 1;
            if (inject_j2_err && !err_injected) { ok = 0; err_injected = 1; }
            complete_slot(&ctl, J2_DONE, cj2.gen, cj2.slot, ok ? 4950000u : 0u, (uint32_t)ok, 0u);
        }
        if (now == t_tail) {
            t_tail = UINT64_MAX;
            complete_slot(&ctl, J2_COMMIT, ct.gen, 0u, ct.n, 1u, ct.seq);
        }
        if (now == t_sd) {
            t_sd = UINT64_MAX;
            assert(!written[csd.gen]);
            written[csd.gen] = 1;
            complete_slot(&ctl, FILE_CLOSED, csd.gen, 0u, csd.n, 1u, csd.seq);
        }

        /* Handle BARRIER -> SUSTAIN handoff once FAST engines drain */
        if (ctl.mode == BARRIER && !ctl.active && ctl.j == ctl.m && !ctl.j2_pending_n) {
            ctl.mode = SUSTAIN;
            ctl.jpg2_addr = 0u; /* freed before OEM handoff */
        }

        ctl.prefer_latest = (ctl.mode == FAST) ? 1u : 0u;
        for (int k = 0; k < 6; k++) {
            Command c = issue(&ctl, now);
            if (!c.type) break;
            if (c.type == START_M) { cm = c; t_m = now + (uint64_t)(mipu_ms * TICK_MS); }
            else if (c.type == START_J) {
                cj = c;
                double d = (c.seq == 0) ? 105.0 : j1_ms;
                t_j = now + (uint64_t)(d * TICK_MS);
            } else if (c.type == START_J2) {
                cj2 = c;
                t_j2 = now + (uint64_t)(j2_ms * TICK_MS);
            } else if (c.type == START_TAIL) {
                ct = c;
                t_tail = now + (uint64_t)(2.2 * TICK_MS);
            } else if (c.type == START_SD) {
                csd = c;
                double d = ((double)c.n / (sd_mbps * 1048576.0)) * 1000.0;
                t_sd = now + (uint64_t)(d * TICK_MS);
            }
        }
        assert(!ctl.error);
    }
    assert(ctl.w == ctl.a && ctl.r == ctl.a && ctl.j == ctl.a && !ctl.q.used && !ctl.q.pending);
    for (uint32_t g = 0; g < ctl.a; g++) assert(written[g] == 1);
    printf("[%s] frames=%u/100 (%.2fs) maxraw=%u maxyc=%u maxjpg=%u j2=%u fb=%u lff=%u wraps=%u | "
           "VIEW: cnt=%d avg=%.1fms max=%.1fms last=%.1fms\n",
           name, ctl.a, ctl.a / 20.0, ctl.maxraw, ctl.maxyc, ctl.maxjpeg,
           ctl.j2_done_cnt, ctl.j2_fallback_cnt, ctl.lff_picks, ctl.q.switches,
           view_cnt, view_cnt ? age_sum / view_cnt : 0.0, age_max, age_last);
}

int main(void) {
    run_case("Normal 4xIPU + AdaptJ2", 53.0, 78.0, 55.0, 22.0, 38.0, 0, 0);
    run_case("HeavyDetail 65msJ1 + AdaptJ2", 65.0, 82.0, 55.0, 22.0, 38.0, 0, 0);
    run_case("HeavyDetail 65msJ1 + AlwaysJ2", 65.0, 82.0, 55.0, 22.0, 38.0, 1, 0);
    run_case("J2 Error Fallback Test", 65.0, 82.0, 55.0, 22.0, 38.0, 1, 1);
    run_case("Single J1 Only (A/B)", 65.0, 82.0, 55.0, 44.0, 38.0, 2, 0);
    return 0;
}
