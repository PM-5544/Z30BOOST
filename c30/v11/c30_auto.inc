/* WL precapture_capture native event task ABI. The task and event stay in
 * WL's lifetime allocation. No filesystem, heap or sleeping in a capture tap. */
#define EV_CREATE ((void (*)(void *,void *))0x10199d79u)
#define TASK_CREATE ((int (*)(void *,uint32_t,void *))0x10219877u)
#define TASK_START ((int (*)(void *))0x10199cd7u)
#define TASK_DISPATCH ((void (*)(void *))0x10199c91u)

static void menu_action(struct state *,uint32_t,volatile uint32_t *);

/* One serialized event per completed snapshot. The dispatcher is dormant
 * before then; a second menu press cannot race a worker or recycle a lease. */
__attribute__((used,noinline)) void c30_worker(struct state *s,uint32_t event) {
    if(!s || !(event&1) || !__atomic_load_n(&s->wake,__ATOMIC_ACQUIRE))return;
    for(unsigned i=0;!claim(&s->u_lock);i++){
        if(i>=100){s->status=ST_BUSY;return;}
        SLEEP(10);
    }
    if(read_phase(s)!=RECORDING || s->twof.stage!=TWOF_PAIR_PENDING ||
       !s->twof.a_copy_ready || s->twof.armed || s->wake!=1)goto done;
    s->wake=2;
    unsigned stable=0;
    for(unsigned poll=0;poll<300;poll++) {
        SLEEP(100);
        if(!__atomic_load_n(&s->writer_seen,__ATOMIC_ACQUIRE)) {
            s->status=U10_WAIT_A;continue;
        }
        if(!software_idle()){s->status=C30_RELEASE;stable=0;continue;}
        if(++stable<2)continue;
        if(!claim(&s->lock))continue;
        unsigned key=u10_key(s);
        unlock(&s->lock);
        if(!key){s->status=U10_NO_SOURCE;goto stop;}
        menu_action(s,1,s->active_ptr);
        if(read_phase(s)!=FROZEN)goto stop;
        s->report[9]=s->trace.count;
        s->report[10]=s->g0_seq;
        /* menu_action seals health and CRC, persists C3T, then validates
         * all leases before the first export, including on a failed trace. */
        for(unsigned i=0;i<20;i++){
            uint64_t tick=cntpct();
            s->report[40+i*14+12]=tick;s->report[40+i*14+13]=tick>>32;
            s->status=C30_ENCODING+i;
            menu_action(s,2,s->active_ptr);
#if C30_STRIPES
            if(s->u_next!=i+1 || s->status!=U10_SAVED_A+i){
                if(s->report[35]>=4)s->status=TEST_BUSY;
                goto stop;
            }
#else
            if(s->u_next!=i+1 || s->status!=U10_SAVED_A+i)goto stop;
#endif
            if(i==0||i==4||i==9||i==14||i==19){
                if(!checkpoint(s,i?'C'+i/5:'A'))s->report[34]|=1u<<i;
            }
        }
#if !C30_STRIPES
        s->status=TEST_BUSY;
#endif
        s->report[11]=s->u_next;
#if C30_STRIPES
        s->status=(s->report[35]==0 && s->report[36]==551)?TEST_OK:TEST_FAIL;
        if(s->report[34])s->status=TEST_LOG;
#else
        s->report[35]=s->report[34]?16:test_hw(s);
        s->status=s->report[35]?TEST_FAIL:TEST_OK;
#endif
        if(!checkpoint(s,'R'))s->status=TEST_LOG;
        goto done;
    }
    s->status=s->writer_seen?ST_WAIT:C30_NO_RECEIPT;
stop:
    if(s->u_idx)checkpoint(s,'X');
    /* Never retry a partially written name or silently rearm. Keep all
     * acquired buffers isolated, and leave the concrete failure visible. */
    if(read_phase(s)==RECORDING) {
        __atomic_store_n(s->active_ptr,0,__ATOMIC_RELEASE);
        phase(s,FROZEN);
    }
done:
    unlock(&s->u_lock);
}

/* The assembly entry supplies the WL state explicitly, not the RTOS start code. */
__attribute__((used,noinline)) void c30_entry(struct state *s) {
    if(s) {
        __atomic_store_n(&s->entered,1,__ATOMIC_RELEASE);
        TASK_DISPATCH(s->task);
    }
}
static int c30_start(struct state *s,const uint32_t *entries) {
    if(s->task_state)return s->task_state==1;
    s->task_state=2; /* partial creation cannot be retried */
    uint32_t *t=s->task,*c=s->config;
    memset(c,0,28);
    c[0]=1;c[1]=32;c[2]=16384;c[4]=0x432d4c57;c[5]=0x3033;
    EV_CREATE(t+8,c+4);
    if((int32_t)t[8]<=0)return 0;
    t[11]=entries[1];t[12]=1;
    if(TASK_CREATE(t,entries[0],c)||(int32_t)t[0]<=0||TASK_START(t))return 0;
    s->task_state=1;return 1;
}
static void c30_action(struct state *s,uint32_t row,volatile uint32_t *slot,const uint32_t *entries) {
    if(!s||!slot||row>1||!claim(&s->u_lock))return;
    if(row==0 && read_phase(s)==OFF) {
        if(!software_idle())s->status=ST_WAIT;
        else if(!c30_start(s,entries))s->status=C30_TASK_ERROR;
        else {
            s->active_ptr=slot;
            s->writer_seen=s->wake=0;
            s->contended[0]=s->contended[1]=0;
            memset(s->live,0,sizeof(s->live));
            menu_action(s,0,slot);
            if(read_phase(s)==RECORDING)__atomic_store_n(&s->ticket,1,__ATOMIC_RELEASE);
        }
    } else if(row==1 && read_phase(s)==RECORDING && software_idle()) {
        uint32_t ticket=1;
        if(__atomic_compare_exchange_n(&s->ticket,&ticket,0,0,__ATOMIC_ACQ_REL,__ATOMIC_ACQUIRE)) {
            __atomic_store_n(slot,0,__ATOMIC_RELEASE);
            phase(s,OFF);s->status=ST_OFF;
        } else if(s->twof.stage>=TWOF_FAIL_ALLOC && !s->twof.armed) {
            menu_action(s,1,slot);
            if(read_phase(s)==FROZEN)menu_action(s,2,slot);
        }
    }
    unlock(&s->u_lock);
}
