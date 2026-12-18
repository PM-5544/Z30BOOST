/* Z30 C1.20, finite twenty-frame RAW12 burst. Select the single
 * post-export probe (v11.0, v11.2 with MIPU trace) or striped main previews (v11.1). */
#if CAPTURE_FRAMES != 20 || NATIVE_NEF || !PLAIN_NEF || !C30_AUTO || !C30_EXPOSURE
#error "Expected the twenty-frame C30 build profile"
#endif
#ifndef C30_STRIPES
#error "Select an explicit JPEG backend"
#endif
#include <stddef.h>
#include <stdint.h>

/* GCC may lower aggregate initialization to this freestanding helper. */
void *memset(void *dst,int value,size_t n) {
    volatile unsigned char *p=dst;
    for(size_t i=0;i<n;i++)p[i]=(unsigned char)value;
    return dst;
}

enum { OFF, RECORDING, FROZEN, SAVED };
enum { ST_OFF,ST_ARMED,ST_CAPTURED,ST_SAVED,ST_WAIT,ST_IO,ST_BUSY,ST_EMPTY,ST_NOT_INIT,ST_FAIL };
enum { TWOF_IDLE=0, TWOF_ARMED=1, TWOF_ALLOCATED=2, TWOF_CAPTURED=3,
       TWOF_A_SNAPSHOT=4, TWOF_B_PREPARED=5,
       TWOF_FAIL_ALLOC=10, TWOF_FAIL_TG1=11, TWOF_FAIL_DMA_A=12,
       TWOF_FAIL_TG2=13, TWOF_FAIL_DMA_B=14, TWOF_FAIL_BANK=15,
       TWOF_FAIL_MODE=16, TWOF_FAIL_LIFETIME=17 };
enum { TWOF_PAIR_PENDING=6,TWOF_FAIL_DEADLINE=18,TWOF_FAIL_TRIGGER=19 };
enum { TWOF_TWO_BOUNDARIES=7 };
enum { TWOF_FAIL_TIMING=20 };
enum { ST_A_WAIT=13,ST_TIMING=14,ST_DMA_A=15,ST_DMA_B=16,
       ST_BANK=17,ST_DEADLINE=18,ST_CAPTURING=19 };
__attribute__((used)) const uint32_t observer_auto=1;
__attribute__((used)) const uint32_t observer_plain_nef=1;
#define TWOF_TRIGGER_B 1
enum { CAP=768, CAP_TG=1024, CAP_G0=1024, HEADER=64, STRIDE=72, IRQ_HEADER=16, IRQ_STRIDE=24, CHUNK=1024 };
enum { SHUTTER=15, AF=16, ALLOC=31, JPEG=33, PROGRAM=37, RETURN=38, POST=39,
       REFILL=46, WAIT=47, LAUNCH=48, SOFTWARE_START=85, SOFTWARE_STOP=89,
       BACKEND=92, PHOTO=124, PRE_WAIT=125, POST_WAIT=126, PRE_WAIT2=127, POST_WAIT2=128, TEARDOWN=129, WRITER=8,
       TWOF_RESULT=200, BUFFER_LEASE=201, FRAME_STATE=202, MODE_SNAPSHOT=203,
       DMA_READBACK=204, RAW_SNAPSHOT=205, BUFFER_RETAINED=206 };

#define FW 0x0120u
#define LOADER 0x67f308e7u
#if C30_MIPU && C30_STRIPES
#error "MIPU trace belongs to the software preview build"
#elif C30_MIPU
#define BUILD 0x20261252u
#elif C30_STRIPES
#define BUILD 0x20261241u
#else
#define BUILD 0x20261240u
#endif
#define PHOTO_REQUEST 0xc18e4ebcu
#define PHOTO_FLAGS 0xc2a0d15cu
#define G0_MODE_BYTE 0xc26636bcu
#define SW 0xc1f87a74u
#define RAW_POOL 0xc1d8c1a0u
#define BITS 0xc0000000u
#define FILE_MISSING 0x80000010u
#define RAW_EXTENT 31315200u
#define RAW_ALLOC_BYTES 31343616u
#define HZ 48000000u
#define SENSOR_TG_HZ 72000000u
#define LINE_CYCLES 490u
/* Smallest even line count not shorter than 1/30 s. No mode flag is changed. */
#define PERIOD_LINES (((SENSOR_TG_HZ+30u*LINE_CYCLES-1u)/(30u*LINE_CYCLES)+1u)&~1u)
#define PERIOD_TICKS (((uint64_t)PERIOD_LINES*LINE_CYCLES*HZ+SENSOR_TG_HZ/2u)/SENSOR_TG_HZ)
#define ACTIVE_TICKS (((uint64_t)3728u*LINE_CYCLES*HZ+SENSOR_TG_HZ-1u)/SENSOR_TG_HZ)
#define EDGE_TOLERANCE 480u /* 10 us observation window; optical validation is separate. */
__attribute__((used)) const uint32_t observer_prepare_b=TWOF_PREPARE_B;
__attribute__((used)) const uint32_t observer_capture_frames=CAPTURE_FRAMES;
__attribute__((used)) const uint32_t observer_native_nef=NATIVE_NEF;

#define OPEN ((int32_t (*)(const char *,uint32_t,uint32_t))0x102c89c5u)
#define READ ((uint32_t (*)(int32_t,void *,uint32_t,uint32_t *))0x102c8a3bu)
#define WRITE ((uint32_t (*)(int32_t,const void *,uint32_t,uint32_t *))0x102c8a6bu)
#define CLOSE ((uint32_t (*)(int32_t))0x102c89efu)
#define CLEAN ((void (*)(void *,uint32_t))0x10204b0du)
#define INVALIDATE ((void (*)(void *,uint32_t))0x10204b7du)
#define PHOTO_PHASE ((uint32_t (*)(void))0x1020bb8bu)
#define MEMCPY ((void *(*)(void *,const void *,uint32_t))0x10199bdcu)
#define REMAIN ((unsigned (*)(unsigned,unsigned))0x100cc63du)
#define RAW_ALLOC ((uint32_t (*)(uint32_t,uint32_t))0x10141cdfu)
#define RAW_FREE ((void (*)(uint32_t))0x10141d7bu)
#define GROUP0_PREPARE_LAUNCH ((uint32_t (*)(void *,uint32_t))0x100b4333u)
#define PHOTO_TIMING_COMMIT ((uint32_t (*)(uint32_t,const void *))0x1013b83du)
#define TG_ON ((uint32_t (*)(uint32_t))0x1013b18fu)
#define GROUP0_STOP ((void (*)(uint32_t))0x100cb7a5u)
#define SLEEP ((void (*)(uint32_t))0x1021994bu)
#define HEAP_ALLOC ((uint32_t (*)(uint32_t,uint32_t))0x10211f4du)
#define HEAP_FREE ((void (*)(uint32_t))0x10211f5fu)
#define RAW_IO_CHUNK 65536u
enum { C30_TASK_ERROR=46, C30_WAKE_ERROR, C30_NO_RECEIPT, C30_RELEASE,
       C30_READY, C30_ENCODING };
#define TASK_POST ((int (*)(void *,uint32_t))0x10199cddu)

struct event { uint32_t seq,domain_kind,lo,hi,session,generation,v[12]; };
struct trace {
    uint32_t magic,version,header,stride,count,capacity,loader,firmware,build;
    uint32_t dropped,overflow,contention,overwrite,flags,clock_hz,crc;
    struct event events[CAP];
};
struct irq_event { uint32_t tag,seq,lo,hi,raw0,raw1; };
struct irq_header { uint32_t tg_count,tg_seq_total,g0_count,g0_seq_total; };
struct lease { uint32_t handle,owner,backing,descriptor,generation; };
struct capture_frame {
    uint32_t handle,backing,leaf[4];
    uint64_t edge,notification,launch_begin,launch_end,frame_end;
    uint32_t submitted,notified;
};

struct twof_ctrl {
    volatile uint32_t armed;       // 0 = off, 1 = armed for next capture
    volatile uint32_t stage;       // TWOF_*
    volatile uint32_t tg86_403_cnt;
    volatile uint32_t irq96_b30_cnt;
    volatile uint64_t tg86_last_tick;
    volatile uint64_t irq96_last_tick;
    uint32_t image_a, meta, handle_a, backing_a;
    uint32_t handle_b, backing_b;
    uint32_t handle_a_copy, backing_a_copy;
    uint32_t leaf_b[4];
    uint64_t t_tg1, t_irq96_a, t_launch_b0, t_launch_b1, t_tg2, t_irq96_b;
    uint32_t crc_a, crc_b, diff_words, raw_exported;
    uint64_t alloc_tick;
    uint32_t a_candidate, b_submitted, b_program_ok, a_copy_ready;
    uint32_t saved_mode, saved_cont, pending_stage, reserved;
    uint64_t t_a_kick,t_b_kick,deadline_b;
    volatile uint32_t b_hold_stop,b_candidate;
    uint32_t stop_deferred;
    uint8_t request_b[0xf0];
    uint32_t programmed_bank[2][4],programmed_mask;
    uint32_t a_tg_cycles[2],a_tg_period[2],a_tg_mask;
    uint32_t original_photo_status;
    uint32_t a_tg_ctrl[2],a_tg_ctrl_mask;
    uint64_t prelude_first,prelude_second;
    uint64_t poll_tick; /* Last task-wait counter sample, useful for deadline diagnostics. */
    uint32_t raw_io_base; /* Idle export only; retained on IO error, freed on success. */
    uint64_t t_static_off;
    /* Append-only: retain all v7.5 IRQ/trampoline offsets. */
    struct capture_frame frames[20];
    volatile uint32_t queued,notified;
    uint32_t active_index,failed_index,target_count,end_mask,allocation_ambiguous;
};

