/* Linux host only. Read a trusted stock prefix and one v11.0 B-T file.
 * Return timings only if every output byte preceding the RAW strip matches. */
#include <time.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define RAW_EXTENT 31315200u
#define C30_STRIPES 0
#define MEMCPY memcpy
static int software_idle(void){return 1;}
static void preview_progress(unsigned y,unsigned h){(void)y;(void)h;}
static uint8_t *preview_alloc(unsigned n){return malloc(n);}
static uint32_t cntpct(void){return 0;}
static uint64_t now_ns(void){
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (uint64_t)t.tv_sec*1000000000+t.tv_nsec;
}
#define PREVIEW_MARK(n) marks[n]=now_ns()
static uint64_t marks[5];
#include "../c30/v11/uncompressed_nef.h"
static int preview_read(struct u10_jpg *j,uint8_t *p,unsigned n){return 0;}

int measure(const uint8_t *stock,const uint8_t *file,unsigned size,
            unsigned key,unsigned i,unsigned ticks,uint64_t *ns){
    if(!i || i>=20 || size<RAW_EXTENT+U10_PREFIX || size>RAW_EXTENT+C30_LIMIT)return -1;
    uint8_t *raw=malloc(RAW_EXTENT), *head=malloc(U10_PREFIX);
    int result=-1;
    uint32_t perf[14]={0};
    struct u10_jpg j={.perf=perf};
    if(!raw || !head)goto done;
    memcpy(head,stock,U10_PREFIX);
    const uint8_t *strip=file+size-RAW_EXTENT;
    for(unsigned k=0;k<RAW_EXTENT;k+=3){
        unsigned a=strip[k],b=strip[k+1],c=strip[k+2];
        raw[k]=(a<<4)|(b>>4);
        raw[k+1]=a>>4|(c<<4);
        raw[k+2]=(b<<4)|(c>>4);
    }
    unsigned n=u10_header(head,&j,raw,key,i,ticks);
    if(j.oom || n!=size-RAW_EXTENT || memcmp(file,head,U10_PREFIX))goto done;
    for(unsigned pos=U10_PREFIX;pos<n;pos+=C30_PAGE){
        if(memcmp(file+pos,j.pages[(pos-U10_PREFIX)/C30_PAGE],
                  n-pos<C30_PAGE?n-pos:C30_PAGE))goto done;
    }
    for(int k=0;k<4;k++)ns[k]=marks[k+1]-marks[k];
    result=n32(head+field(head,8,0,273,4,1));
done:
    while(j.count)free(j.pages[--j.count]);
    free(head);free(raw);
    return result;
}
