#ifndef C20_FIFO_H
#define C20_FIFO_H
#include <stdint.h>
/* One owner at a time. Production cache-fix build enforces single-segment
 * 68-unit Pool 16 FIFO (no 38+38 split or START_TAIL cross-segment copy).
 * In streaming mode only the event dispatcher mutates this queue. No raw
 * pointers from the caller are accepted as proof of completion. */
#define OUT_UNIT 3459072u
#define OUT_BYTES (68u*OUT_UNIT)
#define OUT_WINDOW (5u*OUT_UNIT)
#define OUT_MAX 6711180u
#define OUT_MASK 127u
typedef struct {uint32_t addr, length, debit;} Ticket;
typedef struct {
    uint32_t base[2], span, cursor, used, high;
    uint32_t put, pop, pending, start, skip, switches;
    Ticket ticket[OUT_MASK+1];
} JQueue;
static int jq_init(JQueue *q,uint32_t a,uint32_t b){
    uint32_t span=OUT_BYTES;
    if (b || (a&511u) || a<0xd4e00000u || a>0xe55e8000u-span) return 0;
    q->base[0]=a;q->base[1]=0;q->span=span;
    q->put=q->pop=q->cursor=q->used=q->high=q->pending=q->start=q->skip=q->switches=0;
    return 1;
}
static uint32_t jq_reserve(JQueue *q,uint32_t gen){
    if(!q->span || q->pending || gen!=q->put || gen==UINT32_MAX ||
       gen-q->pop>OUT_MASK)return 0;
    uint32_t p=q->cursor,off=p>=q->span?p-q->span:p;
    uint32_t pad=q->span-off<OUT_WINDOW?q->span-off:0;
    if(OUT_BYTES-q->used<pad+OUT_WINDOW)return 0;
    p+=pad;
    if(p==OUT_BYTES)p=0;
    q->pending=1;q->start=p;q->skip=pad;
    uint32_t peak=q->used+pad+OUT_WINDOW;
    if(peak>q->high)q->high=peak;
    return p>=q->span?q->base[1]+p-q->span:q->base[0]+p;
}
static int jq_publish(JQueue *q,uint32_t gen,uint32_t bytes,int fence){
    if(!fence || !q->pending || gen!=q->put || bytes<600 || bytes>OUT_MAX)return 0;
    uint32_t p=q->start,n=(bytes+511u)&~511u;
    Ticket *t=&q->ticket[gen&OUT_MASK];
    t->addr=p>=q->span?q->base[1]+(p-q->span):q->base[0]+p;
    t->length=bytes;t->debit=n+q->skip;
    q->used+=t->debit;q->cursor=p+n;
    if(q->skip)q->switches++;
    q->put++;q->pending=0;
    return 1;
}
static const Ticket *jq_front(const JQueue *q,uint32_t gen){
    if(gen!=q->pop || gen>=q->put)return 0;
    return &q->ticket[gen&OUT_MASK];
}
static int jq_retire(JQueue *q,uint32_t gen,uint32_t bytes,int closed){
    const Ticket *t=jq_front(q,gen);
    if(!t || !closed || t->length!=bytes || t->debit>q->used)return 0;
    q->used-=t->debit;q->pop++;
    if(!q->used && !q->pending)q->cursor=0;
    return 1;
}
#endif