struct state {
    uint32_t phase;
    int32_t fd;
    uint32_t lock,status,contended[2];
    uint32_t session,next_gen,raw_uncertain;
    struct lease live[8];
    struct trace trace;
    uint32_t tg_seq,g0_seq,g0_overflow,irq_contended;
    struct irq_header irq_hdr;
    struct irq_event tg_ring[CAP_TG];
    struct irq_event g0_ring[CAP_G0];
    struct twof_ctrl twof;
    uint8_t dma[CHUNK+63];
    uint32_t u_lock,u_idx,u_next;
    uint32_t task[13],config[7],task_state,entered,ticket,writer_seen,wake;
    volatile uint32_t *active_ptr;
    uint32_t exp_b8,exp_bc,exp_packet;
    uint32_t report[384],private_job[80];
};
__attribute__((used)) const uint32_t observer_state_bytes=sizeof(struct state);
_Static_assert(sizeof(struct event)==STRIDE && offsetof(struct trace,events)==HEADER,"wire layout");
_Static_assert(sizeof(struct irq_event)==IRQ_STRIDE && sizeof(struct irq_header)==IRQ_HEADER,"irq wire layout");
_Static_assert(offsetof(struct state,status)==12 && offsetof(struct state,trace)==196,"menu layout");
_Static_assert(offsetof(struct state,tg_seq)==55556 && offsetof(struct state,g0_seq)==55560 &&
               offsetof(struct state,irq_contended)==55568 &&
               offsetof(struct state,tg_ring)==55588 && offsetof(struct state,g0_ring)==80164,"irq ring offsets");
_Static_assert(offsetof(struct state,twof)==104744,"twof offset");
_Static_assert(sizeof(struct state)<=110592,"allocated state size");
_Static_assert(offsetof(struct twof_ctrl,armed)==0 && offsetof(struct twof_ctrl,tg86_403_cnt)==8 &&
               offsetof(struct twof_ctrl,irq96_b30_cnt)==12 && offsetof(struct twof_ctrl,tg86_last_tick)==16 &&
               offsetof(struct twof_ctrl,irq96_last_tick)==24,"twof_ctrl offsets");
_Static_assert(offsetof(struct twof_ctrl,reserved)==180 && offsetof(struct twof_ctrl,t_a_kick)==184 &&
               offsetof(struct twof_ctrl,t_b_kick)==192 && offsetof(struct twof_ctrl,deadline_b)==200 &&
               offsetof(struct twof_ctrl,b_hold_stop)==208 && offsetof(struct twof_ctrl,b_candidate)==212 &&
               offsetof(struct twof_ctrl,request_b)==220,"dual IRQ and trigger ABI");
_Static_assert(offsetof(struct twof_ctrl,poll_tick)==552 &&
               offsetof(struct twof_ctrl,raw_io_base)==560,"test/diagnostic and idle IO ABI");
_Static_assert(sizeof(struct capture_frame)==72 && offsetof(struct twof_ctrl,frames)==576 &&
               offsetof(struct twof_ctrl,queued)==2016,"finite burst ledger ABI");

static uint64_t cntpct(void) {
    uint32_t lo, hi;
    __asm__ volatile("mrrc p15,0,%0,%1,c14":"=&r"(lo),"=&r"(hi)::"memory");
    return ((uint64_t)hi << 32) | lo;
}
static uint32_t read_phase(struct state *s) { return __atomic_load_n(&s->phase,__ATOMIC_ACQUIRE); }
static void phase(struct state *s,uint32_t n) { __atomic_store_n(&s->phase,n,__ATOMIC_RELEASE); }
static int claim(uint32_t *p) {
    uint32_t value,failed;
    __asm__ volatile("ldrex %0,[%2];cmp %0,#0;bne 1f;strex %1,%3,[%2];b 2f;"
                     "1:clrex;movs %1,#1;2:"
                     :"=&r"(value),"=&r"(failed):"r"(p),"r"(1u):"cc","memory");
    if(!failed) __asm__ volatile("dmb ish" ::: "memory");
    return !failed;
}
static void unlock(uint32_t *p) { __atomic_store_n(p,0,__ATOMIC_RELEASE); }
static void contended(struct state *s,unsigned cpu) {
    uint32_t old,failed,*p=&s->contended[cpu&1u];
    __asm__ volatile("ldrex %0,[%2];adds %0,#1;strex %1,%0,[%2]"
                     :"=&r"(old),"=&r"(failed):"r"(p):"cc","memory");
    if(failed || !old) __atomic_store_n(&s->raw_uncertain,1,__ATOMIC_RELAXED);
}
static int ram(uint32_t p,uint32_t n) { return p>=0xc1800000u && p<=0xc7a00000u-n; }
static uint32_t word(uint32_t p,unsigned off) {
    return !(p&3u) && ram(p,off+4) ? *(const volatile uint32_t *)(uintptr_t)(p+off) : 0;
}
static uint32_t octet(uint32_t p) { return ram(p,1) ? *(const volatile uint8_t *)(uintptr_t)p : 0; }
static uint32_t half(uint32_t p,unsigned off) { return octet(p+off) | octet(p+off+1)<<8; }
static void lease_fields(uint32_t *v,uint32_t image,uint32_t h) {
    v[0]=image; v[1]=word(image,0x3a4); v[2]=h; v[3]=word(h,0); v[4]=word(h,0x34);
    v[5]=word(h,4); v[6]=half(h,0x26); v[7]=half(h,0x28); v[8]=half(h,0x2a);
}
static uint32_t generation(struct state *s,unsigned kind,const uint32_t *v) {
    if(!v[2] || !v[4]) return 0;
    unsigned free=8, match=8;
    for(unsigned i=0;i<8;i++) {
        const struct lease *l=&s->live[i];
        if(!l->generation) { if(free==8)free=i; continue; }
        if(l->handle==v[2] && l->owner==v[3] && l->backing==v[4] && l->descriptor==v[5]) match=i;
        if(kind==ALLOC && (l->handle==v[2] || l->backing==v[4])) {
            __atomic_store_n(&s->raw_uncertain,1,__ATOMIC_RELAXED); return 0;
        }
    }
    if(kind==ALLOC) {
        if(free==8) { __atomic_store_n(&s->raw_uncertain,1,__ATOMIC_RELAXED); return 0; }
        s->live[free]=(struct lease){v[2],v[3],v[4],v[5],++s->next_gen};
        return s->next_gen;
    }
    if(match==8) return 0;
    uint32_t id=s->live[match].generation;
    if(kind==RETURN) s->live[match].generation=0;
    return id;
}

static void push_custom_event(struct state *s, uint32_t kind, uint64_t t, const uint32_t vals[12]) {
    if(read_phase(s)!=RECORDING) return;
    uint32_t cpu;
    __asm__ volatile("mrc p15,0,%0,c0,c0,5":"=r"(cpu));
    if(!claim(&s->lock)) { contended(s,cpu); return; }
    if(read_phase(s)==RECORDING
    ) {
        const uint32_t n=s->trace.count;
        if(n==CAP) { if(s->trace.overflow!=UINT32_MAX)++s->trace.overflow; }
        else {
            struct event *e=&s->trace.events[n];
            e->seq=n; e->domain_kind=kind|((cpu&255u)<<16)|(1u<<24);
            e->lo=(uint32_t)t; e->hi=(uint32_t)(t>>32);
            e->session=s->session; e->generation=0;
            for(unsigned i=0;i<12;i++) e->v[i]=vals[i];
            s->trace.count=n+1;
        }
    }
    unlock(&s->lock);
}

