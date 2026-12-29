/* Event dispatcher for C20 burst. One owner only. Hardware adapters report
 * generation-bound facts, not guessed delays. No OS calls or MMIO here. */
#ifndef C20_STREAM_H
#define C20_STREAM_H
#include "../jpeg_fifo.h"
typedef uint32_t u32;
typedef uint64_t u64;
enum { READY=1, M_DONE=2, M_RETIRED=3, J_DONE=4, FILE_CLOSED=5, SWITCHED=6, TAIL_DONE=7 };
enum { DO_NOTHING=0, START_M=1, START_J=2, START_SD=4, SWITCH=8, START_TAIL=16 };
enum { FAST=0, BARRIER=1, WAIT_ACK=2, SUSTAIN=3 };
enum { E_LATE=1,E_PRESSURE,E_G0,E_M,E_REUSE,E_J,E_WRITE,E_BARRIER,E_LEASE,E_CLOCK };
#define Q20 7348u
#ifndef BURST_LIMIT
#define BURST_LIMIT 96u
#endif
#define CPU_MS 48000ull
#ifndef TAIL_SLOTS
#define TAIL_SLOTS 1u
#endif
#define RAW_COUNT 25u
#define RAW_LIMIT 23u
#define YC_COUNT 2u
typedef struct {
    JQueue q;
    u32 a,visible,m,r,j,w,mode,active,stop,error,template_ready;
    u32 raw[RAW_COUNT],yc[YC_COUNT];
    u32 maxraw,maxyc,maxjpeg,jobaddr;
    u32 tail_bytes, tail_dst, moves;
    u64 reserved;
} Control;
typedef struct {u32 type,gen,slot,addr,n;} Command;
static u32 larger(u32 a,u32 b){return a>b?a:b;}
/* Long-tail model uses an externally supplied phase function only.
 * The camera build remains fixed Q20 and has no dynamic TG writes. */
#ifdef MODEL_PHASE
static u64 phase(u32 edge);
#else
_Static_assert(BURST_LIMIT<=500u,"phase width");
static u64 phase(u32 edge){return (edge*Q20*980u+1u)/3u;}
#endif
#define BASE_FRAMES 60u
/* Park after in-flight M/J and SD. Never lose pending RAW. */
static void plan_handoff(Control *s){
    if(s->mode==FAST && s->stop && !s->error) s->mode=BARRIER;
}
static u32 yc_slot(const Control *s,u32 i){
    (void)s; return i%YC_COUNT;
}
static void fail(Control *s,u32 code){
    s->stop=1;
    if(!s->error)s->error=code;
}
static int admit(Control *s,u64 now,u32 held,u32 bank_ok){
    if(s->stop)return 0;
    if(!held){s->stop=1;return 0;}
    if(s->a>=BURST_LIMIT){fail(s,E_CLOCK);return 0;}
    u64 due=phase(s->a);
    if(!bank_ok || now+960<due || now>due+960){fail(s,E_LATE);return 0;}
    u32 i=s->a,slot=i%RAW_COUNT;
    if(i-s->r>=RAW_LIMIT){s->stop=E_PRESSURE;return 0;}
    if(s->raw[slot]){fail(s,E_REUSE);return 0;}
    s->raw[slot]=i+1u;s->a++;
    s->maxraw=larger(s->maxraw,s->a-s->r);
    return 1;
}
/* READY=G0 visible in memory, M_DONE=Y/C ready. M_RETIRED is a separate
 * positive fence covering both engines. Output is held through file close. */
