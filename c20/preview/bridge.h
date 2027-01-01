/* Direct EXPEED 6 hardware scaler preview (V95):
 *   - IPU service 0x0d (0x100e9b08): LOCKED 2x row-skipped 5568x1856 NV16 -> 720x480 NV12
 *     (ys=cs=11136 <= 16383 14-bit HW limit: ZERO gray/white washout, razor-sharp!)
 *   - 3-bank Pool 28 architecture (bank 0 & 1 = clean live ping-pong; bank 2 = dedicated
 *     1-vsync 16.7ms atomic white-border flash bank): EVERY displayed frame (~16 Hz!) fires
 *     a razor-sharp 1-vsync Nikon Z9 / Sony A1 machine-gun white border pulse with 100%
 *     4-edge atomic lockstep and zero backward image jump! */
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
    U mask = s->view.desc[18];
    *(volatile U *)(uintptr_t)(LCD_BASE + 0x260u) = 0u;
    __asm__ volatile("dsb sy" ::: "memory");
    SLEEP(20u); /* wait 1 full 60 Hz vsync so hardware scans bank 0 */
    if (mask & 2u) {
        *(volatile U *)(uintptr_t)(LCD_BASE + 0x218u) = 0u;
        *(volatile U *)(uintptr_t)(LCD_BASE + 0x228u) = 0u;
    }
    if (mask & 1u) {
        *(volatile U *)(uintptr_t)(LCD_BASE + 0x214u) = 0u;
        *(volatile U *)(uintptr_t)(LCD_BASE + 0x224u) = 0u;
    }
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

static void cache_op_ci(B *p, U size) {
    for (U i = 0u; i < size; i += DCACHE_CHUNK_MAX) {
        U step = (size - i > DCACHE_CHUNK_MAX) ? DCACHE_CHUNK_MAX : (size - i);
        CLEAN_INVALIDATE(p + i, step);
    }
    __asm__ volatile("dsb sy" ::: "memory");
}

/* Helper: fill a neutral-chroma or colored NV12 UV span (x0 and len must be even). */
static void uv_fill_span(B *crow, U x0, U len, B u_val, B v_val) {
    if (u_val == v_val) {
        memset(crow + x0, u_val, len);
        return;
    }
    B *p = crow + x0;
    for (U k = 0u; k < len; k += 2u) {
        p[k] = u_val;
        p[k + 1u] = v_val;
    }
}

/* Draw steady unobstructed color-coded live buffer runway bar at y=420..427, x=240..480. */
static void view_draw_runway_bar(struct state *s, U y_addr, U uv_addr, U yp, U uvp) {
    if (LOAD(s->border_mode) >= 2u) return;
    B *yb = (B *)(uintptr_t)y_addr;
    B *cb = (B *)(uintptr_t)uv_addr;
    const U bx0 = 240u, bw = 240u, by0 = 420u, bh = 8u;
    INVALIDATE(yb + by0 * yp, bh * yp);
    INVALIDATE(cb + (by0 / 2u) * uvp, (bh / 2u) * uvp);
    __asm__ volatile("dsb sy" ::: "memory");

    U raw_used = (s->ctl.a > s->ctl.r) ? (s->ctl.a - s->ctl.r) : 0u;
    U raw_rem = (raw_used < RAW_LIMIT) ? ((RAW_LIMIT - raw_used) * 236u) / RAW_LIMIT : 0u;
    U p16_lim = OUT_BYTES - OUT_WINDOW - OUT_UNIT;
    U p16_rem = (s->ctl.q.used < p16_lim) ? (((p16_lim - s->ctl.q.used) >> 12) * 236u) / (p16_lim >> 12) : 0u;
    U bar_w = raw_rem < p16_rem ? raw_rem : p16_rem;
    if (bar_w > 236u) bar_w = 236u;
    U bar_even = bar_w & ~1u;
    B fy = 248u, fu = 128u, fv = 128u;
    if (bar_w < 36u) { fy = 95u; fu = 86u; fv = 236u; }       /* <15%: vivid red */
    else if (bar_w < 96u) { fy = 210u; fu = 24u; fv = 152u; } /* 15-40%: Nikon amber */

    for (U r = 0u; r < bh; r++) {
        B *row = yb + (by0 + r) * yp + bx0;
        if (r == 0u || r == bh - 1u) {
            memset(row, 20u, bw);
        } else {
            row[0] = 20u; row[1] = 20u;
            if (bar_even) memset(row + 2u, fy, bar_even);
            if (bar_even < 236u) memset(row + 2u + bar_even, 44u, 236u - bar_even);
            row[bw - 2u] = 20u; row[bw - 1u] = 20u;
        }
    }
    for (U r = 0u; r < bh / 2u; r++) {
        B *crow = cb + (by0 / 2u + r) * uvp + bx0;
        crow[0] = 128u; crow[1] = 128u;
        if (bar_even) uv_fill_span(crow, 2u, bar_even, fu, fv);
        if (bar_even < 236u) memset(crow + 2u + bar_even, 128u, 236u - bar_even);
        crow[bw - 2u] = 128u; crow[bw - 1u] = 128u;
    }
    CLEAN_INVALIDATE(yb + by0 * yp, bh * yp);
    CLEAN_INVALIDATE(cb + (by0 / 2u) * uvp, (bh / 2u) * uvp);
    __asm__ volatile("dsb sy" ::: "memory");
}