_Static_assert(C30_AUTO,"requires C30 backend");
__attribute__((used)) const uint32_t observer_exposure=1;
#include "../c30_exposure.inc"
__attribute__((used,noinline)) void observer_record(struct state *s,uint32_t k,const uint32_t *r) {
    if(!s || read_phase(s)!=RECORDING) return;
    if(k==228){adjust_still(s,r[0]);return;}
    if(k==229){witness_shutter(s,r);return;}
    uint32_t a=0,b=0,t,slot;
    switch(k) {
    case SHUTTER:
        if(r[0]!=SW)return;
        a=word(SW,4)&BITS; b=word(SW,0)&BITS;
        if(a==b)return;
        break;
#if C30_MIPU
    case 49: case 51: case 52: case 53:
        if(!s->session)return;
        break;
    case AF: if(s->trace.count>=32 || r[5]!=0xc25a0f0cu || !(word(SW,0)&BITS))return; break;
#else
    case AF: if(r[5]!=0xc25a0f0cu || !(word(SW,0)&BITS))return; break;
#endif
    case ALLOC: case POST: if(!ram(r[4],0x3a8))return; break;
    case RETURN: if(r[4]!=RAW_POOL || !ram(r[8],0x38))return; break;
    case BACKEND: if(r[13]!=0x1015760du || !ram(r[0],0x3a8))return; break;
    case JPEG: if(r[13]!=0x100a619du && r[13]!=0x100a6309u)return; break;
    case WRITER:
        slot=word(r[4],0x7c);
        if(slot<1 || slot>4 || !ram(r[5],0x34) || word(r[4],0xc)!=r[6])return;
        break;
    case PROGRAM: if((r[0]!=0x20069850u && r[0]!=0x20069860u) || !ram(r[3],16))return; break;
    case LAUNCH: if(!ram(r[5],0x10))return; break;
    case SOFTWARE_START: if(r[1]!=0x400u || r[13]!=0x100cb79fu)return; break;
    case SOFTWARE_STOP: if(r[1]!=0x400u)return; break;
    case REFILL: if(!(r[0]&0x2000u))return; break;
    case WAIT: if(!(r[4]&0x02000000u))return; break;
    case PHOTO: if(r[13]!=0x100f0409u)return; break;
    case TEARDOWN:
        if(r[13]!=0x100f00bfu && r[13]!=0x100f01c3u && r[13]!=0x100f02a9u)return;
        break;
    case PRE_WAIT: case PRE_WAIT2:
        if(r[0]!=PHOTO_FLAGS || r[1]!=(k==PRE_WAIT ? 0x200u : 2u) || r[4]!=PHOTO_REQUEST)return;
        break;
    case POST_WAIT: case POST_WAIT2: if(r[4]!=PHOTO_REQUEST)return; break;
    case 210: case 211:
        if((s->twof.stage!=TWOF_ALLOCATED && s->twof.stage!=TWOF_TWO_BOUNDARIES) || r[0]!=0x20063000u)return;
        if(s->twof.b_submitted && s->twof.b_hold_stop && (r[1]&3u)) {
            s->twof.reserved=3;s->twof.b_hold_stop=0;
        }
        break;
    case 215: if((s->twof.stage!=TWOF_ALLOCATED && s->twof.stage!=TWOF_TWO_BOUNDARIES) || (r[5]!=0x20063000u && r[5]!=0x20063040u))return; break;
    case 216:
        if((s->twof.stage!=TWOF_ALLOCATED && s->twof.stage!=TWOF_TWO_BOUNDARIES) ||
           (r[8]+r[9]!=0x2006301cu && r[8]+r[9]!=0x2006305cu))return;
        break;
    case 222:
        if((s->twof.stage!=TWOF_ALLOCATED && s->twof.stage!=TWOF_TWO_BOUNDARIES) ||
           !ram(r[6],32u))return;
        /* Generic category 0xC also classifies normal handoff ports. Keep the
         * full masked descriptor as telemetry; native STOP is observed below. */
        break;
    case 227:
        if(s->twof.stage!=TWOF_ALLOCATED && s->twof.stage!=TWOF_TWO_BOUNDARIES)return;
        /* Reached ONLY after 10121e56's original raw-descriptor predicate
         * selected its actual 2006800c=0xC STOP. No epoch reset or observer
         * reimplementation can suppress that original native store. */
        s->twof.reserved=5;s->twof.b_hold_stop=0;
        break;
    default:return;
    }
    uint32_t cpu;
    __asm__ volatile("mrc p15,0,%0,c0,c0,5":"=r"(cpu));
    if(!claim(&s->lock)) { contended(s,cpu);return; }
    if(read_phase(s)!=RECORDING) goto done;
    const uint32_t n=s->trace.count;
    if(n==CAP) { if(s->trace.overflow!=UINT32_MAX)++s->trace.overflow; goto done; }
    struct event *e=&s->trace.events[n];
    e->seq=n; e->domain_kind=k|((cpu&255u)<<16)|(1u<<24);
    __asm__ volatile("mrrc p15,0,%0,%1,c14":"=&r"(a),"=&r"(b));
    e->lo=a; e->hi=b; e->generation=0;
    uint32_t *v=e->v;
    for(unsigned i=0;i<12;i++)v[i]=0;
    v[11]=r[13];
    switch(k) {
    case SHUTTER:
        v[0]=word(SW,4)&BITS; v[1]=word(SW,0)&BITS;
        if(v[0]==v[1])goto done;
        if(!(v[0]&0x40000000u) && (v[1]&0x40000000u)) ++s->session;
        break;
#if C30_MIPU
    case 49: case 51: case 52: case 53:
        t=k==53?r[6]:r[0];
        v[0]=t;v[1]=ram(t,5)?octet(t+4):255;
        if(k==51){
            a=r[1];v[2]=a;v[3]=r[2];v[4]=word(a,0xcc);
            v[5]=word(word(a,12),12);b=word(a,36);v[6]=word(b,0x58);v[7]=word(b,0x78);
        }
        v[8]=s->twof.stage;v[9]=s->twof.end_mask;
        break;
#endif
    case ALLOC: lease_fields(v,r[4],r[0]);break;
    case RETURN: lease_fields(v,0,r[8]);break;
    case POST: lease_fields(v,r[4],word(r[4],0x1ec));break;
    case BACKEND: lease_fields(v,r[0],word(r[0],0x1ec));break;
    case LAUNCH: lease_fields(v,0,word(r[5],0xc));v[9]=r[5];break;
    case PROGRAM:
        v[0]=r[0]; v[1]=(r[0]-0x20069850u)/16; v[2]=r[2];v[3]=r[3];
        for(unsigned i=0;i<4;i++)v[4+i]=word(r[3],4*i);
        break;
    case SOFTWARE_START: case SOFTWARE_STOP:
        v[0]=k==SOFTWARE_START?0x20068008u:0x2006800cu;v[1]=r[1];v[2]=r[0];break;
    case 210: case 211: {
        uint32_t off=k==210 ? 0x2d0u : 0x2e0u;
        /* Kick/control ports have no proven safe read contract. Record the
         * operands of the OEM stores, never read a strobe register. */
        v[0]=0x20063000u+off;v[1]=r[1];v[2]=r[3];v[9]=1;
        v[3]=r[2];v[4]=r[1];v[5]=octet(G0_MODE_BYTE);
        if(k==211 && s->twof.b_submitted && (r[1]&3u)==3u && !s->twof.t_static_off)
            s->twof.t_static_off=((uint64_t)b<<32)|a;
        if(k==210) {v[6]=r[4];v[7]=r[5];v[8]=r[17];}
        if(k==210 && (r[1]&3u)==3u && r[17]==0x10117085u &&
           s->twof.stage==TWOF_ALLOCATED) {
            if(!s->twof.b_submitted)s->twof.t_a_kick=((uint64_t)r[5]<<32)|r[4];
        }
        break;
    }
    case 215: {
        uint32_t p=r[4];
        if(s->twof.b_submitted && s->twof.b_hold_stop) {s->twof.reserved=3;s->twof.b_hold_stop=0;}
        if(!ram(p,0x2c))goto done;
        v[0]=r[5];v[1]=(half(p,0)<<16)|half(p,0xa);
        v[2]=word(p,0x14);v[3]=half(p,0x18);
        v[4]=half(p,0x1a)|(half(p,0x1c)<<16);
        v[5]=word(p,0x20);v[6]=word(p,0x24);v[7]=word(p,0x28);
        if(!s->twof.b_submitted && (r[5]==0x20063000u || r[5]==0x20063040u)) {
            unsigned bank=(r[5]-0x20063000u)/64u;
            s->twof.a_tg_cycles[bank]=half(p,0)+1u;
            s->twof.a_tg_period[bank]=v[2]+1u;
            s->twof.a_tg_mask|=1u<<bank;
        }
        v[8]=s->twof.stage;v[9]=octet(G0_MODE_BYTE);v[10]=1;break;
    }
    case 216: {
        uint32_t ctrl=r[8]+r[9];
        if(s->twof.b_submitted && s->twof.b_hold_stop) {s->twof.reserved=3;s->twof.b_hold_stop=0;}
        if(ctrl!=0x2006301cu && ctrl!=0x2006305cu)goto done;
        /* Hook ends at 100c1ac6, before BEQ to the intact POP at 1ad4.
         * r0 is the exact control word just stored, not a kick pointer. */
        v[0]=ctrl;v[1]=r[0];v[2]=ctrl+4;
        if(!s->twof.b_submitted) {
            unsigned bank=(ctrl-0x2006301cu)/64u;
            s->twof.a_tg_ctrl[bank]=r[0];s->twof.a_tg_ctrl_mask|=1u<<bank;
        }
        v[5]=octet(G0_MODE_BYTE);v[6]=s->twof.b_submitted;v[7]=s->twof.stage;v[8]=r[4];v[9]=2;break;
    }
    case REFILL: v[0]=r[0];v[1]=word(0xc266380cu,8);break;
    case 222:
        v[0]=r[0];v[1]=r[7];v[2]=r[6];
        for(unsigned i=0;i<8;i++)v[3+i]=word(r[6],4*i);
        break;
    case 227:
        v[0]=r[0];v[1]=r[1];
        for(unsigned i=0;i<8;i++)v[2+i]=word(r[1],4*i);
        v[10]=ram(r[1],32u);v[11]=0xcu;
        break;
    case WAIT: v[0]=r[4];v[1]=r[0];v[2]=r[5];break;
    case AF:
        v[0]=r[4];v[1]=word(r[4],8);v[2]=word(r[4],0x144);
        v[3]=octet(0xc237c7f9u);v[4]=octet(0xc25a1e6cu);v[5]=octet(0xc25a1e70u);
        break;
    case JPEG:
        t=word(r[0],0);v[0]=r[4];v[1]=word(r[4],0x3a4);
        v[2]=half(t,0x0a);v[3]=half(t,0x0c);v[4]=r[0];
        v[5]=word(t,20);v[6]=word(t,24);v[7]=word(word(r[0],4),8);
        v[8]=word(r[0],8);v[9]=octet(r[0]+12);v[10]=octet(r[0]+30);v[11]=r[13];break;
    case WRITER:
        v[0]=r[6];v[1]=word(r[6],0x3a4);v[2]=word(r[5],0x30);v[3]=r[0];v[4]=r[5];break;
    case PHOTO:
        for(unsigned i=0;i<4;i++)v[i]=r[i];
        v[4]=r[4];v[5]=r[5];v[6]=word(SW,0)&BITS;v[7]=r[7];break;
    case TEARDOWN:
        v[0]=r[0];v[7]=r[7];break;
    case PRE_WAIT: case PRE_WAIT2: case POST_WAIT: case POST_WAIT2: {
        const int before=k==PRE_WAIT || k==PRE_WAIT2;
        const uint32_t stock_out=(uint32_t)(uintptr_t)(r+16);
        v[0]=r[0];v[1]=k==PRE_WAIT || k==POST_WAIT ? 0x200u : 2u;
        v[2]=stock_out;v[3]=before ? r[3] : 0;
        v[4]=r[4];v[5]=r[5];v[6]=word(SW,0)&BITS;
        v[7]=octet(PHOTO_REQUEST+0x99u);
        v[8]=!before && r[0]==1u && ram(stock_out,4);
        if(v[8])v[9]=word(stock_out,0);
        break;
    }
    }
    if(k==ALLOC || k==RETURN || k==POST || k==BACKEND || k==LAUNCH)
        e->generation=generation(s,k,v);
    e->session=s->session;
    s->trace.count=n+1;
    if(k==WRITER && (v[2]&15)==1 && v[0]==s->twof.image_a && v[1]==s->twof.meta)
        __atomic_store_n(&s->writer_seen,1,__ATOMIC_RELEASE);
 done:
    unlock(&s->lock);
}

