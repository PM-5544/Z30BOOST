/* A has already been verified. Hardware-only memory is one retained
 * pool-16 lease. CPU shadow and NEF pages never enter the device job.
 * At the first uncertain return do not touch or re-use the lease again. */
#include "join422.h"
static int lease_ok(const uint32_t *r){
    uint32_t h=r[15],rec=r[16],addr=r[17],span=r[18];
    return h && rec && word(h,0)==1 && word(h,4)==rec && word(rec,8)==h &&
           span==0x34c800 && word(rec,4)==span && word(rec,0)==addr &&
           addr>=0xd4e00000u && addr<=0xe55e8000u-span && !(addr&511u);
}
static unsigned reserve_codec(struct state *s){
    uint32_t *r=s->report;
    if(!POOL_ON(16))return 2;
    r[14]=REMAIN(16,0);
    if(r[14]<13||r[14]>80)return 3;
    r[15]=POOL_GET(1,16,NEED);r[16]=word(r[15],4);
    r[17]=word(r[16],0);r[18]=word(r[16],4);
    if(!r[15])return 3;
    if(!lease_ok(r))return 4;
    r[19]=r[17]+GU;r[20]=r[19]+2*PL+GU;
    maintain((uint8_t*)r[17],NEED,1);
    return 0;
}
static __attribute__((noinline,noclone)) void poison(uint8_t *p,uint32_t seed){
    /* An old valid JPEG cannot survive a completion without a new DMA. */
    uint32_t *b=(uint32_t*)p;
    for(unsigned k=0;k<GU/4;k++)b[k]=seed;
    b=(uint32_t*)(p+GU+2*PL);
    for(unsigned k=0;k<(GU+JC+GU)/4;k++)b[k]=seed;
}
static unsigned guard_failed(const uint8_t *base,uint32_t seed){
    const uint32_t *p=(const uint32_t*)base;
    unsigned flags=0;
    for(unsigned k=0;k<GU/4;k++){
        if(p[k]!=seed)flags|=1;
        if(p[k+(GU+2*PL)/4]!=seed)flags|=2;
        if(p[k+(GU+2*PL+GU+JC)/4]!=seed)flags|=4;
    }
    return flags;
}
static unsigned encode_band(struct state *s,unsigned frame,unsigned band,
                            struct u10_jpg *ctx,const uint8_t *raw,
                            const struct u10_color *c,uint8_t *shadow,struct join *stream){
    uint32_t *r=s->report,*j=s->private_job,*a=j+56,*d=a+12,*o=d+7;
    struct capture_frame *f=&s->twof.frames[frame];
    unsigned seq=(frame-1)*BANDS+band;
    if(!software_idle()||!lease_ok(r)||!POOL_ON(16)||s->u_next!=frame||
       word(f->handle,0x34)!=(uint32_t)raw||r[36]!=seq||r[37]!=seq)return 10;
    uint8_t *base=(uint8_t*)r[17],*yc=base+GU,*dst=yc+2*PL+GU;
    uint32_t seed=0xa5005a00u^(seq+1);
    r[21]=frame;r[22]=band;
    unsigned start=cntpct();
    if(!fill422(ctx,raw,c,shadow,band))return 6;
    r[320+frame]+=(uint32_t)cntpct()-start;
    poison(base,seed);
    MEMCPY(yc,shadow,2*PL);
    memset(j,0,sizeof(s->private_job));
    d[0]=1+(PW<<16);d[1]=PW+(PW<<16);d[2]=PH+(PW<<16);d[3]=PH;
    d[5]=(uint32_t)yc;d[6]=d[5]+PL;o[2]=(uint32_t)dst;
    a[0]=(uint32_t)d;a[1]=(uint32_t)o;a[2]=JC;a[4]=5;a[7]=2<<16;
    for(unsigned i=0;i<6;i++)j[40+i]=a[4+i];
    JPEG_BUILD(a,j+40,j);
    if(j[5]!=(uint32_t)yc||j[6]!=(uint32_t)(yc+PL)||j[7]!=(uint32_t)dst||
       j[8]!=JC||j[3]!=PW||j[4]!=PW||j[0]!=1+(PW<<16)||j[1]!=PH||
       j[13]!=(uint32_t)(j+40))return 8;
    j[11]=UINT32_MAX;j[12]=0;
    if(!seq){
        for(unsigned k=0;k<14;k++)r[360+k]=j[k];
        if(!checkpoint(s,'B'))return 9;
    }
    maintain(base,NEED,0);
    if(!software_idle()||!lease_ok(r)||word(f->handle,0x34)!=(uint32_t)raw)return 10;
    r[37]=seq+1;
    start=cntpct();
    unsigned rc=JPEG_SYNC(j,50);
    unsigned cost=(uint32_t)cntpct()-start;
    r[340+frame]+=cost;r[29]=rc;
    if(cost>r[24])r[24]=cost;
    if(rc)return 11;
    unsigned n=j[18];
    r[25]=n;
    if(j[16]||j[17]!=32768||n<600||n>=JC||j[19]!=1||j[20]!=j[17]||j[21]!=n)return 12;
    if(!lease_ok(r))return 10;
    maintain(base,NEED,1);
    r[31]=guard_failed(base,seed);
    if(r[31]||!u10_equal(shadow,yc,2*PL))return 13;
    if(!append422(ctx,stream,frame,band,dst,n))return 14;
    if(!r[26]||n<r[26])r[26]=n;
    if(n>r[27])r[27]=n;
    r[360+14]=j[17];r[36]=seq+1;
    return 0;
}
static unsigned stripes(struct u10_jpg *ctx,unsigned off,unsigned limit,const uint8_t *raw,
                        const struct u10_color *c){
    struct state *s=ctx->owner;uint32_t *r=s->report;
    unsigned frame=s->u_next;
    if(!frame||frame>=20||!software_idle()||!u10_ready(s)||read_phase(s)!=FROZEN||
        s->twof.frames[frame].backing!=(uint32_t)raw)return 0;
    if(frame==1){
        if(r[34]){r[35]=9;return 0;}
        r[35]=reserve_codec(s);
    }
    /* No submission yet and codec unavailable: stay in software to T. */
    if(r[35]==2||r[35]==3)return c30_jpeg(ctx,off,limit,raw,c,W,3712,16);
    if(r[35])return 0;
    uint8_t *shadow=preview_alloc(2*PL);
    if(!shadow){r[35]=5;return 0;}
    ctx->pos=off;ctx->limit=limit;ctx->dst=c30_at(ctx,off);
    struct join stream={0,frame};
    if(!ctx->dst)r[35]=5;
    for(unsigned band=0;band<BANDS&&!r[35];band++){
        r[35]=encode_band(s,frame,band,ctx,raw,c,shadow,&stream);
    }
    HEAP_FREE(((uint32_t*)shadow)[-1]);
    if(r[35]||stream.next!=BANDS||r[36]!=frame*BANDS)return 0;
    r[11]=frame;
    return ctx->pos-off;
}