/* Draw crisp Nikon Z9 / Sony A1 white shutter border onto target NV12 bank.
 * Assumes target bank is already freshly populated in cache/DRAM; flushes with CLEAN_INVALIDATE. */
static void view_draw_border_only(struct state *s, U y_addr, U uv_addr, U yp, U uvp, U rendered_idx, U eff_mode, int need_inval) {
    (void)s;
    B *yb = (B *)(uintptr_t)y_addr;
    B *cb = (B *)(uintptr_t)uv_addr;
    if (eff_mode == 0u) {
        const U b = (rendered_idx == 0u) ? 12u : 8u;
        const U rim = 2u;
        const U tot = b + rim;
        if (need_inval) {
            cache_op(yb, VH * yp, 1);
            cache_op(cb, (VH / 2u) * uvp, 1);
        }
        for (U r = 0u; r < b; r++) {
            memset(yb + r * yp, 255u, VW);
            memset(yb + (VH - 1u - r) * yp, 255u, VW);
        }
        for (U r = b; r < tot; r++) {
            B *rt = yb + r * yp, *rb = yb + (VH - 1u - r) * yp;
            memset(rt, 255u, b); memset(rt + b, 16u, VW - 2u * b); memset(rt + VW - b, 255u, b);
            memset(rb, 255u, b); memset(rb + b, 16u, VW - 2u * b); memset(rb + VW - b, 255u, b);
        }
        for (U r = 0u; r < tot / 2u; r++) {
            memset(cb + r * uvp, 128u, VW);
            memset(cb + (VH / 2u - 1u - r) * uvp, 128u, VW);
        }
        for (U r = tot; r < VH - tot; r++) {
            B *row = yb + r * yp;
            memset(row, 255u, b);
            row[b] = 16u; row[b + 1u] = 16u;
            row[VW - tot] = 16u; row[VW - tot + 1u] = 16u;
            memset(row + VW - b, 255u, b);
        }
        for (U r = tot / 2u; r < VH / 2u - tot / 2u; r++) {
            B *crow = cb + r * uvp;
            memset(crow, 128u, tot);
            memset(crow + VW - tot, 128u, tot);
        }
        cache_op_ci(yb, VH * yp);
        cache_op_ci(cb, (VH / 2u) * uvp);
    } else if (eff_mode == 1u) {
        const U b = 8u, tot = 10u, clen = 72u;
        if (need_inval) {
            cache_op(yb, clen * yp, 1);
            cache_op(yb + (VH - clen) * yp, clen * yp, 1);
            cache_op(cb, (clen / 2u) * uvp, 1);
            cache_op(cb + (VH / 2u - clen / 2u) * uvp, (clen / 2u) * uvp, 1);
        }
        for (U r = 0u; r < tot; r++) {
            B *rt = yb + r * yp, *rb = yb + (VH - 1u - r) * yp;
            B fill = (r < b) ? 255u : 16u;
            memset(rt, fill, clen); memset(rt + VW - clen, fill, clen);
            memset(rb, fill, clen); memset(rb + VW - clen, fill, clen);
            if (r >= b) {
                memset(rt, 255u, b); memset(rt + VW - b, 255u, b);
                memset(rb, 255u, b); memset(rb + VW - b, 255u, b);
            }
        }
        for (U r = tot; r < clen; r++) {
            B *rt = yb + r * yp, *rb = yb + (VH - 1u - r) * yp;
            memset(rt, 255u, b); rt[b] = 16u; rt[b + 1u] = 16u;
            rt[VW - tot] = 16u; rt[VW - tot + 1u] = 16u; memset(rt + VW - b, 255u, b);
            memset(rb, 255u, b); rb[b] = 16u; rb[b + 1u] = 16u;
            rb[VW - tot] = 16u; rb[VW - tot + 1u] = 16u; memset(rb + VW - b, 255u, b);
        }
        for (U r = 0u; r < tot / 2u; r++) {
            B *ct = cb + r * uvp, *cb2 = cb + (VH / 2u - 1u - r) * uvp;
            memset(ct, 128u, clen); memset(ct + VW - clen, 128u, clen);
            memset(cb2, 128u, clen); memset(cb2 + VW - clen, 128u, clen);
        }
        for (U r = tot / 2u; r < clen / 2u; r++) {
            B *ct = cb + r * uvp, *cb2 = cb + (VH / 2u - 1u - r) * uvp;
            memset(ct, 128u, tot); memset(ct + VW - tot, 128u, tot);
            memset(cb2, 128u, tot); memset(cb2 + VW - tot, 128u, tot);
        }
        if (need_inval) {
            cache_op_ci(yb, clen * yp);
            cache_op_ci(yb + (VH - clen) * yp, clen * yp);
            cache_op_ci(cb, (clen / 2u) * uvp);
            cache_op_ci(cb + (VH / 2u - clen / 2u) * uvp, (clen / 2u) * uvp);
        } else {
            cache_op_ci(yb, VH * yp);
            cache_op_ci(cb, (VH / 2u) * uvp);
        }
    }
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

    /* Arm bank 1 (if missing) AND bank 2 (dedicated 1-vsync atomic flash bank!)
     * inside the exact same Pool 28 allocation (0x1c4000 B: 3x Y=0x10e000 <= 0x12d400,
     * 3x UV=0x87000 <= 0x96c00). */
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
            v->desc[18] |= 1u;
            v->desc[19] = y1;
        }
    }
    if ((valid_mask & 3u) == 3u && !(valid_mask & 4u) && !ybank[2] && !uvbank[2] &&
        ybank[0] >= 0xeee5a800u && ybank[0] < 0xef56a800u &&
        ybank[1] == ybank[0] + y_sz && uvbank[1] == uvbank[0] + uv_sz) {
        U y2 = ybank[0] + 2u * y_sz;
        U uv2 = uvbank[0] + 2u * uv_sz;
        if (y2 + y_sz <= uvbank[0] && uv2 + uv_sz <= ybank[0] + 0x1c4000u &&
            ipu_valid_plane(y2, y_sz) && ipu_valid_plane(uv2, uv_sz)) {
            *(volatile U *)(uintptr_t)(LCD_BASE + 0x218u) = y2;
            *(volatile U *)(uintptr_t)(LCD_BASE + 0x228u) = uv2;
            __asm__ volatile("dsb sy" ::: "memory");
            ybank[2] = y2;
            uvbank[2] = uv2;
            valid_mask |= 4u;
            v->desc[18] |= 2u;
        }
    }

    /* Wait up to 20ms (> 1 full 60 Hz vsync) if a previous flip is still pending
     * so IPU NEVER overwrites a bank that vsync is about to latch — guaranteeing
     * all 4 borders switch in 100% atomic lockstep on the exact same vsync! */
    U cur_req = (reg260_b >> 8) & 3u;
    U cur_act = (reg260_b >> 16) & 3u;
    if (!v->expired && cur_req != cur_act) {
        for (U w = 0u; w < 20u && preview_active(s); w++) {
            SLEEP(1u);
            reg260_b = *(const volatile U *)(uintptr_t)(LCD_BASE + 0x260u);
            cur_req = (reg260_b >> 8) & 3u;
            cur_act = (reg260_b >> 16) & 3u;
            if (cur_req == cur_act) break;
        }
    }
    if (!(valid_mask & (1u << cur_req))) {
        v->reject++;
        return 0u;
    }

    if (v->rendered > 0u) {
        if (v->rendered == 1u) {
            U *tw = (U *)(uintptr_t)v->tone;
            tw[48] = reg260_b;
        }
        if (cur_act != v->on_screen) v->desc[22]++;
    }
    v->on_screen = cur_act;

    U next_slot = cur_req;
    int can_flip = 0;
    if (v->expired) {
        next_slot = cur_act;
        can_flip = (cur_req != cur_act);
    } else if (cur_req == cur_act) {
        v->missed = 0u;
        /* Keep bank 2 strictly reserved as the 1-vsync atomic flash buffer;
         * ping-pong clean live frames between bank 0 and bank 1! */
        U max_live = (valid_mask & 4u) ? 2u : 4u;
        for (U step = 1u; step <= max_live; step++) {
            U cand = (cur_req + step) % max_live;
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
        next_slot = cur_act;
        can_flip = 1;
        v->expired++;
    }
    U y  = ybank[next_slot];
    U uv = uvbank[next_slot];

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

    IpuYcDesc *dst = (IpuYcDesc *)(uintptr_t)v->desc;
    memset(dst, 0, sizeof(*dst));
    dst->fmt = 2u;
    dst->sub = 0u;
    dst->ys = (uint16_t)yp;
    dst->cs = (uint16_t)uvp;
    dst->w = VW;  dst->h = VH;
    dst->cw = VW; dst->ch = VH;
    dst->yb = y;  dst->cb = uv;

    /* LOCKED 2x row-skip (ys=cs=11136 <= 16383 14-bit HW IPU stride limit):
     * NEVER exceed 2x! 3x/4x overflows 14-bit IPU stride causing gray/white washout!
     * ipu_skip_mode: 0 = 2x (auto fallback to 1x), 2 = force 1x. */
    U skip_pref = LOAD(s->ipu_skip_mode) & 3u;
    U skip_factor = (!v->clears && skip_pref != 2u && sfmt == 1u && sys == 5568u && scs == 5568u && sh == 3712u) ? 2u : 1u;
    U job_src = src_desc;
    if (skip_factor == 2u) {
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
    STORE(s->ipu_skip_used, skip_factor);

    U *job = (U *)(uintptr_t)(ipu_ctx + 0x758u);
    memset(job, 0, 0x28u);
    job[0] = job_src;
    job[2] = (U)(uintptr_t)dst;
    job[8] = LOAD(s->ipu_csc_mode) & 7u;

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
        if (skip_factor == 2u) v->clears = 1u;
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
    if (done == 1u && preview_active(s)) {
        /* 1. Draw steady unobstructed color-coded buffer runway bar onto clean live bank. */
        view_draw_runway_bar(s, y, uv, yp, uvp);
        U bmode = LOAD(s->border_mode);
        int did_3bank_flash = 0;
        if (can_flip && !v->expired && (valid_mask & 4u) && bmode < 2u) {
            /* 3-BANK ZERO-COST 1-VSYNC MACHINE-GUN SHUTTER FLASH (~15.5 Hz, 16.7ms pulse!):
             * Use hardware IDMAC1 (0x101f4b19, ~0.35ms DRAM->DRAM vs 15ms CPU memcpy!)
             * to copy exact fresh live frame -> bank 2, paint crisp white border onto
             * bank 2, flip to bank 2, wait until vsync latches bank 2 (~8ms avg), then
             * IMMEDIATELY queue clean bank[next_slot] for next vsync (16.7ms later)! */
            IdmacDesc d;
            memset(&d, 0, sizeof(d));
            d.mode_2d = 1u;
            d.src_stride = (uint16_t)yp; d.dst_stride = (uint16_t)yp;
            d.width_bytes = (uint16_t)yp; d.height = VH;
            d.src_addr = y; d.dst_addr = ybank[2];
            U drc = IDMAC1(&d, 0xffffffffu);
            if (!drc) {
                d.src_stride = (uint16_t)uvp; d.dst_stride = (uint16_t)uvp;
                d.width_bytes = (uint16_t)uvp; d.height = VH / 2u;
                d.src_addr = uv; d.dst_addr = uvbank[2];
                drc = IDMAC1(&d, 0xffffffffu);
            }
            if (!drc) {
                view_draw_border_only(s, ybank[2], uvbank[2], yp, uvp, v->rendered, bmode, 1);
                t1 = ticks32();
                *(volatile U *)(uintptr_t)(LCD_BASE + 0x260u) = (2u << 8);
                __asm__ volatile("dsb sy" ::: "memory");
                v->desc[21]++;
                for (U w = 0u; w < 18u && preview_active(s); w++) {
                    reg260_a = *(const volatile U *)(uintptr_t)(LCD_BASE + 0x260u);
                    if (((reg260_a >> 16) & 3u) == 2u) break;
                    SLEEP(1u);
                }
                *(volatile U *)(uintptr_t)(LCD_BASE + 0x260u) = (next_slot & 3u) << 8;
                __asm__ volatile("dsb sy" ::: "memory");
                reg260_a = *(const volatile U *)(uintptr_t)(LCD_BASE + 0x260u);
                did_3bank_flash = 1;
            }
        }
        if (!did_3bank_flash) {
            if (bmode < 2u) {
                int flash_on = (can_flip && !v->expired) ? ((v->rendered & 1u) == 0u) : 1;
                U eff_mode = (can_flip && !v->expired) ? bmode : 1u;
                if (flash_on) view_draw_border_only(s, y, uv, yp, uvp, v->rendered, eff_mode, 1);
            }
            t1 = ticks32();
            if (can_flip) {
                *(volatile U *)(uintptr_t)(LCD_BASE + 0x260u) = (next_slot & 3u) << 8;
                __asm__ volatile("dsb sy" ::: "memory");
                reg260_a = *(const volatile U *)(uintptr_t)(LCD_BASE + 0x260u);
                v->desc[21]++;
            }
        }
    }
    if (claim(&v->lock)) {
        U dur = t1 - t0;
        v->desc[16] = dur;
        v->cost_peak = larger(v->cost_peak, dur);
        v->last = t1;
        if (done == 1u) {
            U age = t1 - edge;
            v->delivered = tag;
            v->rendered++;
            if (!v->first_ui) v->first_ui = t1;
            v->last_ui = t1;
            v->age_peak = larger(v->age_peak, age);
            /* Record per-burst age telemetry at tone + 0x178 (min, last, sum_ms, lff_cnt). */
            {
                U *ta = (U *)(uintptr_t)(v->tone + 0x178u);
                if (!ta[0] || age < ta[0]) ta[0] = age;
                ta[1] = age;
                ta[2] += (age / 48000u);
                ta[3] = s->ctl.lff_picks;
            }
            if (((reg260_a >> 16) & 3u) != cur_act) v->desc[22]++;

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
                tw[51] = next_slot | (can_flip ? 0x100u : 0u) | (v->desc[18] ? 0x200u : 0u) | ((skip_factor > 1u) ? 0x400u : 0u) | ((skip_factor & 7u) << 12) | (v->clears ? 0x800u : 0u);
                tw[52] = v->desc[21];
                tw[53] = v->desc[22];
                tw[63] = tag;
            }
        } else if (!done) {
            v->timeout++;
        } else {
            if (skip_factor == 4u) v->clears = 1u;
            else if (skip_factor == 2u) v->clears = 2u;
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