static uint32_t crc(uint32_t x,const uint8_t *p,uint32_t n) {
    for(uint32_t i=0;i<n;i++) {
        x^=p[i]; for(unsigned j=0;j<8;j++)x=(x>>1)^(0xedb88320u&-(x&1u));
    }
    return x;
}

/* The pool supplies DMA backings, not C pointers to descriptors. Bounds include
 * allocator padding. Live View addresses cannot substitute for a leased still. */
static int raw_layout(uint32_t h) {
    uint32_t p=word(h,0x34);
    return h && word(h,4) && octet(h+0x24)==2u && half(h,0x28)==5600 && half(h,0x2a)==3728 &&
           half(h,0x26)==8400 && !(p&63u) && p>=0x80000000u &&
           p<=0xc0000000u-RAW_ALLOC_BYTES;
}
static int overlap(uint32_t a,uint32_t b) {
    return a<b+RAW_ALLOC_BYTES && b<a+RAW_ALLOC_BYTES;
}
static uint32_t failure_status(uint32_t stage) {
    switch(stage) {
    case TWOF_FAIL_DMA_A:return ST_DMA_A;
    case TWOF_FAIL_DMA_B:return ST_DMA_B;
    case TWOF_FAIL_BANK:return ST_BANK;
    case TWOF_FAIL_DEADLINE:return ST_DEADLINE;
    case TWOF_FAIL_TIMING:return ST_TIMING;
    default:return ST_FAIL;
    }
}
static void frame_state(struct state *s,uint32_t stage,uint32_t reason) {
    uint32_t v[12]={s->twof.stage,stage,reason,s->twof.a_candidate,
                   s->twof.b_submitted,s->twof.a_copy_ready,RAW_EXTENT};
    s->twof.stage=stage;
    if(stage>=TWOF_FAIL_ALLOC)s->status=failure_status(stage);
    else if(stage==TWOF_ALLOCATED)s->status=ST_CAPTURING;
    push_custom_event(s,FRAME_STATE,cntpct(),v);
}
static void request_snapshot(struct state *s,uint32_t point) {
    const struct twof_ctrl *f=&s->twof;
    uint32_t v[12]={point,octet(PHOTO_REQUEST),octet(PHOTO_REQUEST+0x3cu),
        word(PHOTO_REQUEST,0xa0),half(PHOTO_REQUEST,0xa8),
        f->a_tg_period[0],f->a_tg_period[1],f->a_tg_mask,
        f->irq96_b30_cnt,f->original_photo_status,(uint32_t)f->t_a_kick,(uint32_t)(f->t_a_kick>>32)};
    push_custom_event(s,217,cntpct(),v);
}
static void mode_snapshot(struct state *s,uint32_t point) {
    uint32_t v[12]={point,s->twof.saved_mode,octet(G0_MODE_BYTE),
                   s->twof.saved_cont,octet(PHOTO_REQUEST+0x99u),TWOF_PREPARE_B};
    push_custom_event(s,MODE_SNAPSHOT,cntpct(),v);
}
static void burst_lease_event(struct state *s,unsigned i,unsigned action,uint32_t h,uint32_t backing) {
    uint32_t flags=i<20 ? s->twof.frames[i].submitted|(s->twof.frames[i].notified<<1) : 0;
    uint32_t v[12]={i,action,h,backing,RAW_EXTENT,RAW_ALLOC_BYTES,5600,3728,8400,flags,20,s->twof.stage};
    push_custom_event(s,223,cntpct(),v);
}
static void burst_release_unsubmitted(struct state *s) {
    struct twof_ctrl *f=&s->twof;
    if(f->allocation_ambiguous)return; /* Never free an ambiguous alias. */
    for(unsigned i=1;i<20;i++) {
        struct capture_frame *p=&f->frames[i];
        if(p->handle && !p->submitted) {
            uint32_t h=p->handle,backing=p->backing;
            RAW_FREE(h);burst_lease_event(s,i,2,h,backing);
            p->handle=0;p->backing=0;
            if(i==1) {f->handle_b=0;f->backing_b=0;}
        }
    }
    if(f->handle_a_copy && !f->a_copy_ready) {
        uint32_t h=f->handle_a_copy,backing=f->backing_a_copy;
        RAW_FREE(h);burst_lease_event(s,20,2,h,backing);
        f->handle_a_copy=0;f->backing_a_copy=0;
    }
}
static void burst_frame_event(struct state *s,unsigned i,unsigned step) {
    const struct capture_frame *p=&s->twof.frames[i];
    uint32_t v[12]={i,step,p->handle,p->backing,(uint32_t)p->edge,(uint32_t)(p->edge>>32),
        (uint32_t)p->notification,(uint32_t)(p->notification>>32),
        (uint32_t)p->frame_end,(uint32_t)(p->frame_end>>32),p->submitted,p->notified};
    push_custom_event(s,224,cntpct(),v);
}
static int burst_allocate(struct state *s,uint32_t owner,uint32_t meta) {
    struct twof_ctrl *f=&s->twof;
    s->report[7]=REMAIN(0,0);
    if(s->report[7]<126||s->report[7]>163){
        uint32_t v[12]={20,126,s->report[7]};push_custom_event(s,230,cntpct(),v);return 0;
    }
    f->target_count=20;f->queued=1;f->active_index=0;
    f->frames[0].handle=f->handle_a;f->frames[0].backing=f->backing_a;f->frames[0].submitted=1;
    burst_lease_event(s,0,1,f->handle_a,f->backing_a);
    for(unsigned i=1;i<=20;i++) {
        uint32_t h=RAW_ALLOC(owner ? owner : 1u,meta),backing=word(h,0x34);
        if(i<20) {f->frames[i].handle=h;f->frames[i].backing=backing;}
        else {f->handle_a_copy=h;f->backing_a_copy=backing;}
        burst_lease_event(s,i,1,h,backing);
        f->failed_index=i;
        if(!h)return 0;
        if(!raw_layout(h)) {f->allocation_ambiguous=1;return 0;}
        for(unsigned j=0;j<i && j<20;j++) {
            if(h==f->frames[j].handle || overlap(backing,f->frames[j].backing)) {
                f->allocation_ambiguous=1;return 0;
            }
        }
        if(i<20) {
            f->frames[i].leaf[2]=1;f->frames[i].leaf[3]=h;
            if(i==1) {f->handle_b=h;f->backing_b=backing;}
        }
    }
    s->report[8]=REMAIN(0,0);
    if(s->report[8]<6||s->report[8]>163)return 0;
    f->failed_index=0;
    uint32_t v[12]={20,(uint32_t)PERIOD_TICKS,PERIOD_LINES,LINE_CYCLES,20u*RAW_EXTENT,
        21,21u*RAW_ALLOC_BYTES,19u*(uint32_t)PERIOD_TICKS,s->report[7],s->report[8],5600,3728};
    push_custom_event(s,226,cntpct(),v);
    return 1;
}
__attribute__((used,noinline)) void twof_dma_program_trace(struct state *s,uint32_t base,uint32_t source) {
    if(!s || read_phase(s)!=RECORDING || s->twof.stage!=TWOF_ALLOCATED ||
       (base!=0x20069850u && base!=0x20069860u))return;
    unsigned bank=(base-0x20069850u)/16;
    if(source && ram(source,16)) {
        for(unsigned i=0;i<4;i++)s->twof.programmed_bank[bank][i]=word(source,i*4);
        s->twof.programmed_mask|=1u<<bank;
    }
    const uint32_t *p=s->twof.programmed_bank[bank];
    uint32_t h=p[0]==s->twof.backing_b ? s->twof.handle_b : s->twof.handle_a;
    for(unsigned i=0;i<20;i++)if(p[0]==s->twof.frames[i].backing)h=s->twof.frames[i].handle;
    uint32_t v[12]={base,(base-0x20069850u)/16,p[0],p[1],p[2],p[3],
                   octet(G0_MODE_BYTE),s->twof.backing_a,s->twof.backing_b,
                   s->twof.b_submitted,half(h,0x26),0x80000000u|octet(h+0x24)};
    push_custom_event(s,DMA_READBACK,cntpct(),v);
}
__attribute__((used,noinline)) void twof_on_alloc_a(struct state *s,uint32_t image,uint32_t ha) {
    if(!s || read_phase(s)!=RECORDING || s->twof.stage!=TWOF_ARMED)return;
    uint32_t ticket=1;
    if(!__atomic_compare_exchange_n(&s->ticket,&ticket,2,0,__ATOMIC_ACQ_REL,__ATOMIC_ACQUIRE))return;
    if(!__atomic_load_n(&s->entered,__ATOMIC_ACQUIRE)){
        s->status=C30_TASK_ERROR;phase(s,OFF);
        __atomic_store_n(s->active_ptr,0,__ATOMIC_RELEASE);
        return;
    }
    s->status=ST_CAPTURING;
    uint32_t meta=word(image,0x3a4),owner=word(image,0);
    if(!meta || !raw_layout(ha))goto fail;
    s->twof.image_a=image;s->twof.meta=meta;s->twof.handle_a=ha;
    s->twof.backing_a=word(ha,0x34);s->twof.alloc_tick=cntpct();
    s->twof.saved_mode=octet(G0_MODE_BYTE);
    s->twof.saved_cont=octet(PHOTO_REQUEST+0x99u);
    if(!burst_allocate(s,owner,meta)) {burst_release_unsubmitted(s);goto fail;}
    { uint32_t v[12]={ha,s->twof.backing_a,s->twof.handle_b,s->twof.backing_b,s->twof.handle_a_copy,s->twof.backing_a_copy,
                     RAW_EXTENT,RAW_ALLOC_BYTES,5600,3728,8400,0};
      push_custom_event(s,BUFFER_LEASE,cntpct(),v); }
    mode_snapshot(s,0);
    frame_state(s,TWOF_ALLOCATED,0);
    __atomic_store_n(&s->twof.armed,1u,__ATOMIC_RELEASE);
    return;
fail:
    /* Unsubmitted leases stay owned until idle menu cleanup. Never free a
     * duplicate handle returned by a corrupt allocator twice. */
    frame_state(s,TWOF_FAIL_ALLOC,1);
    __atomic_store_n(&s->twof.armed,0,__ATOMIC_RELEASE);s->status=ST_FAIL;
}

