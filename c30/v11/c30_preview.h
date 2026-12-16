/* v10.1. JPEG 4:2:0, complete active crop. The first 384 KiB contains
 * all IFDs. Grow a bounded list of individually aligned pages, keep them
 * through exact readback, never borrow a live RAW buffer. */
#define C30_PAGE (128u*1024)
#define C30_PAGES 96u
#define C30_LIMIT (U10_PREFIX+C30_PAGES*C30_PAGE)
struct u10_jpg {
    int fd;
    uint8_t *head,*dst,*scratch;
    uint8_t *pages[C30_PAGES];
    unsigned count,pos,limit,bits,nb,oom;
    int last[3],block[6][64],tmp[64],freq[64];
    uint8_t tone[16384];
    uint32_t *perf;
#if C30_STRIPES
    struct state *owner;
#endif
};
struct u10_color { unsigned r,b,black; };
static int preview_read(struct u10_jpg *j,uint8_t *page,unsigned n);
static uint8_t *c30_at(struct u10_jpg *j,unsigned off) {
    if(off<U10_PREFIX)return j->head+off;
    unsigned n=(off-U10_PREFIX)/C30_PAGE;
    if(n>=C30_PAGES || n>j->count)return 0;
    if(n==j->count){
        uint8_t *p=preview_alloc(C30_PAGE);
        if(!p){j->oom=1;return 0;}
        j->pages[j->count++]=p;
    }
    return j->pages[n]+(off-U10_PREFIX)%C30_PAGE;
}
static void u10_byte(struct u10_jpg *j,unsigned v) {
    if(j->pos>=j->limit){j->pos=j->limit+1;return;}
    if(!(j->pos&(C30_PAGE-1))) {
        j->dst=c30_at(j,j->pos);
        if(!j->dst){j->pos=j->limit+1;return;}
    }
    *j->dst++=v;j->pos++;
}
static void u10_be(struct u10_jpg *j,unsigned v){u10_byte(j,v>>8);u10_byte(j,v);}
static void u10_bits(struct u10_jpg *j,unsigned v,unsigned n) {
    j->bits=(j->bits<<n)|(v&((1u<<n)-1));j->nb+=n;
    while(j->nb>=8){
        j->nb-=8;unsigned b=(j->bits>>j->nb)&255;
        u10_byte(j,b);if(b==255)u10_byte(j,0);
    }
}
static unsigned u10_cat(int v){
    unsigned a=v<0?-v:v;
    return a?32-__builtin_clz(a):0;
}
/* Orthonormal DCT scaled by 256 per pass. Butterfly shares even terms.
 * Max intermediate for 8-bit samples stays inside signed 32-bit. */
