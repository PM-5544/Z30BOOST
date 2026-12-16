/* One independent entropy scan per 16 MCU rows; the DC predictors
 * restart at each RST. The tables must match the measured reference. */
#include "jpeg_header.h"
struct join { unsigned next,frame; };
static int stripe_ok(const uint8_t *p,unsigned n){
    if(n<=HEADER422+2 || n>=LIMIT || p[n-2]!=255 || p[n-1]!=217)return 0;
    for(unsigned k=0;k<HEADER422;k++)if(p[k]!=head422[k])return 0;
    for(unsigned k=HEADER422;k<n-2;k++)if(p[k]==255 && p[++k]!=0)return 0;
    return 1;
}
static int append422(struct u10_jpg *j,struct join *s,unsigned frame,unsigned band,
                     const uint8_t *p,unsigned n){
    if(!frame||frame!=s->frame||band!=s->next||band>=BANDS||!stripe_ok(p,n))return 0;
    unsigned need=n-HEADER422-2+(band?2:HEADER422+6)+(band==BANDS-1?2:0);
    if(j->pos>j->limit||need>j->limit-j->pos)return 0;
    if(!band){
        for(unsigned k=0;k<SOS;k++)u10_byte(j,k==SOF+5?3712>>8:head422[k]);
        u10_be(j,0xffdd);u10_be(j,4);u10_be(j,MCUS);
        for(unsigned k=SOS;k<HEADER422;k++)u10_byte(j,head422[k]);
    }else u10_be(j,0xffd0+((band-1)&7));
    /* Copy only entropy bytes, respecting page ends and the header budget. */
    for(unsigned k=HEADER422;k<n-2;){
        unsigned len=C30_PAGE-j->pos%C30_PAGE;
        if(len>n-2-k)len=n-2-k;
        uint8_t *dest=c30_at(j,j->pos);
        if(!dest)return 0;
        MEMCPY(dest,p+k,len);
        j->dst=dest+len;j->pos+=len;k+=len;
    }
    if(band==BANDS-1)u10_be(j,0xffd9);
    if(j->oom||j->pos>j->limit)return 0;
    s->next++;
    return 1;
}