/* TG87 bit7 is the source of native event 4 (10113564), not 0x220.
 * Bind it to the OEM static command and a nearby TG86 frame edge. The frame
 * boundary is an observation, not an optical exposure timestamp or DMA EOF. */
static int frame_edge(struct state *s,uint64_t lower,uint64_t upper,uint64_t *edge) {
    uint32_t n=__atomic_load_n(&s->tg_seq,__ATOMIC_ACQUIRE);
    if(n>CAP_TG || s->irq_contended)return 0;
    for(uint32_t i=0;i<n;i++) {
        const struct irq_event *e=&s->tg_ring[i];
        uint64_t t=((uint64_t)e->hi<<32)|e->lo;
        if((e->tag&65535u)!=87 || !(e->raw0&0x80u) || t<=lower || t>upper)continue;
        for(uint32_t j=0;j<n;j++) {
            const struct irq_event *r=&s->tg_ring[j];
            uint64_t u=((uint64_t)r->hi<<32)|r->lo;
            if((r->tag&65535u)==86 && r->raw0==0x403u && u<=t && t-u<HZ/1000u) {
                *edge=t;return 1;
            }
        }
    }
    return 0;
}
static int a_witness(struct state *s,uint64_t irq) {
    if(irq>cntpct() || !s->twof.t_a_kick || !frame_edge(s,s->twof.t_a_kick,irq,&s->twof.t_tg1))return 0;
    /* Prelude controls are retained separately. They are NOT frame timestamps. */
    uint32_t n=__atomic_load_n(&s->tg_seq,__ATOMIC_ACQUIRE);
    for(uint32_t i=0;i<n;i++) {
        const struct irq_event *e=&s->tg_ring[i];uint64_t t=((uint64_t)e->hi<<32)|e->lo;
        if((e->tag&65535u)!=87 || t<s->twof.alloc_tick || t>=s->twof.t_a_kick)continue;
        if(e->raw0==0x220u)s->twof.prelude_first=t;
        if(e->raw0==0x40010u && s->twof.prelude_first && t>s->twof.prelude_first)s->twof.prelude_second=t;
    }
    return irq>s->twof.t_tg1;
}
static void boundary_event(struct state *s,uint32_t which,uint64_t edge,uint64_t irq) {
    uint64_t delta=which ? edge-s->twof.t_tg1 : 0;
    if(which)delta=edge-s->twof.frames[which-1].edge;
    uint32_t v[12]={which,(uint32_t)edge,(uint32_t)(edge>>32),(uint32_t)irq,(uint32_t)(irq>>32),
        (uint32_t)delta,(uint32_t)(delta>>32),(uint32_t)PERIOD_TICKS,PERIOD_LINES,LINE_CYCLES,
        s->twof.b_submitted,s->twof.stage};
    push_custom_event(s,219,cntpct(),v);
}
/* Extend NORMAL single-frame completion to the selected finite burst.
 * Error/abort STOP paths are untouched. Expiry restores the OEM
 * normal STOP immediately, even if photo_task is not scheduled. */
__attribute__((used,noinline)) uint32_t twof_defer_normal_stop(struct state *s) {
    if(!s || read_phase(s)!=RECORDING || !s->twof.b_hold_stop || !s->twof.b_submitted ||
       !s->twof.b_program_ok || s->twof.reserved ||
       s->twof.stage>=TWOF_FAIL_ALLOC || cntpct()>=s->twof.deadline_b)return 0;
    /* An EOF may only defer STOP if the NEXT independent DMA lease has
     * already been committed. A delayed task cannot recycle the current one. */
    uint32_t n=__atomic_load_n(&s->twof.irq96_b30_cnt,__ATOMIC_ACQUIRE);
    if(n>=20u || n!=s->twof.stop_deferred+1u || s->twof.queued!=n+1u)return 0;
    s->twof.stop_deferred++;
    uint32_t v[12]={s->twof.stage,s->twof.stop_deferred,1,
                   (uint32_t)s->twof.deadline_b,(uint32_t)(s->twof.deadline_b>>32)};
    push_custom_event(s,212,cntpct(),v);
    return 1;
}
static int frame_error(struct state *s,uint64_t since) {
    if(s->twof.reserved)return 1;
    uint32_t n=__atomic_load_n(&s->g0_seq,__ATOMIC_ACQUIRE);
    if(n>CAP_G0 || s->irq_contended)return 1;
    for(uint32_t i=0;i<n;i++) {
        const struct irq_event *e=&s->g0_ring[i];
        uint64_t t=((uint64_t)e->hi<<32)|e->lo;
        if(t<since)continue;
        /* The original fatal STOP branch is latched by Hook227. Generic
         * class bits and unmasked IRQ96 bits are not equivalent to STOP.
         * An unexpected early STOP remains a failure. */
        if((e->tag&65535u)==94 && (e->raw0&8u))return 1;
    }
    return 0;
}
static int b_error(struct state *s) {return s->twof.reserved || frame_error(s,s->twof.t_launch_b0);}
/* The native event-4 return is a photo-task milestone, not a DMA fence.
 * body-v72-01's failure record preceded healthy IRQ96 by 61,689 ticks. Yield inside
 * the existing A-kick + 1,600,000-tick scheduling deadline. No extra timeout,
 * event publication, MMIO or DMA reprogramming is used to obtain this witness. */
