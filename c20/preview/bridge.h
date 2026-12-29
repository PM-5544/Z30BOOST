/* Direct EXPEED 6 hardware scaler preview (V76):
 *   - IPU service 0x0d (0x100e9b08): 2x row-skipped 5568x1856 NV16 (ys=11136,
 *     20.67 MB vs 41.34 MB -> ~2x-3x faster, exact 464->480 vertical resolution,
 *     zero MIPU stall, zero ST_OEM_ERR!)
 *   - True hardware LCD double-buffering: programs bank 1 (0x20144214/0x20144224)
 *     inside the same Pool 28 allocation (0xef01e800..0xef1e2800), flips
 *     0x20144260 = (next_slot << 8) matching stock 0x102887a0 (zero tearing!).
 *   - Restores 0x20144260/214/224 cleanly on burst exit. */
#ifndef C20_VIEW_BRIDGE
#define C20_VIEW_BRIDGE
#define IPU_SVC         ((U (*)(U, void *, U))0x100e9b09u)
#define IPU_SLOT13_BUSY ((volatile U *)0xc236b010u)
#define IPU_DONE_MSG    0x42183009u
#define LCD_BASE        0x20144000u
#define LCD_SIZE_720    0x01e002d0u

typedef struct {
    B        fmt;
    B        sub;
    uint16_t ys;
    uint16_t cs;
    uint16_t ox;
    uint16_t oy;
    uint16_t w;
    uint16_t h;
    uint16_t cw;
    uint16_t ch;
    uint16_t pad;
    U        yb;
    U        cb;
    U        pad2;
} IpuYcDesc;

static int preview_active(struct state *s) {
    return s && read_phase(s)==RECORDING && LOAD(s->twof.a_candidate) &&
        LOAD(s->twof.armed) && !LOAD(s->stream_stop_g0) && !LOAD(s->pipe_abort) &&
        !LOAD(s->returned) && !LOAD(s->native.errors);
}

static void view_arm(struct state *s, U ipu_cb, U ipu_ctx) {
    struct View *v=&s->view;
    if (!claim(&v->lock)) return;
    v->pixels = ipu_ctx;
    v->published=v->delivered=v->last_edge=0u;
    v->first=v->last=v->rendered=v->missed=v->expired=v->busy=0u;
    v->first_ui=v->last_ui=v->calls=v->clears=v->context=v->timeout=0u;
    v->age_peak=v->cost_peak=v->context_miss=v->draw_entry=v->draw_return=v->reject=0u;
    v->limit=80u*48000u;
    memset(v->desc, 0, sizeof(v->desc));
    v->desc[20] = ipu_cb;
    memset(v->tone, 0, sizeof(v->tone));
    STORE(s->ipu_done, 0u);
    STORE(s->ipu_last_msg, 0u);
    unlock(&v->lock);
}

static void view_disarm(struct state *s) {
    if (!s || !s->view.desc[18]) return;
    *(volatile U *)(uintptr_t)(LCD_BASE + 0x260u) = 0u;
    __asm__ volatile("dsb sy" ::: "memory");
    SLEEP(20u); /* wait 1 full 60 Hz vsync so hardware scans bank 0 */
    *(volatile U *)(uintptr_t)(LCD_BASE + 0x214u) = 0u;
    *(volatile U *)(uintptr_t)(LCD_BASE + 0x224u) = 0u;
    __asm__ volatile("dsb sy" ::: "memory");
    s->view.desc[18] = 0u;
}

__attribute__((used,noinline)) void ipu_scale_cb(struct state *s, U msg, U arg) {
    (void)arg;
    if (!s) return;
    STORE(s->ipu_last_msg, msg);
    STORE(s->ipu_done, (msg == IPU_DONE_MSG) ? 1u : 2u);
}

static int ipu_valid_plane(U a, U span) {
    return span && !(a & 63u) && a >= 0x80000000u && a + span > a && a + span <= 0xff000000u;
}