static inline void c30_dct(const int *p,int *f) {
    int a=p[0]+p[7],b=p[1]+p[6],c=p[2]+p[5],d=p[3]+p[4];
    int e=p[0]-p[7],g=p[1]-p[6],h=p[2]-p[5],k=p[3]-p[4];
    f[0]=91*(a+b+c+d); f[32]=91*(a-b-c+d);
    f[16]=118*(a-d)+49*(b-c); f[48]=49*(a-d)-118*(b-c);
    f[8]=126*e+106*g+71*h+25*k; f[24]=106*e-25*g-126*h-71*k;
    f[40]=71*e-126*g+25*h+106*k; f[56]=25*e-71*g+106*h-126*k;
}
static void c30_block(struct u10_jpg *j,unsigned blk,int q) {
    static const uint8_t zig[64]={
        0,1,8,16,9,2,3,10,17,24,32,25,18,11,4,5,
        12,19,26,33,40,48,41,34,27,20,13,6,7,14,21,28,
        35,42,49,56,57,50,43,36,29,22,15,23,30,37,44,51,
        58,59,52,45,38,31,39,46,53,60,61,54,47,55,62,63};
    for(unsigned i=0;i<8;i++)c30_dct(j->block[blk]+8*i,j->tmp+i);
    for(unsigned i=0;i<8;i++)c30_dct(j->tmp+8*i,j->freq+i);
    unsigned run=0,ch=blk<4?0:blk-3;
    for(unsigned i=0;i<64;i++){
        int v=j->freq[zig[i]],step=(i?q:8)*65536;
        if(i && v<step/2 && v> -step/2){run++;continue;}
        v=(v+(v<0?-step/2:step/2))/step;
        if(!i){
            int prev=j->last[ch];j->last[ch]=v;v-=prev;
            u10_bits(j,u10_cat(v),4);
        }else{
            while(run>=16){u10_bits(j,161,8);run-=16;}
            u10_bits(j,run*10+u10_cat(v),8);run=0;
        }
        u10_bits(j,(unsigned)(v<0?v-1:v),u10_cat(v));
    }
    if(run)u10_bits(j,0,8);
}
static int clamp8(int n){return n<0?0:n>255?255:n;}
static unsigned c30_dn(const uint8_t *raw,unsigned x,unsigned y){
    const uint8_t *p=raw+y*8400+(x>>1)*3;
    return x&1?(p[1]>>4)+(p[2]<<4):p[0]+((p[1]&15)<<8);
}
static void c30_lut(struct u10_jpg *j) {
    /* sqrt toe with a smooth shoulder, computed once per image. */
    for(unsigned i=0;i<16384;i++){
        unsigned a=i>12?i-12:0;
        unsigned v=a<1100?a*40:44000+21025*(a-1100)/(a-1100+650);
        unsigned y=0;
        for(unsigned t=128;t;t>>=1)if((y+t)*(y+t)<=v)y+=t;
        j->tone[i]=y;
    }
}
static int c30_map(const uint8_t *lut,int x){
    return x<=0?0:lut[x>16383?16383:x];
}
/* One 2x2 RGGB cell per chroma sample; full-resolution luminance via
 * bilinear green at R/B sites, preserving both independent green sites.
 * Scaled outputs use 4x4 box samples. Halo is inside the physical RAW. */