static int wait_a_dma(struct state *s,uint64_t *irq_out) {
    struct twof_ctrl *f=&s->twof;
    const uint64_t begin=cntpct(),due=f->t_a_kick+HZ/30u;
    uint32_t reason=2;
    s->status=ST_A_WAIT;
    request_snapshot(s,0);
    for(;;) {
        if(frame_error(s,f->alloc_tick)) {reason=26;break;}
        uint32_t n=__atomic_load_n(&f->irq96_b30_cnt,__ATOMIC_ACQUIRE);
        uint64_t t=__atomic_load_n(&f->irq96_last_tick,__ATOMIC_ACQUIRE);
        if(n) {
            if(a_witness(s,t)) {*irq_out=t;reason=0;}
            break;
        }
        if(!f->t_a_kick || cntpct()>=due) {reason=25;break;}
        f->poll_tick=cntpct();SLEEP(1u);
    }
    uint64_t end=cntpct(),elapsed=end-begin;
    uint32_t v[12]={reason,f->irq96_b30_cnt,(uint32_t)*irq_out,(uint32_t)(*irq_out>>32),
        (uint32_t)due,(uint32_t)(due>>32),(uint32_t)elapsed,(uint32_t)(elapsed>>32),
        f->a_candidate,f->b_submitted,f->stage,0};
    push_custom_event(s,218,end,v);
    if(reason) {frame_state(s,TWOF_FAIL_DMA_A,reason);return 0;}
    return 1;
}
/* A's static waveform is already active. A second TG_ON is a clock-enable
 * request, not a new exposure trigger. Queue the independent B DMA lease and
 * keep the OEM static sequencer alive for precisely one additional boundary.
 * No TG/SPI/geometry/mode writes occur here while A is reading out. */
static uint64_t b_stop_ack(struct state *s) {
    uint32_t n=__atomic_load_n(&s->g0_seq,__ATOMIC_ACQUIRE);
    if(n>CAP_G0 || s->irq_contended)return 0;
    for(uint32_t i=0;i<n;i++) {
        const struct irq_event *e=&s->g0_ring[i];
        uint64_t t=((uint64_t)e->hi<<32)|e->lo;
        if((e->tag&65535u)==94 && (e->raw0&8u) && t>s->twof.t_irq96_b && t>=s->twof.t_tg2+ACTIVE_TICKS)return t;
    }
    return 0;
}
static int burst_failure(struct state *s,unsigned i,uint32_t stage,uint32_t reason) {
    s->twof.failed_index=i;
    burst_frame_event(s,i,4);
    frame_state(s,stage,reason);
    return 0;
}
static uint64_t burst_find_end(struct state *s,unsigned i,uint64_t upper) {
    uint32_t n=__atomic_load_n(&s->g0_seq,__ATOMIC_ACQUIRE);
    if(n>CAP_G0 || s->irq_contended)return 0;
    uint64_t lower=s->twof.frames[i].edge+ACTIVE_TICKS;
    for(uint32_t j=0;j<n;j++) {
        const struct irq_event *e=&s->g0_ring[j];
        uint64_t t=((uint64_t)e->hi<<32)|e->lo;
        if((e->tag&65535u)==94 && (e->raw0&6u)==6u && t>=lower && t<=upper)return t;
    }
    return 0; /* End candidate, not a substitute for all-row RAW validation. */
}
static int burst_queue(struct state *s,unsigned i) {
    struct twof_ctrl *f=&s->twof;struct capture_frame *p=&f->frames[i];
    uint64_t due=f->t_tg1+(uint64_t)i*PERIOD_TICKS;
    if(octet(G0_MODE_BYTE)!=f->saved_mode || !(f->saved_mode&1u) ||
       octet(PHOTO_REQUEST+0x99u)!=f->saved_cont)
        return burst_failure(s,i,TWOF_FAIL_MODE,42);
    if(f->irq96_b30_cnt!=i || cntpct()>=due-EDGE_TOLERANCE)
        return burst_failure(s,i,TWOF_FAIL_DEADLINE,43);
    const uint32_t *bank=f->programmed_bank[0];
    if(!(f->programmed_mask&1u) || bank[0]!=f->frames[i-1].backing || bank[1] || bank[2] || bank[3])
        return burst_failure(s,i,TWOF_FAIL_BANK,44);
    f->active_index=i;f->b_program_ok=0;f->b_hold_stop=1;f->b_submitted=1;
    p->submitted=1;p->launch_begin=cntpct();
    if(i==1)f->t_launch_b0=p->launch_begin;
    uint32_t rc=GROUP0_PREPARE_LAUNCH(p->leaf,0);
    p->launch_end=cntpct();if(i==1)f->t_launch_b1=p->launch_end;
    __asm__ volatile("dsb sy" ::: "memory");
    uint32_t v[12]={i,p->handle,p->backing,(uint32_t)p->launch_begin,(uint32_t)(p->launch_begin>>32),
        (uint32_t)p->launch_end,(uint32_t)(p->launch_end>>32),bank[0],bank[1],bank[2],bank[3],rc};
    push_custom_event(s,225,cntpct(),v);
    if(rc!=1u || bank[0]!=p->backing || bank[1] || bank[2] || bank[3] || !raw_layout(p->handle))
        return burst_failure(s,i,TWOF_FAIL_BANK,45);
    if(p->launch_end>=due-EDGE_TOLERANCE)
        return burst_failure(s,i,TWOF_FAIL_DEADLINE,38);
    f->b_program_ok=1;
    __atomic_store_n(&f->queued,i+1u,__ATOMIC_RELEASE);
    return 1;
}
static int burst_wait_frame(struct state *s,unsigned i) {
    struct twof_ctrl *f=&s->twof;struct capture_frame *p=&f->frames[i];
    uint64_t due=f->t_tg1+(uint64_t)i*PERIOD_TICKS;
    while(cntpct()<due+PERIOD_TICKS) {
        if(octet(G0_MODE_BYTE)!=f->saved_mode || octet(PHOTO_REQUEST+0x99u)!=f->saved_cont)
            return burst_failure(s,i,TWOF_FAIL_MODE,34);
        if(b_error(s))return burst_failure(s,i,TWOF_FAIL_DMA_B,23);
        const uint32_t *bank=f->programmed_bank[0];
        if(bank[0]!=p->backing || bank[1] || bank[2] || bank[3])
            return burst_failure(s,i,TWOF_FAIL_BANK,41);
        uint32_t n=__atomic_load_n(&f->irq96_b30_cnt,__ATOMIC_ACQUIRE);
        uint64_t t=__atomic_load_n(&f->irq96_last_tick,__ATOMIC_ACQUIRE),edge=0;
        if(n>i+1u)return burst_failure(s,i,TWOF_FAIL_TIMING,46);
        if(n==i+1u && t>cntpct())return burst_failure(s,i,TWOF_FAIL_TIMING,37);
        if(n==i+1u && t>p->launch_end && frame_edge(s,p->launch_end,t,&edge)) {
            uint64_t error=edge>due ? edge-due : due-edge;
            if(error>EDGE_TOLERANCE)return burst_failure(s,i,TWOF_FAIL_TIMING,32);
            struct capture_frame *previous=&f->frames[i-1];
            previous->frame_end=burst_find_end(s,i-1,edge);
            if(!previous->frame_end)return burst_failure(s,i-1,i==1 ? TWOF_FAIL_DMA_A : TWOF_FAIL_DMA_B,47);
            f->end_mask|=1u<<(i-1);burst_frame_event(s,i-1,3);
            p->edge=edge;p->notification=t;p->notified=1;
            f->notified=i+1u;f->t_tg2=edge;f->t_irq96_b=t;
            boundary_event(s,i,edge,t);burst_frame_event(s,i,2);
            return 1;
        }
        f->poll_tick=cntpct();SLEEP(1u);
    }
    return burst_failure(s,i,TWOF_FAIL_DMA_B,24);
}
static void burst_continue_twenty(struct state *s) {
    struct twof_ctrl *f=&s->twof;
    f->frames[0].edge=f->t_tg1;f->frames[0].notification=f->t_irq96_a;f->frames[0].notified=1;
    f->notified=1;f->deadline_b=f->t_tg1+20u*PERIOD_TICKS;
    burst_frame_event(s,0,2);
    for(unsigned i=1;i<20;i++) {
        if(!burst_queue(s,i) || !burst_wait_frame(s,i)) {
            f->b_hold_stop=0;if(f->b_submitted)GROUP0_STOP(0u);return;
        }
    }
    f->b_candidate=1;f->pending_stage=TWOF_TWO_BOUNDARIES;
    frame_state(s,TWOF_TWO_BOUNDARIES,36);f->b_hold_stop=0;
    /* Return at the LAST start notification: OEM TG_OFF prevents frame 21,
     * while the native final-frame EOF/STOP/drain runs to completion. */
}
static int burst_complete_drain(struct state *s,uint64_t ack) {
    struct twof_ctrl *f=&s->twof;
    if(f->notified!=20 || f->queued!=20 || !f->b_candidate || !ack)return 0;
    for(unsigned i=0;i<20;i++) {
        struct capture_frame *p=&f->frames[i];
        uint64_t upper=i<19 ? f->frames[i+1].edge : ack;
        uint64_t end=burst_find_end(s,i,upper);
        if(!p->submitted || !p->notified || !end) {f->failed_index=i;return 0;}
        if(!(f->end_mask&(1u<<i))) {p->frame_end=end;f->end_mask|=1u<<i;burst_frame_event(s,i,3);}
    }
    return f->end_mask==0xfffffu;
}
__attribute__((used,noinline)) void twof_run_burst(struct state *s,uint32_t original_photo_status) {
    if(!s || read_phase(s)!=RECORDING || !s->twof.armed || s->twof.stage!=TWOF_ALLOCATED)return;
    s->twof.original_photo_status=original_photo_status;
    if(original_photo_status) {
        request_snapshot(s,3);
        frame_state(s,TWOF_FAIL_TRIGGER,29);goto out;
    }
    uint64_t irq=0;
    if(!wait_a_dma(s,&irq))goto out;
    s->twof.t_irq96_a=irq;s->twof.a_candidate=1;
    s->twof.pending_stage=TWOF_A_SNAPSHOT;
    s->twof.saved_mode=octet(G0_MODE_BYTE);
    s->twof.saved_cont=octet(PHOTO_REQUEST+0x99u);
    mode_snapshot(s,1);
    request_snapshot(s,1);
    uint64_t due=s->twof.t_tg1+PERIOD_TICKS;
    boundary_event(s,0,s->twof.t_tg1,irq);
    /* Only the post-static-command waveform is eligible for continuation.
     * The period-source hook selects compiled C30 timing without writing the
     * original request flag+3c. Live View and prelude waveforms cannot qualify. */
    if(s->twof.a_tg_mask!=3u || s->twof.a_tg_ctrl_mask!=3u ||
       s->twof.a_tg_cycles[0]!=LINE_CYCLES || s->twof.a_tg_cycles[1]!=LINE_CYCLES ||
       s->twof.a_tg_period[0]!=PERIOD_LINES || s->twof.a_tg_period[1]!=PERIOD_LINES ||
       s->twof.a_tg_ctrl[0]!=0x11022u || s->twof.a_tg_ctrl[1]!=0x11122u) {
        frame_state(s,TWOF_FAIL_TIMING,30);goto out;
    }
    if(!exposure_bound(s)){frame_state(s,TWOF_FAIL_TIMING,51);goto out;}
    if(!s->twof.t_a_kick || cntpct()>=due ||
       octet(PHOTO_REQUEST)!=5u || half(PHOTO_REQUEST,0xa8)!=490u ||
       (word(PHOTO_REQUEST,0xa0)!=4896u && word(PHOTO_REQUEST,0xa0)!=4898u) ||
       !word(0xc18e4fecu,0x14)) {
        frame_state(s,TWOF_FAIL_DEADLINE,10);goto out;
    }
    burst_continue_twenty(s);
    mode_snapshot(s,2);
out:
    s->twof.b_hold_stop=0;
    /* The trigger path is photo_task-only. No long-wait ROM entry is used.
     * Native teardown resumes after the yielding B readout state. */
    __atomic_store_n(&s->twof.armed,0,__ATOMIC_RELEASE);
}