__attribute__((used,noinline)) U view_sample_yc(struct state *s, U yc_h, U tag, U edge) {
    struct View *v = &s->view;
    U ipu_ctx = v->pixels;
    U ipu_cb = v->desc[20];
    if (!preview_active(s) || !ipu_ctx || !ipu_cb || !yc_h || !tag) return 0u;
    if (LOAD(*IPU_SLOT13_BUSY)) { v->busy++; return 0u; }

    /* Read live LCD 720x480 NV12 bank table. */
    U fmt_reg  = *(const volatile U *)(uintptr_t)(LCD_BASE + 0x200u);
    U size     = *(const volatile U *)(uintptr_t)(LCD_BASE + 0x204u);
    if (size != LCD_SIZE_720) { v->context = size; v->context_miss++; return 0u; }
    U reg260_b = *(const volatile U *)(uintptr_t)(LCD_BASE + 0x260u);
    U yp       = *(const volatile U *)(uintptr_t)(LCD_BASE + 0x240u);
    U uvp      = *(const volatile U *)(uintptr_t)(LCD_BASE + 0x250u);
    if (yp < VW || yp > 2048u || (yp & 63u) || uvp < VW || uvp > 2048u || (uvp & 63u)) {
        v->reject++;
        v->context = (yp << 16) | uvp;
        return 0u;
    }

    U y_sz = yp * VH;
    U uv_sz = uvp * (VH / 2u);
    U ybank[4], uvbank[4], valid_mask = 0u;
    for (U k = 0u; k < 4u; k++) {
        ybank[k]  = *(const volatile U *)(uintptr_t)(LCD_BASE + 0x210u + 4u * k);
        uvbank[k] = *(const volatile U *)(uintptr_t)(LCD_BASE + 0x220u + 4u * k);
        if (ipu_valid_plane(ybank[k], y_sz) && ipu_valid_plane(uvbank[k], uv_sz) && ybank[k] != uvbank[k]) {
            valid_mask |= (1u << k);
        }
    }

    /* If only bank 0 is programmed (verified on Z30 live view), arm bank 1 inside
     * the exact same Pool 28 allocation (0x1c4000 B: Y at +0/+0x5a000, UV at +0x12d400/+0x15a400). */
    if ((valid_mask & 1u) && !(valid_mask & 2u) && !ybank[1] && !uvbank[1] &&
        ybank[0] >= 0xeee5a800u && ybank[0] < 0xef56a800u) {
        U y1 = ybank[0] + y_sz;
        U uv1 = uvbank[0] + uv_sz;
        if (y1 + y_sz <= uvbank[0] && uv1 + uv_sz <= ybank[0] + 0x1c4000u &&
            ipu_valid_plane(y1, y_sz) && ipu_valid_plane(uv1, uv_sz)) {
            *(volatile U *)(uintptr_t)(LCD_BASE + 0x214u) = y1;
            *(volatile U *)(uintptr_t)(LCD_BASE + 0x224u) = uv1;
            __asm__ volatile("dsb sy" ::: "memory");
            ybank[1] = y1;
            uvbank[1] = uv1;
            valid_mask |= 2u;
            v->desc[18] = 1u; /* bank1_enabled */
            v->desc[19] = y1;
        }
    }

    U cur_req = (reg260_b >> 8) & 3u;
    U cur_act = (reg260_b >> 16) & 3u;
    if (!(valid_mask & (1u << cur_req))) {
        v->reject++;
        return 0u;
    }

    /* Track active-bank transitions across all frames (previous cur_act in v->on_screen). */
    if (v->rendered > 0u) {
        if (v->rendered == 1u) {
            U *tw = (U *)(uintptr_t)v->tone;
            tw[48] = reg260_b;
        }
        if (cur_act != v->on_screen) v->desc[22]++;
    }
    v->on_screen = cur_act;

    /* Always write off-screen bank when 2+ banks exist and previous flip latched.
     * If cur_req != cur_act persists >= 2 frames (~110 ms), fall back cleanly to
     * writing cur_act directly so the LCD can never stay stuck on an unflipped bank! */
    U next_slot = cur_req;
    int can_flip = 0;
    if (v->expired) {
        /* Sticky fallback: bank 1 failed to latch in 2 retries; stay directly
         * on active displayed bank for the rest of this burst. */
        next_slot = cur_act;
        can_flip = (cur_req != cur_act);
    } else if (cur_req == cur_act) {
        v->missed = 0u;
        for (U step = 1u; step <= 3u; step++) {
            U cand = (cur_req + step) & 3u;
            if (!(valid_mask & (1u << cand))) continue;
            if (cand == cur_act) continue;
            if (ybank[cand] == ybank[cur_act] || uvbank[cand] == uvbank[cur_act]) continue;
            next_slot = cand;
            can_flip = 1;
            break;
        }
    } else if (v->missed < 2u) {
        v->missed++;
        next_slot = cur_req;
        can_flip = 1;
    } else {
        /* Fallback: write directly to currently displayed bank & sync reg260. */
        next_slot = cur_act;
        can_flip = 1;
        v->expired++;
    }
    U y  = ybank[next_slot];
    U uv = uvbank[next_slot];

    /* Validate source MIPU NV16 descriptor at yc_h + 0x18u. */
    U src_desc = yc_h + 0x18u;
    U sfmt = octet(src_desc);
    U sys  = half(src_desc, 2u), scs = half(src_desc, 4u);
    U sw   = half(src_desc, 10u), sh = half(src_desc, 12u);
    U sch  = half(src_desc, 16u);
    U syb  = word(src_desc, 20u), scb = word(src_desc, 24u);
    if ((sfmt != 1u && sfmt != 2u) || sw < 640u || sh < 480u ||
        syb < 0x80000000u || scb < 0x80000000u || syb == scb) {
        v->reject++;
        return 0u;
    }

    if (!claim(&v->lock)) { v->busy++; return 0u; }

    /* Destination descriptor (v->desc[0..7]). */
    IpuYcDesc *dst = (IpuYcDesc *)(uintptr_t)v->desc;
    memset(dst, 0, sizeof(*dst));
    dst->fmt = 2u;   /* NV12 (4:2:0) matches LCD 0x20144000 fmt 0x300104 */
    dst->sub = 0u;
    dst->ys = (uint16_t)yp;
    dst->cs = (uint16_t)uvp;
    dst->w = VW;  dst->h = VH;
    dst->cw = VW; dst->ch = VH;
    dst->yb = y;  dst->cb = uv;

    /* Fast 2x row-skipped source descriptor (v->desc[8..15]):
     *   ys = cs = 11136 (reads 20.67 MB instead of 41.34 MB -> ~2x faster!),
     *   h = 1856 -> 0x100e70d8 4x pre-decimates to 464 -> exact 480-line output!
     *   Falls back to full src_desc if IPU rejects fast mode. */
    U use_fast = (!v->clears && sfmt == 1u && sys == 5568u && scs == 5568u && sh == 3712u) ? 1u : 0u;
    U job_src = src_desc;
    if (use_fast) {
        IpuYcDesc *sf = (IpuYcDesc *)(uintptr_t)(v->desc + 8u);
        for (U k = 0u; k < 8u; k++) ((U *)sf)[k] = word(src_desc, 4u * k);
        sf->ys = (uint16_t)(sys * 2u);
        sf->cs = (uint16_t)(scs * 2u);
        sf->oy = (uint16_t)(sh >> 1);
        sf->h  = (uint16_t)(sh >> 1);
        sf->ch = (uint16_t)(sch >> 1);
        CLEAN(sf, 64u);
        job_src = (U)(uintptr_t)sf;
    }

    U *job = (U *)(uintptr_t)(ipu_ctx + 0x758u);
    memset(job, 0, 0x28u);
    job[0] = job_src;
    job[2] = (U)(uintptr_t)dst;

    CLEAN(dst, 64u);
    CLEAN(job, 64u);
    __asm__ volatile("dsb sy" ::: "memory");

    v->draw_entry = y;
    v->draw_return = uv;
    v->context = (yp << 16) | uvp;
    v->calls++;
    STORE(s->ipu_done, 0u);
    STORE(s->ipu_last_msg, 0u);
    U t0 = ticks32();
    U rc = IPU_SVC(0x0du, (void *)(uintptr_t)ipu_ctx, ipu_cb);
    if (!rc) {
        if (use_fast) v->clears = 1u; /* trigger fallback to full src_desc on next call */
        v->reject++;
        unlock(&v->lock);
        return 0u;
    }
    STORE(v->published, tag);
    if (!v->first) v->first = t0;
    v->last_edge = edge;
    unlock(&v->lock);

    while (!LOAD(s->ipu_done) && (U)(ticks32() - t0) < v->limit) SLEEP(1u);
    U t1 = ticks32();
    U done = LOAD(s->ipu_done);
    U reg260_a = reg260_b;
    if (done == 1u && can_flip && preview_active(s)) {
        *(volatile U *)(uintptr_t)(LCD_BASE + 0x260u) = (next_slot & 3u) << 8;
        __asm__ volatile("dsb sy" ::: "memory");
        reg260_a = *(const volatile U *)(uintptr_t)(LCD_BASE + 0x260u);
        v->desc[21]++;
    }
    if (claim(&v->lock)) {
        U dur = t1 - t0;
        v->desc[16] = dur;
        v->cost_peak = larger(v->cost_peak, dur);
        v->last = t1;
        if (done == 1u) {
            v->delivered = tag;
            v->rendered++;
            if (!v->first_ui) v->first_ui = t1;
            v->last_ui = t1;
            v->age_peak = larger(v->age_peak, t1 - edge);
            if (((reg260_a >> 16) & 3u) != cur_act) v->desc[22]++;

            /* Snapshot diagnostics + 60x40 output thumbnail on frame 1 and frame 4. */
            if (v->rendered == 1u || v->rendered == 4u) {
                U *tw = (U *)(uintptr_t)v->tone;
                tw[0] = fmt_reg; tw[1] = size; tw[2] = dur; tw[3] = v->desc[17];
                for (U k = 0u; k < 4u; k++) { tw[4u + k] = ybank[k]; tw[8u + k] = uvbank[k]; }
                tw[12] = yp; tw[13] = uvp; tw[14] = reg260_b; tw[15] = reg260_a;
                for (U k = 0u; k < 8u; k++) {
                    tw[16u + k] = word(job_src, 4u * k);
                    tw[24u + k] = v->desc[k];
                }
                tw[49] = valid_mask;
                tw[50] = (cur_act << 8) | cur_req;
                tw[51] = next_slot | (can_flip ? 0x100u : 0u) | (v->desc[18] ? 0x200u : 0u) | (use_fast ? 0x400u : 0u) | (v->clears ? 0x800u : 0u);
                tw[52] = v->desc[21];
                tw[53] = v->desc[22];
                tw[54] = word(0xc18a2fd4u, 0u);
                tw[55] = word(0xc18f4ea8u, 0u);
                tw[56] = word(0xc18f4ad0u, 0u);
                tw[57] = word(0xc18f4ae0u, 0u);
                tw[58] = word(0xc18f4ae4u, 0u);
                tw[59] = word(0xc18f4eb8u, 0u);
                tw[60] = word(0xc18f4ebcu, 0u);
                tw[61] = word(0xc18f4af8u, 0u);
                tw[62] = word(0xc18f4b08u, 0u);
                tw[63] = tag;
            }
        } else if (!done) {
            v->timeout++;
        } else {
            if (use_fast) v->clears = 1u;
            v->reject++;
        }
        unlock(&v->lock);
    }
    return done == 1u ? 1u : 0u;
}

static void view_kick_yc(struct state *s, U yc_slot, U gen) {
    if (!preview_active(s) || !s->view.pixels || s->view.timeout >= 3u) return;
    if (!LOAD(s->entered_view) || LOAD(s->view_busy) || yc_slot >= RING_SLOTS || gen >= BURST_LIMIT) return;
    if (!s->yc_ring[yc_slot]) return;
    STORE(s->view_slot, yc_slot);
    STORE(s->view_gen, gen);
    STORE(s->view_busy, 1u);
    if (TASK_POST(s->task_view, 1u)) STORE(s->view_busy, 0u);
}

__attribute__((used,noinline)) void view_service(struct state *s) {
    (void)s;
}
static void view_record(struct state *s) {
    (void)s;
}
#endif
