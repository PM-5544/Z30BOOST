/* TG87 is a timestamp at interrupt entry. Retain its actual value.
 * A late observation can be provisionally associated with an exposure
 * only on a unique, on-phase TG86; publishing the RAW additionally
 * requires an independent, on-phase readout-end observation. */
#ifndef PHASE_WITNESS_H
#define PHASE_WITNESS_H
#define LATE_OBS_MAX   (40u*48u)
#define IRQ_STALL_MAX  (120u*48u)
#define PRE_OBS_TOL    (10u*48u)
#define IRQ_OBS_TOL    (100u*48u)
#define END_TOL        (20u*48u)
#define END_OFFSET     (26785u*48u)
static U64 separation(U64 x,U64 y) {return x>y ? x-y : y-x;}
static int singleton_pair(struct state *s,U64 lower,U64 upper,U64 pre,U64 edge) {
    U n=LOAD(s->tg_seq),a=0,b=0;
    for (U i=n>CAP_TG ? n-CAP_TG:0;i<n;i++) {
        const struct irq_event *r=&s->tg_ring[i&(CAP_TG-1)];
        U64 t=((U64)r->hi<<32)|r->lo;
        if (t<=lower || t>upper) continue;
        if (r->seq!=i) return 0;
        if ((r->tag&65535u)==86u && r->raw0==0x403u) { if(t!=pre)return 0; ++a; }
        if ((r->tag&65535u)==87u && (r->raw0&0x80u)) { if(t!=edge)return 0; ++b; }
    }
    return a==1u && b==1u && !LOAD(s->irq_contended);
}

static int deny_late(struct state *s,U reason) {
    ++s->witness.rejected; s->witness.result=reason;
    return 0;
}

static void witness_note_pre(struct state *s,U i,U64 edge,U gap) {
    struct PhaseWitness *w=&s->witness;
    if (!gap || gap-1u<60u*48u || gap-1u>160u*48u || LOAD(s->irq_contended)) return;
    U64 pre_base=(edge-(gap-1u))-phase(i);
    if (!w->pre_min_ok || pre_base<w->pre_min) {
        w->pre_min=pre_base;
        w->pre_min_ok=1u;
    }
}

static int provisional_edge(struct state *s,U i,U64 due,U64 edge,U64 irq,U gap,
                            U64 launch,U64 last_end,U64 *age) {
    struct PhaseWitness *w=&s->witness;
    struct twof_ctrl *f=&s->twof;
    U gap0=s->log.pre_gap[0];
    w->index=i; w->actual=edge; w->notice=irq;
    if (!i || edge<=due || edge-due>IRQ_STALL_MAX || w->pending)
        return deny_late(s,1u);
    if (!gap0 || !gap || gap0-1u<60u*48u || gap0-1u>130u*48u ||
        gap-1u>160u*48u) return deny_late(s,2u);
    U64 pre0=f->t_tg1-(gap0-1u), pre=edge-(gap-1u);
    /* ISR timestamps are causally delayed (>= 0). Anchor to the earliest
     * observed on-phase TG86 baseline so a single delayed frame-0 TG86 ISR
     * does not cause false phase rejection on a later delayed TG87. */
    U64 pre_ref=w->pre_min_ok ? w->pre_min : pre0;
    int normal_late = (edge-due<=LATE_OBS_MAX) && (gap-1u>=60u*48u) &&
                      (separation(pre-pre_ref,phase(i))<=PRE_OBS_TOL);
    /* Strict hardware-corroborated IRQ-stall path (verified on vh76/vh84/vh88 where
     * TG86+TG87 were delayed together by 40-90 us while hardware DMA END stayed exact
     * within +-1.85 us): requires finite <=120 us bound, causal non-early TG86, exact
     * singleton TG86+TG87 pair, on-phase IRQ96, on-phase prior DMA END, AND subsequent
     * confirm_end() verification of this frame's own DMA END within END_TOL (20 us). */
    int irq_stall = !normal_late && (gap-1u>0u) &&
                    (pre<=edge) && (pre+PRE_OBS_TOL>=pre_ref+phase(i)) &&
                    (pre<=pre_ref+phase(i)+IRQ_STALL_MAX);
    if (pre<=launch || pre<=pre_ref || (!normal_late && !irq_stall) ||
        !singleton_pair(s,launch,irq,pre,edge)) return deny_late(s,3u);
    if (irq<=edge || irq-edge<1000u*48u || irq-edge>1700u*48u ||
        separation(irq,f->t_irq96_a+phase(i))>IRQ_OBS_TOL ||
        LOAD(f->irq96_b30_cnt)!=i+1u || LOAD(f->queued)!=i+1u ||
        f->active_index!=i || f->reserved || LOAD(s->pipe_abort))
        return deny_late(s,4u);
    if (!last_end || last_end>=pre ||
        separation(last_end,f->t_tg1+phase(i-1u)+END_OFFSET)>END_TOL)
        return deny_late(s,5u);
    w->pending=i+1u; w->pre0=pre_ref; w->prior_end=last_end; w->due=due;
    w->result=0u;
    U *m=s->log.cross[15u+(w->late_count&7u)];
    m[0]=i;m[1]=(U)due;m[2]=(U)edge;m[3]=(U)pre;m[4]=(U)irq;m[5]=(U)last_end;
    m[6]=m[7]=0u;
    ++w->late_count;
    *age=normal_late ? (pre-pre_ref) : (due-f->t_tg1);
    return 1;
}
/* This runs before releasing the corresponding frame to ctl_sync_ready,
 * including when the late observation happens to be the last exposure. */
static int confirm_end(struct state *s,U i,U64 end) {
    struct PhaseWitness *w=&s->witness;
    if (!w->pending) return 1;
    U *m=s->log.cross[15u+((w->late_count-1u)&7u)];
    m[6]=(U)end;
    if (w->pending!=i+1u || w->index!=i || !end || end<=w->notice || end<=w->prior_end ||
        separation(end,w->due+END_OFFSET)>END_TOL ||
        separation(end-w->prior_end,phase(i)-phase(i-1u))>END_TOL) {
        m[7]=2u; return deny_late(s,6u);
    }
    m[7]=1u;++w->confirmed;w->pending=0u;
    return 1;
}
static void record_witness(struct state *s) {
    struct PhaseWitness *w=&s->witness;
    U *d=s->log.cross[14];
    d[0]=w->late_count;d[1]=w->confirmed;d[2]=w->rejected;d[3]=w->pending;
    d[4]=w->result;d[5]=w->index;d[6]=LATE_OBS_MAX;d[7]=PRE_OBS_TOL;
}
#endif