__attribute__((used,noinline)) void twof_on_post_a(struct state *s,uint32_t image) {
    if(!s || read_phase(s)!=RECORDING || !s->twof.a_candidate || s->twof.a_copy_ready ||
       image!=s->twof.image_a)return;
    if(s->twof.b_submitted && !burst_complete_drain(s,b_stop_ack(s))) {
        s->twof.b_hold_stop=0;
        if(s->twof.stage<TWOF_FAIL_ALLOC)frame_state(s,TWOF_FAIL_LIFETIME,48);
        return;
    }
    if(s->twof.b_submitted && (!s->twof.b_candidate || !b_stop_ack(s))) {
        /* OEM handed A off before our second readout is drained. Do not run
         * a 31 MB snapshot against that unexpected overlapping lifecycle. */
        if(!s->twof.reserved)s->twof.reserved=4;
        s->twof.b_hold_stop=0;
        if(s->twof.stage<TWOF_FAIL_ALLOC)frame_state(s,TWOF_FAIL_LIFETIME,35);
        return;
    }
    /* A late IRQ96 error after B's notification must survive STOP/drain and
     * complete-looking data. A may still be snapshotted for diagnostics. */
    if(s->twof.b_submitted && s->twof.reserved && s->twof.stage<TWOF_FAIL_ALLOC)
        frame_state(s,TWOF_FAIL_DMA_B,39);
    if(s->twof.b_candidate && s->twof.stage<TWOF_FAIL_ALLOC) {
        uint64_t end=b_stop_ack(s),extra=0;
        if(s->twof.t_static_off && s->twof.t_static_off<end)end=s->twof.t_static_off;
        if(frame_edge(s,s->twof.t_tg2,end,&extra))
            frame_state(s,TWOF_FAIL_TIMING,40); /* B may have been overwritten by a third cycle. */
    }
    if(word(image,0x1ec)!=s->twof.handle_a || !raw_layout(s->twof.handle_a) ||
       word(s->twof.handle_a,0x34)!=s->twof.backing_a || !s->twof.handle_a_copy) {
        frame_state(s,TWOF_FAIL_LIFETIME,7);s->status=ST_FAIL;return;
    }
    /* OEM has handed A to post-processing. Snapshot before the displaced
     * post-processing stores. No A copy from an IRQ/unfinished readout. */
    uint64_t begin=cntpct();
    INVALIDATE((void *)(uintptr_t)s->twof.backing_a,RAW_ALLOC_BYTES);
    MEMCPY((void *)(uintptr_t)s->twof.backing_a_copy,
           (const void *)(uintptr_t)s->twof.backing_a,RAW_EXTENT);
    CLEAN((void *)(uintptr_t)s->twof.backing_a_copy,RAW_ALLOC_BYTES);
    s->twof.a_copy_ready=1;
    { uint32_t v[12]={0,s->twof.backing_a,s->twof.backing_a_copy,RAW_EXTENT,
                     5600,3728,8400,(uint32_t)(cntpct()-begin),0,0,0,0};
      push_custom_event(s,RAW_SNAPSHOT,cntpct(),v); }
    if(s->twof.b_candidate && !b_stop_ack(s)) {
        frame_state(s,TWOF_FAIL_DMA_B,33);
    } else if(s->twof.stage==TWOF_ALLOCATED || s->twof.stage==TWOF_TWO_BOUNDARIES) {
        frame_state(s,s->twof.b_candidate ? TWOF_PAIR_PENDING : s->twof.pending_stage,8);
    }
    /* TWOF_CAPTURED is deliberately unreachable until real B exposure, DMA
     * completion AND independent full-data acceptance have an implemented path. */
    s->status=s->twof.stage>=TWOF_FAIL_ALLOC ? failure_status(s->twof.stage) :
        10u;
    if(s->twof.stage==TWOF_PAIR_PENDING){
        __atomic_store_n(&s->wake,1,__ATOMIC_RELEASE);
        if(TASK_POST(s->task,1)) {
            s->status=C30_WAKE_ERROR;__atomic_store_n(&s->wake,3,__ATOMIC_RELEASE);
        }
    }
}

static int software_idle(void) { return !(word(SW,0)&BITS) && PHOTO_PHASE()==0 && !(word(SW,0)&BITS); }
static int close_fd(struct state *s) {
    if(s->fd<0)return 1;
    if(CLOSE(s->fd))return 0;
    s->fd=-1;return 1;
}
static uint32_t staged_read(int32_t fd,uint8_t *b,uint32_t n,uint32_t *got) {
    INVALIDATE(b,n); uint32_t rc=READ(fd,b,n,got); INVALIDATE(b,n);return rc;
}

struct span { const uint8_t *ptr; uint32_t len; };

static void copy_spans(const struct span *sp, unsigned count, uint32_t off, uint8_t *dst, uint32_t len) {
    uint32_t pos=0, out=0;
    for(unsigned i=0;i<count && out<len;i++) {
        if(off+out < pos+sp[i].len) {
            uint32_t start=(off+out)-pos;
            uint32_t take=sp[i].len-start;
            if(take>len-out) take=len-out;
            for(uint32_t k=0;k<take;k++) dst[out+k]=sp[i].ptr[start+k];
            out+=take;
        }
        pos+=sp[i].len;
    }
}

static int compare_spans(const struct span *sp, unsigned count, uint32_t off, const uint8_t *buf, uint32_t len) {
    uint32_t pos=0, done=0;
    for(unsigned i=0;i<count && done<len;i++) {
        if(off+done < pos+sp[i].len) {
            uint32_t start=(off+done)-pos;
            uint32_t take=sp[i].len-start;
            if(take>len-done) take=len-done;
            for(uint32_t k=0;k<take;k++) if(buf[done+k]!=sp[i].ptr[start+k]) return 0;
            done+=take;
        }
        pos+=sp[i].len;
    }
    return done==len;
}

