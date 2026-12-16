/* Only reached from a quiescent, frozen menu. Reuse the v8.1 RAW leases;
 * never call the native reprocessing worker or write to the stock DCF file. */
static uint8_t *preview_alloc(unsigned bytes){
    uint32_t p=HEAP_ALLOC(bytes+127,0);
    if(!ram(p,bytes+127))return 0;
    uint32_t *aligned=(uint32_t *)(uintptr_t)((p+127)&~63u);
    aligned[-1]=p;
    return (uint8_t *)aligned;
}
static void preview_progress(unsigned y,unsigned h){
    if(h==3712 && (y&255)==240)SLEEP(1);
}
#include "uncompressed_nef.h"
#if C30_STRIPES
#include "pack.h"
#endif
static int preview_read(struct u10_jpg *j,uint8_t *page,unsigned n){
    for(unsigned off=0;off<n;){
        uint32_t got=0,len=n-off;
        if(len>61440)len=61440;
        if(!software_idle()||staged_read(j->fd,j->scratch,len,&got)||!got||got>len)return 0;
        MEMCPY(page+off,j->scratch,got);
        off+=got;
    }
    return 1;
}
enum { U10_WAIT_A=20,U10_NO_SOURCE,U10_BAD_HEADER,U10_OOM,U10_DATA_BAD,
       U10_SAVED_A,U10_SAVED_B,U10_SAVED_C,U10_SAVED_D,U10_DONE=44,U10_PARTIAL=45 };
