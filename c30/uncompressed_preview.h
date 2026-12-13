/* Self-contained 4:4:4 baseline JPEG for inspection, not the camera's rendering.
 * All RGB samples come from THIS readout (RGGB effective crop). RAW never
 * passes through the preview pipeline. DC/AC use separate canonical tables. */
struct u10_jpg {
    uint8_t *dst;
    unsigned pos,limit,bits,nb;
    int last[3],block[3][64],tmp[64];
};
struct u10_color {unsigned r,b,black;};
static unsigned u10_tone(unsigned x,unsigned gain,unsigned black) {
    if(x<=black)return 0;
    unsigned v=(x-black)*gain;
    if(v>=(4095-black)*512u)return 255;
    unsigned a=v*32/(4095-black)*4u;
    unsigned y=0;
    for(unsigned t=128;t;t>>=1)if((y+t)*(y+t)<=a)y+=t;
    return y;
}
static void u10_pixel(const uint8_t *raw,unsigned x,unsigned y,unsigned w,unsigned h,
                      const struct u10_color *c,int *rgb) {
    /* Average four 2x2 cells in the footprint before gamma. */
    unsigned u=16+2*((2*x+1)*1392/w),v=8+2*((2*y+1)*928/h);
    unsigned r=0,g=0,b=0;
    for(unsigned j=0;j<2;++j)for(unsigned i=0;i<2;++i) {
        const uint8_t *p=raw+(v+2*j)*8400+u*3/2+i*3;
        r+=p[0]+((p[1]&15u)<<8);g+=(p[1]>>4)+(p[2]<<4);
        p+=8400;g+=p[0]+((p[1]&15u)<<8);b+=(p[1]>>4)+(p[2]<<4);
    }
    rgb[0]=u10_tone((r+2)>>2,c->r,c->black);
    rgb[1]=u10_tone((g+4)>>3,512,c->black);
    rgb[2]=u10_tone((b+2)>>2,c->b,c->black);
}
static void u10_byte(struct u10_jpg *j,unsigned v) {
    if(j->pos<j->limit)j->dst[j->pos++]=v;
    else j->pos=j->limit+1;
}
static void u10_be(struct u10_jpg *j,unsigned v) {u10_byte(j,v>>8);u10_byte(j,v);}
static void u10_bits(struct u10_jpg *j,unsigned v,unsigned n) {
    j->bits=(j->bits<<n)|(v&((1u<<n)-1));j->nb+=n;
    while(j->nb>=8) {
        j->nb-=8;unsigned b=(j->bits>>j->nb)&255;
        u10_byte(j,b);if(b==255)u10_byte(j,0);
    }
}
static unsigned u10_cat(int v) {
    unsigned a=v<0?-v:v,n=0;while(a){++n;a>>=1;}return n;
}
static void u10_block(struct u10_jpg *j,unsigned ch,unsigned q) {
    static const int8_t basis[64]={
        23,23,23,23,23,23,23,23,31,27,18,6,-6,-18,-27,-31,
        30,12,-12,-30,-30,-12,12,30,27,-6,-31,-18,18,31,6,-27,
        23,-23,-23,23,23,-23,-23,23,18,-31,6,27,-27,-6,31,-18,
        12,-30,30,-12,-12,30,-30,12,6,-18,27,-31,31,-27,18,-6};
    static const uint8_t zig[64]={
        0,1,8,16,9,2,3,10,17,24,32,25,18,11,4,5,
        12,19,26,33,40,48,41,34,27,20,13,6,7,14,21,28,
        35,42,49,56,57,50,43,36,29,22,15,23,30,37,44,51,
        58,59,52,45,38,31,39,46,53,60,61,54,47,55,62,63};
    for(unsigned row=0;row<8;row++)for(unsigned x=0;x<8;x++) {
        int sum=0;
        for(unsigned k=0;k<8;k++)sum+=j->block[ch][row*8+k]*basis[x*8+k];
        j->tmp[x*8+row]=sum;
    }
    unsigned run=0;
    for(unsigned i=0;i<64;i++) {
        unsigned x=zig[i]&7,y=zig[i]>>3;
        int sum=0;
        for(unsigned k=0;k<8;k++)sum+=j->tmp[x*8+k]*basis[y*8+k];
        int div=(int)(i?q:8)*4096;
        int v=(sum+(sum<0?-div/2:div/2))/div;
        if(!i) {
            int prev=j->last[ch];j->last[ch]=v;v-=prev;
            u10_bits(j,u10_cat(v),4);
        } else {
            if(!v){++run;continue;}
            while(run>=16){u10_bits(j,161,8);run-=16;}
            u10_bits(j,run*10+u10_cat(v),8);run=0;
        }
        u10_bits(j,(unsigned)(v<0?v-1:v),u10_cat(v));
    }
    if(run)u10_bits(j,0,8);
}
static unsigned u10_jpeg(struct u10_jpg *j,uint8_t *dst,unsigned cap,const uint8_t *raw,
                         const struct u10_color *c,unsigned w,unsigned h,unsigned q) {
    j->dst=dst;j->limit=cap;j->pos=j->nb=j->bits=0;
    for(unsigned k=0;k<3;++k)j->last[k]=0;
    u10_be(j,0xffd8);u10_be(j,0xffdb);u10_be(j,67);u10_byte(j,0);
    for(unsigned k=0;k<64;k++)u10_byte(j,k?q:8);
    u10_be(j,0xffc0);u10_be(j,17);u10_byte(j,8);u10_be(j,h);u10_be(j,w);u10_byte(j,3);
    for(unsigned k=1;k<=3;k++){u10_byte(j,k);u10_be(j,0x1100);}
    u10_be(j,0xffc4);u10_be(j,210);u10_byte(j,0);
    for(unsigned i=1;i<=16;i++)u10_byte(j,i==4?12:0);
    for(unsigned i=0;i<12;i++)u10_byte(j,i);
    u10_byte(j,16);for(unsigned i=1;i<=16;i++)u10_byte(j,i==8?162:0);
    u10_byte(j,0);
    for(unsigned r=0;r<16;r++)for(unsigned n=1;n<=10;n++)u10_byte(j,r*16+n);
    u10_byte(j,240);u10_be(j,0xffda);u10_be(j,12);u10_byte(j,3);
    for(unsigned i=1;i<=3;i++){u10_byte(j,i);u10_byte(j,0);}
    u10_byte(j,0);u10_be(j,0x3f00);
    for(unsigned y=0;y<h;y+=8) {
        if(!software_idle())return 0;
        for(unsigned x=0;x<w;x+=8) {
            for(unsigned i=0;i<64;i++) {
                int t[3];u10_pixel(raw,x+(i&7),y+i/8,w,h,c,t);
                int r=t[0],g=t[1],b=t[2];
                j->block[0][i]=((77*r+150*g+29*b+128)>>8)-128;
                j->block[1][i]=(-43*r-85*g+128*b+128)>>8;
                j->block[2][i]=(128*r-107*g-21*b+128)>>8;
            }
            for(unsigned k=0;k<3;k++)u10_block(j,k,q);
            if(j->pos>cap)return 0;
        }
    }
    u10_bits(j,127,7);u10_be(j,0xffd9);
    return j->pos<=cap?j->pos:0;
}
