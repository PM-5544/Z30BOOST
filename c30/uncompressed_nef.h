/* Nikon Z 30 C1.20, one matching stock A header per burst. No off-camera
 * template, no B-E native encoder or queue. Deliberately reject other layouts.
 * Classic TIFF/II controls byte order of integers, NOT the order of the
 * two 12-bit samples inside each uncompressed TIFF triplet. */
#define U10_PREFIX (384u*1024)
#if C30_AUTO
#define U10_CAP U10_PREFIX
#include "c30_preview.h"
#else
#include "uncompressed_preview.h"
#define U10_CAP (768u*1024)
#endif
static unsigned n16(const uint8_t *p) {return p[0]|p[1]<<8;}
static uint32_t n32(const uint8_t *p) {return n16(p)|(n16(p+2)<<16);}
static void w32(uint8_t *p,uint32_t n) {p[0]=n;p[1]=n>>8;p[2]=n>>16;p[3]=n>>24;}
static int match(const uint8_t *s,const char *v,unsigned len) {
    for(unsigned k=0;k<len;k++)if(s[k]!=(uint8_t)v[k])return 0;
    return 1;
}
static int region(unsigned p,unsigned len) {return p>=8 && p<U10_PREFIX && len<=U10_PREFIX-p;}
/* Return a location in the read-only prefix or zero. Check type/count,
 * range and uniqueness before computing a relative MakerNote address. */