#define U10_CHUNK 61440u
#define U10_WORK (U10_CAP+2*U10_CHUNK+sizeof(struct u10_jpg)+63u)
static uint32_t u10_key(struct state *s) {
    uint32_t key=0;
    if(s->trace.count>CAP)return 0;
    for(unsigned k=0;k<s->trace.count;k++) {
        const struct event *e=&s->trace.events[k];
        if((e->domain_kind&65535)!=WRITER||(e->v[2]&15)!=1)continue;
        if(e->v[3]||e->v[0]!=s->twof.image_a||e->v[1]!=s->twof.meta||key)return 0;
        key=e->v[2];
    }
    return key;
}
static int u10_ready(struct state *s) {
    struct twof_ctrl *f=&s->twof;
    if(f->stage!=TWOF_PAIR_PENDING||!f->a_copy_ready||!f->b_candidate||f->end_mask!=0xfffff||
       f->allocation_ambiguous||f->reserved||f->queued!=20||f->notified!=20||
       s->trace.dropped||s->trace.flags||s->tg_seq>CAP_TG||!b_stop_ack(s))return 0;
    for(unsigned i=0;i<20;++i) {
        struct capture_frame *p=&f->frames[i];
        unsigned h=i?p->handle:f->handle_a_copy,bk=i?p->backing:f->backing_a_copy;
        if(!p->submitted||!p->notified||!p->frame_end||!p->edge||p->frame_end<=p->edge||
           !raw_layout(h)||word(h,0x34)!=bk||overlap(bk,f->backing_a))return 0;
        if(i) {
            uint64_t t=p->edge-f->frames[i-1].edge;
            if(t<PERIOD_TICKS-EDGE_TOLERANCE||t>PERIOD_TICKS+EDGE_TOLERANCE)return 0;
        }
        for(unsigned k=0;k<i;k++)if(overlap(bk,k?f->frames[k].backing:f->backing_a_copy))return 0;
    }
    return 1;
}
static int u10_equal(const uint8_t *a,const uint8_t *b,unsigned n) {
    unsigned i=0;
    if(!((uintptr_t)a&3)) {
        const uint32_t *x=(const uint32_t *)a,*y=(const uint32_t *)b;
        for(;i+4<=n;i+=4)if(x[i/4]!=y[i/4])return 0;
    }
    for(;i<n;i++)if(a[i]!=b[i])return 0;
    return 1;
}
static int u10_transfer(struct state *s,uint8_t *data,uint8_t *scratch,unsigned bytes,int check) {
    for(unsigned done=0;done<bytes;) {
        unsigned n=bytes-done;uint32_t got=0;
        if(n>U10_CHUNK)n=U10_CHUNK;
        if(!software_idle())return 0;
        if(check) {
            if(staged_read(s->fd,scratch,n,&got)||!got||got>n||!u10_equal(data+done,scratch,got))return 0;
        } else {
            CLEAN(data+done,n);
            if(WRITE(s->fd,data+done,n,&got)||!got||got>n)return 0;
        }
        done+=got;
    }
    return 1;
}
static unsigned u10_file(struct state *s,uint8_t *hdr,unsigned key,unsigned idx,unsigned i) {
    unsigned dir=(key>>19)&1023,id=(key>>5)&16383;
    if(dir<100||dir>999||!id||id>9999||idx>31||i>=20)return U10_NO_SOURCE;
    char src[]="A:\\DCIM\\100NZ_30\\DSC_0000.NEF";
    char out[]="A:\\Z30\\FTA000.NEF";
    src[8]=48+dir/100;digits((uint8_t *)src+9,dir%100);
    digits((uint8_t *)src+21,id/100);digits((uint8_t *)src+23,id%100);
    out[9]='A'+i;digits((uint8_t *)out+11,idx);
    if(!close_fd(s)||!software_idle())return ST_IO;
    s->fd=OPEN(src,0,0);
    if(s->fd<0)return U10_NO_SOURCE;
    uint8_t *pack=hdr+U10_CAP,*buf=pack+U10_CHUNK;
    struct u10_jpg *jpg=(void *)(buf+U10_CHUNK);
    for(unsigned n=0;n<U10_PREFIX;) {
        unsigned need=U10_PREFIX-n;uint32_t got=0;
        if(need>U10_CHUNK)need=U10_CHUNK;
        if(!software_idle()||staged_read(s->fd,buf,need,&got)||!got||got>need)return ST_IO;
        MEMCPY(hdr+n,buf,got);n+=got;
    }
#if C30_STRIPES
    jpg->owner=s;jpg->fd=s->fd;jpg->scratch=buf;
#else
    jpg->fd=s->fd;jpg->scratch=buf;
#endif
    if(i && !close_fd(s))return ST_IO;
    struct twof_ctrl *f=&s->twof;
    uint8_t *pixels=(uint8_t *)(uintptr_t)(i?f->frames[i].backing:f->backing_a_copy);
    INVALIDATE(pixels,RAW_ALLOC_BYTES);
    uint32_t *t=s->report+40+i*14;
    jpg->perf=t;t[4]=cntpct();
    unsigned prefix=u10_header(hdr,jpg,pixels,key,i,(unsigned)(f->frames[i].edge-f->frames[0].edge));
    if(!close_fd(s))return ST_IO;
    t[5]=cntpct();t[6]=prefix;t[7]=jpg->count;
#if C30_STRIPES
    if(i==1){s->report[12]=t[0];s->report[13]=t[1];s->report[23]=t[2];}
#else
    if(i==1){s->report[12]=t[0];s->report[13]=t[1];s->report[22]=t[2];}
#endif
    if(jpg->oom)return U10_OOM;
    if(!prefix)return U10_BAD_HEADER;
    if(!software_idle())return ST_WAIT;
    s->fd=OPEN(out,0,0);
    if(s->fd>=0||(uint32_t)s->fd!=FILE_MISSING)return U10_PARTIAL;
    for(int check=0;check<=1;check++) {
        if(!software_idle())return ST_IO;
        s->fd=OPEN(out,check?0:0x101,0);
        if(s->fd<0)return ST_IO;
        for(unsigned pos=0;pos<prefix;pos+=C30_PAGE){
            unsigned nn=prefix-pos;if(nn>C30_PAGE)nn=C30_PAGE;
            uint8_t *seg=c30_at(jpg,pos);
            if(!seg||!u10_transfer(s,seg,buf,nn,check))return ST_IO;
        }
        for(unsigned off=0;off<RAW_EXTENT;) {
            unsigned n=RAW_EXTENT-off;
            if(n>U10_CHUNK)n=U10_CHUNK;
            unsigned before=cntpct();
#if C30_STRIPES
            pack_words(pack,pixels+off,n);
#else
            u10_pack(pack,pixels+off,n);
#endif
            t[10+check]+=(uint32_t)cntpct()-before;
            if(!u10_transfer(s,pack,buf,n,check))return ST_IO;
            off+=n;
        }
        t[8+check]=cntpct();
        uint32_t extra=1;
        if(check&&(staged_read(s->fd,buf,1,&extra)||extra))return ST_IO;
        if(!close_fd(s))return ST_IO;
    }
    return U10_SAVED_A+i;
}
static void u10_export(struct state *s,unsigned idx) {
    if(!u10_ready(s)){s->status=U10_DATA_BAD;return;}
    unsigned key=u10_key(s);
    if(!key){s->status=U10_NO_SOURCE;return;}
    unsigned mem=HEAP_ALLOC(U10_WORK,0);
    if(!ram(mem,U10_WORK)){s->status=U10_OOM;return;}
    struct u10_jpg *j=(void *)(uintptr_t)(((mem+63)&~63u)+U10_CAP+2*U10_CHUNK);
    j->count=j->oom=0;
    unsigned rc=u10_file(s,(uint8_t *)(uintptr_t)((mem+63)&~63u),key,idx,s->u_next);
    if(!close_fd(s))rc=ST_IO;
    while(j->count)HEAP_FREE(((uint32_t *)(void *)j->pages[--j->count])[-1]);
    HEAP_FREE(mem);
    s->status=rc;
    if(rc!=U10_SAVED_A+s->u_next)return;
    if(++s->u_next==20){s->twof.raw_exported=1;phase(s,SAVED);}
}
