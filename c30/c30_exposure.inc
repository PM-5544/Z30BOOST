/* C1.20 type 5, single stills. The native 10114dc8 caller relies on
 * 1013efc8 to calculate A0, B8 and BC as a unit. Keep its shutter duration
 * (A0-2*B8), residual correction BC and all gain inputs. Only move blanking.
 * On a rejected request keep the original still untouched. */
_Static_assert(offsetof(struct state,exp_b8)==(CAPTURE_FRAMES==20 ? 107996 : 88484),"exposure ABI");
static void adjust_still(struct state *s,uint32_t result) {
    if(!s->twof.armed||s->twof.stage!=TWOF_ALLOCATED||s->twof.b_submitted)return;
    const uint32_t q=PHOTO_REQUEST;
    uint32_t a=word(q,0xa0),b=half(q,0xb8),fine=word(q,0xbc),cycles=half(q,0xa8);
    uint32_t delta=a-2*b;
    uint32_t reason=0,new_b=b;
    if(result || octet(q)!=5 || octet(q+0x3c) || octet(q+0x98) || word(q,0x74))reason=1;
    else if(cycles!=LINE_CYCLES || word(q,0xac)!=5640 || b!=1980 || (a&1) ||
            fine<4096 || fine>8192 || !word(q,0x10))reason=2;
    else if(delta<4 || delta>PERIOD_LINES-4)reason=3;
    else if(s->exp_b8)reason=4;
    if(!reason) {
        new_b=(PERIOD_LINES-delta)/2;
        *(volatile uint16_t *)(uintptr_t)(q+0xb8)=(uint16_t)new_b;
        *(volatile uint32_t *)(uintptr_t)(q+0xa0)=PERIOD_LINES;
        s->exp_bc=fine;
        __atomic_store_n(&s->exp_b8,new_b,__ATOMIC_RELEASE);
    } else if(s->exp_b8) {
        /* Do not authorize a second generation with the previous witness. */
        __atomic_store_n(&s->exp_b8,0,__ATOMIC_RELEASE);
        s->exp_packet=0;
        s->twof.reserved=6;
    }
    uint32_t v[12]={reason,a,b,fine,word(q,0xa0),new_b,cycles,word(q,0xac),
                    word(q,0x10),word(q,0x14),word(q,0x74),0};
    push_custom_event(s,228,cntpct(),v);
}
/* Observe the already formatted command, never issue sensor traffic.
 * This is a pre-send witness. It is not proof of silicon latching. */
static void witness_shutter(struct state *s,const uint32_t *r) {
    uint32_t p=r[0],lens=r[1],expected=__atomic_load_n(&s->exp_b8,__ATOMIC_ACQUIRE);
    if(!expected||!s->twof.armed||s->twof.stage!=TWOF_ALLOCATED||
       r[13]!=0x1013a361u||!ram(p,10)||!ram(lens,6)||
       half(lens,0)!=5||half(lens,2)!=5||half(lens,4)||
       octet(p)!=0x81||octet(p+1)||octet(p+2)!=3||
       octet(p+5)!=0x81||octet(p+6)||octet(p+7)!=7)return;
    uint32_t sent=half(p,8);
    uint32_t ok=sent==expected && !s->exp_packet;
    __atomic_store_n(&s->exp_packet,ok?sent:0xffffffffu,__ATOMIC_RELEASE);
    uint32_t v[12]={expected,sent,half(p,3),word(PHOTO_REQUEST,0xa0),
                    half(PHOTO_REQUEST,0xb8),word(PHOTO_REQUEST,0xbc),ok,0,0,0,0,r[13]};
    push_custom_event(s,229,cntpct(),v);
}
static int exposure_bound(struct state *s) {
    uint32_t b=__atomic_load_n(&s->exp_b8,__ATOMIC_ACQUIRE);
    return b>=2 && b<=PERIOD_LINES/2-2 && __atomic_load_n(&s->exp_packet,__ATOMIC_ACQUIRE)==b &&
           word(PHOTO_REQUEST,0xa0)==PERIOD_LINES && half(PHOTO_REQUEST,0xb8)==b &&
           word(PHOTO_REQUEST,0xbc)==s->exp_bc && !octet(PHOTO_REQUEST+0x3c);
}