static unsigned field(const uint8_t *b,unsigned dir,unsigned base,unsigned id,unsigned type,unsigned count) {
    if(!region(dir,2))return 0;
    unsigned n=n16(b+dir),loc=0;
    if(!n||n>128||!region(dir,6+12*n))return 0;
    unsigned len=count*(type==5?8:type==4?4:type==3?2:1);
    for(unsigned i=0;i<n;i++) {
        const uint8_t *p=b+dir+2+i*12;
        if(n16(p)!=id)continue;
        if(loc||n16(p+2)!=type||n32(p+4)!=count)return 0;
        if(len<=4)loc=dir+10+i*12;
        else {
            unsigned off=n32(p+8);
            if(off>=U10_PREFIX||base>=U10_PREFIX)return 0;
            loc=base+off;
        }
        if(!region(loc,len))return 0;
    }
    return loc;
}
static void drop_tag(uint8_t *b,unsigned dir,unsigned id) {
    unsigned n=n16(b+dir);
    for(unsigned i=0;i<n;i++) {
        uint8_t *p=b+dir+2+i*12;
        if(n16(p)!=id)continue;
        unsigned len=(n-i-1)*12+4;
        for(unsigned j=0;j<len;j++)p[j]=p[j+12];
        memset(p+len,0,12);b[dir]=n-1;return;
    }
}
static unsigned two(const uint8_t *p) {
    return p[0]>='0'&&p[0]<='9'&&p[1]>='0'&&p[1]<='9' ? (p[0]-48)*10+p[1]-48 : 999;
}
static void digits(uint8_t *p,unsigned n) {p[0]=48+n/10;p[1]=48+n%10;}
static int next_second(uint8_t *p) {
    unsigned yr=two(p)*100+two(p+2),m=two(p+5),d=two(p+8),h=two(p+11),a=two(p+14),s=two(p+17);
    static const uint8_t days[]={31,28,31,30,31,30,31,31,30,31,30,31};
    if(yr<2000||yr>=2100||m<1||m>12||!d||d>31||h>23||a>59||s>59)return 0;
    if(++s==60) {
        s=0;if(++a==60) {
            a=0;if(++h==24) {
                h=0;if(++d>days[m-1]+(unsigned)(m==2&&!(yr%4))) {
                    d=1;if(++m==13){m=1;yr++;}
                }
            }
        }
    }
    digits(p,yr/100);digits(p+2,yr%100);digits(p+5,m);digits(p+8,d);
    digits(p+11,h);digits(p+14,a);digits(p+17,s);return 1;
}
static int dates(uint8_t *b,unsigned ex,unsigned dt,unsigned i) {
    unsigned times[4]={field(b,8,0,306,2,20),field(b,8,0,0x9003,2,20),
        field(b,ex,0,0x9003,2,20),field(b,ex,0,0x9004,2,20)};
    unsigned sub=field(b,ex,0,0x9291,2,3),xp=field(b,8,0,700,1,32768);
    if(!sub||two(b+sub)>99||!xp)return 0;
    unsigned cs=two(b+sub)+(dt+240000u)/480000u;
    for(unsigned j=0;j<4;j++) {
        unsigned off=times[j];
        if(!off||off>=34152||b[off+19])return 0;
        if(cs>=100&&!next_second(b+off))return 0;
    }
    for(unsigned j=0;j<3;j++) {
        unsigned off=field(b,ex,0,0x9290+j,2,3);
        if(!off)return 0;
        digits(b+off,cs%100);
    }
    for(unsigned j=xp;j+38<=xp+32768;j++)if(b[j]=='<'&&match(b+j,"<xmp:CreateDate>",16)) {
        uint8_t *p=b+j+16;
        if(p[19]!='.')return 0;
        for(unsigned k=0;k<19;k++)p[k]=(k==4||k==7)?'-':k==10?'T':b[times[2]+k];
        digits(p+20,cs%100);break;
    }
    /* The original shutter counter keys Nikon encrypted settings. Never
     * fabricate extra shutter counts or AF measurements. Frame ticks in C3T. */
    unsigned note=field(b,ex,0,0x9286,7,44);
    if(note&&match(b+note,"ASCII",5)&&!b[note+8]) {
#if C30_EXPOSURE
        const char msg[]="C30 v102 A; burst WB/EXIF; see C3T";
#elif C30_AUTO
        const char msg[]="C30 v101 A; burst WB/EXIF; see C3T";
#else
        const char msg[]="C3O5 v10 A; burst WB/EXIF; see C3T";
#endif
        for(unsigned k=0;k<sizeof(msg);k++)b[note+8+k]=msg[k];
        b[note+8+9]='A'+i;
    }
    return 1;
}
static unsigned u10_header(uint8_t *b,struct u10_jpg *j,const uint8_t *raw,
                           unsigned key,unsigned i,unsigned ticks) {
    if(n32(b)!=0x002a4949||n32(b+4)!=8||ticks>7000000)return 0;
    unsigned model=field(b,8,0,272,2,11),sw=field(b,8,0,305,2,13);
    if(!model||!match(b+model,"NIKON Z 30",11)||!sw||!match(b+sw,"Ver.01.20",9))return 0;
#define VAL(d,t,k) n32(b+field(b,(d),0,(t),(k),1))
    unsigned ex=VAL(8,34665,4),thumb=VAL(8,273,4),sub=field(b,8,0,330,4,3);
    if(!sub||ex!=33388||thumb<96000||!region(thumb,57600)||VAL(8,279,4)!=57600||
       VAL(8,256,4)!=160||VAL(8,257,4)!=120)return 0;
    unsigned a=n32(b+sub),r=n32(b+sub+4),o=n32(b+sub+8);
    if(a!=thumb+57600||r!=a+120||o!=r+700||!region(o,120)||
       VAL(r,256,4)!=5600||VAL(r,257,4)!=3728||VAL(r,258,3)!=12||
       VAL(r,259,3)!=34713||VAL(r,262,3)!=32803||VAL(r,278,4)!=3728||
       VAL(r,279,4)>RAW_EXTENT||
       !field(b,r,0,273,4,1)||!field(b,r,0,279,4,1))return 0;
    unsigned cfa=field(b,r,0,0x828e,1,4);
    if(!cfa||n32(b+cfa)!=0x02010100||VAL(a,259,3)!=6||VAL(o,259,3)!=6)return 0;
    /* Known C1.20 prefix: variable MakerNote length, fixed start. */
    if(n16(b+33582)!=37500||n16(b+33584)!=7||n32(b+33590)!=34152||
       n32(b+33586)>thumb-34152||!match(b+34152,"Nikon",5)||n32(b+34162)!=0x002a4949||
       n32(b+34166)!=8)return 0;
    unsigned m=34162,md=m+8;
#define MF(t,k,n) field(b,md,m,(t),(k),(n))
    unsigned wb=MF(12,5,4),bl=MF(61,3,4),fi=MF(184,7,172),nc=MF(147,3,1),ip=MF(17,4,1);
    if(!wb||!bl||!fi||!nc||!ip||n32(b+ip)>=U10_PREFIX||
       !match(b+fi,"0100",4)||n16(b+fi+6)!=((key>>19)&1023)||n16(b+fi+8)!=((key>>5)&16383))return 0;
    unsigned pr=m+n32(b+ip),ps=field(b,pr,m,513,4,1),pl=field(b,pr,m,514,4,1);
    if(!ps||!pl||n32(b+ps)>U10_PREFIX)return 0;
    unsigned start=m+n32(b+ps),cap=n32(b+pl);
    if(start<94000||start>96000||start<pr+100||cap<2048||!region(start,cap)||
       start+cap>thumb||thumb-start-cap>32||start+cap>34152+n32(b+33586)||
       !match(b+start,"\xff\xd8",2)||!dates(b,ex,ticks,i))return 0;
    struct u10_color c;
    if(n32(b+wb+4)!=512||n32(b+wb+12)!=512)return 0;
    c.r=n32(b+wb);c.b=n32(b+wb+8);c.black=n16(b+bl)>>2;
    if(c.r<128||c.r>4096||c.b<128||c.b>4096||c.black>1023)return 0;
    for(unsigned k=0;k<2;k++) {
        unsigned d=k?o:a;
        if(!field(b,d,0,513,4,1)||!field(b,d,0,514,4,1))return 0;
    }
    b[nc]=9;b[nc+1]=0; /* Nikon packed 12-bit; standard TIFF Compression=1 */
    drop_tag(b,md,0x96); /* no differential-decoder table */
    if(i){drop_tag(b,md,0xb7);drop_tag(b,md,0xb8);}
    w32(b+field(b,r,0,259,3,1),1);
    w32(b+field(b,r,0,279,4,1),RAW_EXTENT);
#if C30_AUTO
    j->head=b;
    /* A belongs to this exact successful DCF receipt. All three JPEGs
     * and the RGB thumbnail remain byte-exact, including lens correction. */
    if(!i){
        unsigned off=VAL(r,273,4),lo=VAL(o,513,4),ln=VAL(o,514,4),hi=VAL(a,513,4),hn=VAL(a,514,4);
        if(off<U10_PREFIX||off>C30_LIMIT||off%512||lo<o+120||lo>=hi||hi>=off||
           ln<4||hn<4||ln>hi-lo||hn>off-hi||off-hi-hn>=512)return 0;
        for(unsigned pos=U10_PREFIX;pos<off;pos+=C30_PAGE){
            unsigned nn=off-pos;if(nn>C30_PAGE)nn=C30_PAGE;
            uint8_t *page=c30_at(j,pos);
            if(!page||!preview_read(j,page,nn))return 0;
        }
        for(unsigned k=0;k<2;k++){
            unsigned a0=k?hi:lo,end=a0+(k?hn:ln);
            if(*c30_at(j,a0)!=255||*c30_at(j,a0+1)!=216||
               *c30_at(j,end-2)!=255||*c30_at(j,end-1)!=217)return 0;
        }
        return off;
    }
    c30_lut(j);
    memset(b+thumb,0,57600);
    for(unsigned y=0;y<106;y++)for(unsigned x=0;x<160;x++) {
        int rgb[3];c30_small(raw,x,y,160,106,&c,j,rgb);
        for(unsigned k=0;k<3;k++)b[thumb+((y+7)*160+x)*3+k]=rgb[k];
    }
    memset(b+start,0,cap);
    unsigned small=c30_jpeg(j,start,start+cap,raw,&c,640,424,20);
    if(!small)small=c30_jpeg(j,start,start+cap,raw,&c,640,424,42);
    if(!small)return 0;
    w32(b+pl,small);
    unsigned off=o+120;
    for(unsigned k=0;k<2;k++) {
        unsigned d=k?a:o;
        while(off%512)*c30_at(j,off++)=0;
        unsigned n=c30_jpeg(j,off,C30_LIMIT,raw,&c,k?5568:1620,k?3712:1080,k?16:18);
        if(!n)return 0;
        w32(b+field(b,d,0,513,4,1),off);
        w32(b+field(b,d,0,514,4,1),n);
        off+=n;
    }
    while(off%512)*c30_at(j,off++)=0;
    w32(b+field(b,r,0,273,4,1),off);
    return off;
#else
    memset(b+thumb,0,57600);
    for(unsigned y=0;y<106;y++)for(unsigned x=0;x<160;x++) {
        int rgb[3];u10_pixel(raw,x,y,160,106,&c,rgb);
        for(unsigned k=0;k<3;k++)b[thumb+((y+7)*160+x)*3+k]=rgb[k];
    }
    memset(b+start,0,cap);
    unsigned small=u10_jpeg(j,b+start,cap,raw,&c,240,160,18);
    if(!small)return 0;
    w32(b+pl,small);
    unsigned off=o+120;
    for(unsigned k=0;k<2;k++) {
        unsigned d=k?a:o;
        unsigned n=u10_jpeg(j,b+off,U10_CAP-off,raw,&c,k?768:384,k?512:256,k?10:14);
        if(!n)return 0;
        w32(b+field(b,d,0,513,4,1),off);
        w32(b+field(b,d,0,514,4,1),n);
        off+=n;
    }
    unsigned prefix=(off+511)&~511u;
    if(prefix>U10_CAP)return 0;
    memset(b+off,0,prefix-off);w32(b+field(b,r,0,273,4,1),prefix);
    return prefix;
#endif
#undef MF
#undef VAL
}
static void u10_pack(uint8_t *dst,const uint8_t *src,unsigned n) {
    for(unsigned k=0;k<n;k+=3) {
        unsigned a=src[k],b=src[k+1],c=src[k+2];
        dst[k]=(a>>4)|(b<<4);dst[k+1]=(a<<4)|(c>>4);dst[k+2]=(b>>4)|(c<<4);
    }
}
