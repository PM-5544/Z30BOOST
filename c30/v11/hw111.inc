enum { TEST_BUSY=71,TEST_OK,TEST_FAIL,TEST_LOG,TEST_TRACE,TEST_SPACE };
#define POOL_GET ((uint32_t (*)(uint32_t,uint32_t,uint32_t))0x100cc513u)
#define POOL_ON ((int (*)(unsigned))0x10141c95u)
#define JPEG_BUILD ((void (*)(uint32_t*,uint32_t*,uint32_t*))0x100978a5u)
#define JPEG_SYNC ((unsigned (*)(uint32_t*,unsigned))0x10219469u)
enum { PW=5568,PH=128,PL=PW*PH,GU=4096,JC=1048576,NEED=2*PL+3*GU+JC };
/* CPU staging prevents the file service from accessing a live DMA region. */
static int vfile(struct state *s,char tag,const uint8_t *src,unsigned size){
    char path[]="A:\\Z30\\V0P000.BIN";
    path[8]=tag;
    if(tag=='J'){path[14]='J';path[15]='P';path[16]='G';}
    if(!s->u_idx||s->u_idx>32||!size||!close_fd(s)||!software_idle())return 0;
    digits((uint8_t*)path+11,s->u_idx-1);
    s->fd=OPEN(path,0,0);
    if(s->fd>=0){close_fd(s);return 0;}
    if((uint32_t)s->fd!=FILE_MISSING)return 0;
    uint8_t *buf=(uint8_t*)(((uintptr_t)s->dma+63)&~63u);
    for(unsigned check=0;check<2;check++){
        s->fd=OPEN(path,check?0:0x101,0);
        if(s->fd<0)return 0;
        for(unsigned i=0;i<size;){
            uint32_t n=size-i,got=0;
            if(n>CHUNK)n=CHUNK;
            if(!software_idle())goto bad;
            if(!check){
                MEMCPY(buf,src+i,n);CLEAN(buf,n);
                if(WRITE(s->fd,buf,n,&got))goto bad;
            }else{
                if(staged_read(s->fd,buf,n,&got)||got>n||!u10_equal(src+i,buf,got))goto bad;
            }
            if(!got||got>n)goto bad;
            i+=got;
        }
        if(!close_fd(s))return 0;
    }
    return 1;
bad:close_fd(s);return 0;
}
static int checkpoint(struct state *s,char tag){
    uint32_t *r=s->report;
    r[0]=BUILD;r[1]=s->u_idx;r[2]=s->u_next;r[3]=s->status;
    r[4]=s->trace.crc;r[5]=u10_key(s);r[6]=s->twof.end_mask;
    r[383]=~crc(~0u,(const uint8_t*)r,383*4);
    return vfile(s,tag,(const uint8_t*)r,sizeof(s->report));
}
static void maintain(uint8_t *p,unsigned n,int readback){
    while(n){
        unsigned z=n>65536?65536:n;
        if(readback)INVALIDATE(p,z);else CLEAN(p,z);
        n-=z;p+=z;
    }
    __asm__ volatile("dsb sy":::"memory");
}
#include "stripe-worker.inc"