static void complete(Control *s,u32 type,u32 i,u32 n,u32 ok){
    /* A capture error stops dispatch, but IO already in progress can still
     * report a successful close, and a validated JPEG can still publish. */
    if(s->error && !(ok && (type==J_DONE || type==FILE_CLOSED)))return;
    switch(type){
    case READY:
        if(!ok||i!=s->visible||i>=s->a||s->raw[i%RAW_COUNT]!=i+1){fail(s,E_G0);break;}
        ++s->visible;break;
    case M_DONE:
        if(!ok||!(s->active&START_M)||i!=s->m||s->yc[yc_slot(s,i)]!=i+1){fail(s,E_M);break;}
        ++s->m;s->active&=~START_M;break;
    case M_RETIRED:
        if(!ok||i!=s->r||i>=s->m||s->raw[i%RAW_COUNT]!=i+1){fail(s,E_REUSE);break;}
        s->raw[i%RAW_COUNT]=0;++s->r;break;
    case J_DONE:
        if(!(s->active&START_J)||i!=s->j||s->yc[yc_slot(s,i)]!=i+1||
           !ok||!s->q.pending||i!=s->q.put||n<600||n>OUT_MAX){fail(s,E_J);break;}
        if(!jq_publish(&s->q,i,n,1)){fail(s,E_J);break;}
        s->yc[yc_slot(s,i)]=0;++s->j;s->active&=~START_J;break;
    case FILE_CLOSED:
        if(!(s->active&START_SD)||i!=s->w||!jq_retire(&s->q,i,n,ok)){fail(s,E_WRITE);break;}
        ++s->w;s->active&=~START_SD;break;
    default:fail(s,E_CLOCK);
    }
}
/* Before committing another RAW, cover every as-yet unpublished Y/C
 * with the largest valid JPEG debit, plus one complete hardware window.
 * At most one physical wrap can occur over this bounded lookahead. */
static int can_finish_yc(const Control *s){
    const JQueue *q=&s->q;
    u32 prior=s->m-s->j;
    u32 need=OUT_WINDOW+prior*((OUT_MAX+511u)&~511u);
    u32 room=q->span-q->cursor;
    if(room<OUT_WINDOW) need+=room;
    else if(room<need) need+=OUT_WINDOW-512u;
    return q->span>=q->used && q->span-q->used>=need;
}
static Command issue(Control *s,u64 now){
    const Command idle={0};
    if(s->error || s->mode==WAIT_ACK)return idle;
    /* can_finish_yc reserves enough space to finish already-started M/J.
     * Do not launch another SD write inside the foreground handoff. */
    if(s->mode==BARRIER && s->m==s->j && !(s->active&START_M))return idle;
    (void)now;
    int sd_allowed=s->mode==SUSTAIN || s->mode==FAST;
    if(sd_allowed && s->w<s->j && !(s->active&START_SD)){
        const Ticket *t=jq_front(&s->q,s->w);
        if(!t){fail(s,E_LEASE);return idle;}
        s->active|=START_SD;
        return (Command){START_SD,s->w,0,t->addr,t->length};
    }
    if(!(s->active&START_J)&&s->j<s->m){
        u32 i=s->j;
        if(s->yc[yc_slot(s,i)]!=i+1){fail(s,E_J);return idle;}
        u32 addr=jq_reserve(&s->q,i);
        if(addr){
            s->active|=START_J;s->jobaddr=addr;
            s->maxjpeg=larger(s->maxjpeg,i+1-s->w);
            return (Command){START_J,i,yc_slot(s,i),addr,OUT_WINDOW};
        }
    }
    if(s->mode!=BARRIER && (s->mode!=SUSTAIN || s->m-s->j<TAIL_SLOTS) && s->template_ready && !(s->active&START_M)&&s->m<s->visible&&s->m-s->j<YC_COUNT && can_finish_yc(s)){
        u32 i=s->m;
        if(s->raw[i%RAW_COUNT]!=i+1||s->yc[yc_slot(s,i)]){fail(s,E_LEASE);return idle;}
        s->yc[yc_slot(s,i)]=i+1;s->active|=START_M;
        s->maxyc=larger(s->maxyc,i+1-s->j);
        return (Command){START_M,i,i%RAW_COUNT,yc_slot(s,i),0};
    }
    return idle;
}
#endif