static int export_log(struct state *s, unsigned *out_idx) {
    if(!close_fd(s))return 0;
    struct span sp[4] = {
        { (const uint8_t *)&s->trace, HEADER + s->trace.count * STRIDE },
        { (const uint8_t *)&s->irq_hdr, IRQ_HEADER },
        { (const uint8_t *)s->tg_ring, s->irq_hdr.tg_count * IRQ_STRIDE },
        { (const uint8_t *)s->g0_ring, s->irq_hdr.g0_count * IRQ_STRIDE },
    };
    const uint32_t total = sp[0].len + sp[1].len + sp[2].len + sp[3].len;
    uint8_t *buf=(void *)(((uintptr_t)s->dma+63u)&~(uintptr_t)63u);
    for(unsigned i=0;i<32;i++) {
        if(!software_idle())return 0;
        char path[]="A:\\Z30\\C3T000.BIN";
        path[11]=(char)('0'+i/10);path[12]=(char)('0'+i%10);
        char rawpath[]="A:\\Z30\\FTA000.NEF";
        rawpath[11]=path[11];rawpath[12]=path[12];
        int occupied=0;
        for(unsigned k=0;k<CAPTURE_FRAMES;k++) {
            rawpath[9]=(char)('A'+k);
            int32_t rf=OPEN(rawpath,0,0);
            if(rf>=0) {s->fd=rf;if(!close_fd(s))return 0;occupied=1;}
            else if((uint32_t)rf!=FILE_MISSING)return 0;
        }
#if C30_STRIPES
        /* Do not claim a group with an orphan checkpoint from any trial. */
        char reportpath[]="A:\\Z30\\VAP000.BIN";
        reportpath[11]=path[11];reportpath[12]=path[12];
        const char reserved[]="ABCDEFRX";
        for(unsigned k=0;k<sizeof(reserved)-1&&!occupied;k++) {
            reportpath[8]=reserved[k];
            int32_t f=OPEN(reportpath,0,0);
            if(f>=0){s->fd=f;if(!close_fd(s))return 0;occupied=1;}
            else if((uint32_t)f!=FILE_MISSING)return 0;
        }
#endif
        if(occupied)continue;
        int32_t fd=OPEN(path,0,0);
        if(fd>=0) {s->fd=fd;if(!close_fd(s))return 0;continue;}
        if((uint32_t)fd!=FILE_MISSING || !software_idle())return 0;
        s->fd=OPEN(path,0x101,0);if(s->fd<0)return 0;
        uint32_t off=0;
        for(unsigned j=0;off<total && j<512;j++) {
            uint32_t n=total-off,got=0;if(n>CHUNK)n=CHUNK;
            if(!software_idle())break;
            copy_spans(sp,4,off,buf,n);
            CLEAN(buf,n);
            if(!software_idle() || WRITE(s->fd,buf,n,&got) || !got || got>n)break;
            off+=got;
        }
        if(!close_fd(s) || off!=total || !software_idle())return 0;
        s->fd=OPEN(path,0,0);if(s->fd<0)return 0;
        off=0;
        for(unsigned j=0;off<total && j<512;j++) {
            uint32_t n=total-off,got=0;if(n>CHUNK)n=CHUNK;
            if(!software_idle() || staged_read(s->fd,buf,n,&got) || !got || got>n)break;
            if(!compare_spans(sp,4,off,buf,got)) {close_fd(s);return 0;}
            off+=got;
        }
        uint32_t extra=1;
        int exact=off==total && software_idle() && !staged_read(s->fd,buf,1,&extra) && !extra;
        if(close_fd(s) && exact) { *out_idx = i; return 1; }
        return 0;
    }
    return 0;
}

#include "uncompressed_save.inc"

#include "fill422.inc"
#if C30_STRIPES
#include "hw111.inc"
#else
#include "hw11.inc"
#endif
#include "c30_auto.inc"
static void menu_action(struct state *s,uint32_t row,volatile uint32_t *active_slot) {
    if(!s || row>2)return;
    uint32_t p=read_phase(s);
    if(row==0 && p==OFF) {
        if(!software_idle()){s->status=ST_WAIT;return;}
        struct trace *t=&s->trace;
        t->magic=0x354f3343u;t->version=7;t->header=HEADER;t->stride=STRIDE;t->capacity=CAP;
        t->loader=LOADER;t->firmware=FW;t->build=BUILD;t->clock_hz=HZ;
        t->count=0;t->dropped=0;t->overflow=0;t->contention=0;t->overwrite=0;t->flags=0;
        s->session=0;s->next_gen=0;s->raw_uncertain=0;
        __atomic_store_n(&s->tg_seq,0,__ATOMIC_RELAXED);
        __atomic_store_n(&s->g0_seq,0,__ATOMIC_RELAXED);
        __atomic_store_n(&s->g0_overflow,0,__ATOMIC_RELAXED);
        __atomic_store_n(&s->irq_contended,0,__ATOMIC_RELAXED);
        uint8_t *z = (uint8_t *)&s->twof;
        for(unsigned i=0;i<sizeof(s->twof);i++) z[i]=0;
        s->u_next=0;s->u_idx=0;memset(s->report,0,sizeof(s->report));
        s->exp_b8=s->exp_bc=s->exp_packet=0;
        s->twof.stage = TWOF_ARMED;
        __atomic_store_n(&s->twof.armed, 0u, __ATOMIC_RELEASE);
        phase(s,RECORDING);
        if(active_slot) __atomic_store_n(active_slot,(uint32_t)(uintptr_t)s,__ATOMIC_RELEASE);
        s->status=ST_ARMED;
    } else if(row==1 && p==RECORDING) {
        if(!software_idle()){s->status=ST_WAIT;return;}
        if(s->twof.stage==TWOF_PAIR_PENDING&&!u10_key(s)&&s->trace.count<CAP) {
            s->status=U10_WAIT_A;return;
        }
        if(s->twof.armed){s->status=ST_WAIT;return;}
        burst_release_unsubmitted(s);
        for(unsigned i=1;i<20;i++)if(s->twof.frames[i].handle)
            burst_lease_event(s,i,3,s->twof.frames[i].handle,s->twof.frames[i].backing);
        if(s->twof.handle_a_copy)burst_lease_event(s,20,3,s->twof.handle_a_copy,s->twof.backing_a_copy);
        {uint32_t v[12]={s->twof.handle_b,s->twof.backing_b,s->twof.b_submitted,
                         s->twof.handle_a_copy,s->twof.backing_a_copy,s->twof.a_copy_ready,
                         RAW_EXTENT,s->twof.stage,0,0,0,0};
         push_custom_event(s,BUFFER_RETAINED,cntpct(),v);}
        __atomic_store_n(&s->twof.armed, 0u, __ATOMIC_RELEASE);
        if(active_slot) __atomic_store_n(active_slot,0u,__ATOMIC_RELEASE);
        if(!claim(&s->lock)){s->status=ST_BUSY;return;}
        phase(s,FROZEN);unlock(&s->lock);
        if(s->twof.stage==TWOF_CAPTURED) s->status=ST_CAPTURED;
        else if(s->twof.stage>=TWOF_FAIL_ALLOC) s->status=failure_status(s->twof.stage);
        else if(s->twof.a_copy_ready) s->status=10u;
        else s->status=ST_FAIL;
    } else if(row==2 && (p==FROZEN
                           )) {
        struct trace *t=&s->trace;
        uint32_t tg_total=__atomic_load_n(&s->tg_seq,__ATOMIC_ACQUIRE);
        uint32_t g0_total=__atomic_load_n(&s->g0_seq,__ATOMIC_ACQUIRE);
        s->irq_hdr.tg_count=tg_total<CAP_TG ? tg_total : CAP_TG;
        s->irq_hdr.tg_seq_total=tg_total;
        s->irq_hdr.g0_count=g0_total<CAP_G0 ? g0_total : CAP_G0;
        s->irq_hdr.g0_seq_total=g0_total;
        if(!t->count && !s->irq_hdr.tg_count && !s->irq_hdr.g0_count){s->status=ST_EMPTY;return;}
        if(!software_idle()){s->status=ST_WAIT;return;}
        t->contention=__atomic_load_n(&s->contended[0],__ATOMIC_RELAXED)+__atomic_load_n(&s->contended[1],__ATOMIC_RELAXED);
        t->flags=(__atomic_load_n(&s->raw_uncertain,__ATOMIC_RELAXED) ? 1u : 0u) |
                 (__atomic_load_n(&s->irq_contended,__ATOMIC_RELAXED) ? 2u : 0u);
        t->dropped=t->overflow+t->contention;
        if(t->dropped<t->overflow)t->dropped=UINT32_MAX;
        uint32_t x=crc(~0u,(const uint8_t *)t,HEADER-4);
        x=crc(x,(const uint8_t *)t->events,t->count*STRIDE);
        x=crc(x,(const uint8_t *)&s->irq_hdr,IRQ_HEADER);
        x=crc(x,(const uint8_t *)s->tg_ring,s->irq_hdr.tg_count*IRQ_STRIDE);
        t->crc=~crc(x,(const uint8_t *)s->g0_ring,s->irq_hdr.g0_count*IRQ_STRIDE);
        unsigned idx = 0;
        if(!s->u_idx) {
            if(!export_log(s,&idx)){s->status=ST_IO;return;}
            s->u_idx=idx+1;
        }
        if(s->twof.stage>=TWOF_FAIL_ALLOC){s->status=12u;phase(s,SAVED);return;}
        if(t->dropped||t->flags||tg_total>CAP_TG||g0_total>CAP_G0){s->status=TEST_TRACE;return;}
        u10_export(s,s->u_idx-1);
    }
}

__attribute__((used,noinline)) void observer_action(struct state *s,uint32_t row,volatile uint32_t *active_slot
        ,const uint32_t *entries
        ) {
    c30_action(s,row,active_slot,entries);
}
