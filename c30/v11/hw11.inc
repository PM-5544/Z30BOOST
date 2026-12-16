/* One synchronous JPEG_CODEC trial. No JPEG_ENC concurrency, no MMIO.
 * All request objects and the one pool-16 lease survive until power-off.
 * No reuse even on timeout. Only called after A..T have been read back. */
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
static unsigned test_hw(struct state *s){
    uint32_t *r=s->report,*j=s->private_job,*a=j+56,*d=a+12,*o=d+7;
    struct capture_frame *b=&s->twof.frames[1];
    if(!software_idle()||s->u_next!=20||!s->twof.raw_exported||!u10_ready(s)||
       s->report[11]!=20||!s->report[12]||!s->report[13])return 1;
    if(!POOL_ON(16))return 2;
    r[14]=REMAIN(16,0);
    if(r[14]<13||r[14]>80)return 3;
    uint32_t h=POOL_GET(1,16,NEED),rec=word(h,4),addr=word(rec,0),span=word(rec,4);
    r[15]=h;r[16]=rec;r[17]=addr;r[18]=span;
    if(!h||!rec||word(h,0)!=1||word(rec,8)!=h||span!=0x34c800||
       addr<0xd4e00000u||addr>0xe55e8000u-span||(addr&511u))return 4;
    uint8_t *base=(uint8_t*)addr,*yc=base+GU,*dst=yc+2*PL+GU;
    uint8_t *raw=(uint8_t*)b->backing;
    r[19]=(uint32_t)yc;r[20]=(uint32_t)dst;r[21]=b->backing;
    struct u10_jpg *ctx=(void*)preview_alloc(sizeof(struct u10_jpg));
    if(!ctx)return 5;
    struct u10_color c={r[12],r[13],r[22]};
    r[23]=cntpct();
    maintain(base,NEED,1);
    memset(base,0xa5,NEED);
    c30_lut(ctx);
    int filled=fill422(ctx,raw,&c,yc,14);
    HEAP_FREE(((uint32_t*)ctx)[-1]);
    if(!filled)return 6;
    r[24]=cntpct();
    r[25]=~crc(~0u,yc,2*PL);
    if(!vfile(s,'Y',yc,2*PL))return 7;
    memset(j,0,sizeof(s->private_job));
    d[0]=1+(PW<<16);d[1]=PW+(PW<<16);d[2]=PH+(PW<<16);d[3]=PH;
    d[5]=(uint32_t)yc;d[6]=d[5]+PL;o[2]=(uint32_t)dst;
    a[0]=(uint32_t)d;a[1]=(uint32_t)o;a[2]=JC;
    a[4]=5;a[7]=2<<16;
    for(unsigned i=0;i<6;i++)j[40+i]=a[4+i];
    JPEG_BUILD(a,j+40,j);
    if(j[5]!=d[5]||j[6]!=d[6]||j[7]!=o[2]||j[8]!=JC||j[3]!=PW||
       j[4]!=PW||j[0]!=d[0]||j[1]!=PH||j[13]!=(uint32_t)(j+40))return 8;
    /* Private feedback only. Retain byte capacity and reject retries. */
    j[11]=UINT32_MAX;j[12]=0;
    for(unsigned k=0;k<14;k++)r[330+k]=j[k];
    if(!checkpoint(s,'B'))return 9;
    if(!software_idle()||word(h,4)!=rec||word(rec,8)!=h||word(rec,0)!=addr||
       word(rec,4)!=span||word(b->handle,0x34)!=b->backing)return 10;
    r[26]=cntpct();maintain(base,NEED,0);r[27]=cntpct();
    if(!software_idle())return 10;
    unsigned rc=JPEG_SYNC(j,50);
    r[28]=cntpct();r[29]=rc;
    if(rc)return 11; /* do not touch possibly in-flight buffers */
    for(unsigned k=0;k<24;k++)r[344+k]=j[16+k];
    unsigned n=j[18];
    if(j[16]||j[17]!=32768||n<600||n>=JC||j[19]!=1||j[20]!=j[17]||j[21]!=n)return 12;
    maintain(base,NEED,1);r[30]=cntpct();
    for(unsigned i=0;i<GU;i++){
        if(base[i]!=165)r[31]|=1;
        if(yc[2*PL+i]!=165)r[31]|=2;
        if(dst[JC+i]!=165)r[31]|=4;
    }
    r[32]=~crc(~0u,yc,2*PL);r[33]=~crc(~0u,dst,n);
    for(unsigned i=0;i<8;i++){r[368+i]=n32(dst+i*4);}
    r[376]=n32(dst+n-4);
    if(r[31]||r[32]!=r[25])return 13;
    if(dst[0]!=255||dst[1]!=216||dst[n-2]!=255||dst[n-1]!=217)return 14;
    return vfile(s,'J',dst,n)?0:15;
}