static inline void c30_cell(const uint8_t *raw,unsigned x,unsigned y,int reduced,
                            const struct u10_color *c,struct u10_jpg *j,int *rgb,int *dy) {
    const uint8_t *p=raw+y*8400+(x>>1)*3;
    int r=p[0]+((p[1]&15)<<8),g1=(p[1]>>4)+(p[2]<<4);
    p+=8400;
    int g2=p[0]+((p[1]&15)<<8),b=(p[1]>>4)+(p[2]<<4);
    int g=(g1+g2+1)>>1;
    if(reduced){
        int rr=0,gg=0,bb=0;
        for(unsigned v=0;v<=2;v+=2)for(unsigned u=0;u<=2;u+=2){
            rr+=c30_dn(raw,x+u,y+v);
            gg+=c30_dn(raw,x+u+1,y+v)+c30_dn(raw,x+u,y+v+1);
            bb+=c30_dn(raw,x+u+1,y+v+1);
        }
        r=rr>>2;g=gg>>3;b=bb>>2;
    }
    int dx=(int)x-2800,ddy=(int)y-1864;
    int rad=(dx*dx+ddy*ddy)>>13;
    int gain=1024+(rad>>2)+((rad*rad)>>12);
    int black=(int)c->black;
    r=(((r-black)*(int)c->r+256)>>9);
    b=(((b-black)*(int)c->b+256)>>9);
    int green=g-black;
    /* Approximate Z30 camera RGB to sRGB under camera WB, Q8. */
    int R=(437*r-85*green-96*b)>>8,G=(-69*r+438*green-113*b)>>8,B=(-107*green+363*b)>>8;
    /* Roll saturated raw whites together to prevent magenta highlights. */
    if(g>=4075 && r>3760 && b>3760)R=G=B=16383;
    rgb[0]=c30_map(j->tone,(R*gain)>>10);
    rgb[1]=c30_map(j->tone,(G*gain)>>10);
    rgb[2]=c30_map(j->tone,(B*gain)>>10);
    if(dy){
        int mid=c30_map(j->tone,(green*gain)>>10);
        int gr=(g1+g2+c30_dn(raw,x-1,y)+c30_dn(raw,x,y-1)+2)>>2;
        int gb=(g1+g2+c30_dn(raw,x+2,y+1)+c30_dn(raw,x+1,y+2)+2)>>2;
        int gs[4]={gr,g1,g2,gb};
        for(unsigned i=0;i<4;i++)dy[i]=c30_map(j->tone,((gs[i]-black)*gain)>>10)-mid;
    }
}
static void c30_small(const uint8_t *raw,unsigned x,unsigned y,unsigned w,unsigned h,
                      const struct u10_color *c,struct u10_jpg *j,int *rgb) {
    unsigned u=16+2*((2*x+1)*1392/w),v=8+2*((2*y+1)*928/h);
    c30_cell(raw,u,v,1,c,j,rgb,0);
}
#if C30_STRIPES
static __attribute__((noinline,noclone)) unsigned c30_jpeg(struct u10_jpg *j,unsigned off,unsigned limit,const uint8_t *raw,
#else
static unsigned c30_jpeg(struct u10_jpg *j,unsigned off,unsigned limit,const uint8_t *raw,
#endif
                         const struct u10_color *c,unsigned w,unsigned h,unsigned q) {
    j->pos=off;j->limit=limit;j->nb=j->bits=0;
    j->dst=c30_at(j,off);
    if(!j->dst)return 0;
    for(unsigned k=0;k<3;k++)j->last[k]=0;
    u10_be(j,0xffd8);u10_be(j,0xffdb);u10_be(j,67);u10_byte(j,0);
    for(unsigned k=0;k<64;k++)u10_byte(j,k?q:8);
    u10_be(j,0xffc0);u10_be(j,17);u10_byte(j,8);u10_be(j,h);u10_be(j,w);u10_byte(j,3);
    for(unsigned k=1;k<=3;k++){u10_byte(j,k);u10_be(j,k==1?0x2200:0x1100);}
    u10_be(j,0xffc4);u10_be(j,210);u10_byte(j,0);
    for(unsigned i=1;i<=16;i++)u10_byte(j,i==4?12:0);
    for(unsigned i=0;i<12;i++)u10_byte(j,i);
    u10_byte(j,16);for(unsigned i=1;i<=16;i++)u10_byte(j,i==8?162:0);
    u10_byte(j,0);
    for(unsigned r=0;r<16;r++)for(unsigned n=1;n<=10;n++)u10_byte(j,r*16+n);
    u10_byte(j,240);u10_be(j,0xffda);u10_be(j,12);u10_byte(j,3);
    for(unsigned i=1;i<=3;i++){u10_byte(j,i);u10_byte(j,0);}
    u10_byte(j,0);u10_be(j,0x3f00);
    for(unsigned y=0;y<h;y+=16) {
        if(!software_idle())return 0;
        preview_progress(y,h);
        for(unsigned x=0;x<w;x+=16) {
            for(unsigned k=0;k<64;k++) {
                unsigned u=2*(k&7),v=2*(k>>3);
                int *Y=&j->block[(v>>3)*2+(u>>3)][(v&7)*8+(u&7)];
                int t[3];
                if(w==5568) {
                    int dy[4];
                    c30_cell(raw,x+u+16,y+v+8,0,c,j,t,dy);
                    int l=(77*t[0]+150*t[1]+29*t[2]+128)>>8;
                    Y[0]=clamp8(l+dy[0])-128;Y[1]=clamp8(l+dy[1])-128;
                    Y[8]=clamp8(l+dy[2])-128;Y[9]=clamp8(l+dy[3])-128;
                }else{
                    int sum[3]={0,0,0};
                    for(unsigned m=0;m<4;m++) {
                        unsigned px=x+u+(m&1),py=y+v+(m>>1);
                        c30_small(raw,px<w?px:w-1,py<h?py:h-1,w,h,c,j,t);
                        Y[(m>>1)*8+(m&1)]=((77*t[0]+150*t[1]+29*t[2]+128)>>8)-128;
                        for(unsigned n=0;n<3;n++)sum[n]+=t[n];
                    }
                    for(unsigned n=0;n<3;n++)t[n]=sum[n]>>2;
                }
                j->block[4][k]=(-43*t[0]-85*t[1]+128*t[2])>>8;
                j->block[5][k]=(128*t[0]-107*t[1]-21*t[2])>>8;
            }
            for(unsigned k=0;k<6;k++)c30_block(j,k,q);
            if(j->pos>limit)return 0;
        }
    }
    u10_bits(j,127,7);u10_be(j,0xffd9);
    return j->pos<=limit?j->pos-off:0;
}
