/* RAW12 LE pairs -> TIFF MSB-first. Independent blocks, exactly n bytes.
 * Chunk-aligned inputs for SWAR. Never use vector code in a task until
 * hardware support and RTOS ownership of vector registers are established. */
typedef uint32_t alias32 __attribute__((may_alias));
static __attribute__((noinline,noclone)) void pack_words(uint8_t *dst,const uint8_t *src,unsigned n){
    if(!(((uintptr_t)dst|(uintptr_t)src)&3)){
        while(n>=12){
            const alias32 *s=(const alias32 *)src;
            alias32 *d=(alias32 *)dst;
            uint32_t x=s[0],y=s[1],z=s[2];
            /* Nibbles from offsets +1,+1,+3,-3,-1,-1; only the outer
             * nibbles of the middle word cross a 32-bit boundary. */
            d[0]=((x>>4)&0x0f0000ffu)|(y<<28)|((x>>12)&0xf00u)|
                 ((x<<12)&0xf000u)|((x<<4)&0xff0000u);
            d[1]=((y>>4)&0xff0000u)|(((y>>12)|(z<<20))&0x0f00000fu)|
                 (((y<<12)|(x>>20))&0xf00000f0u)|((y<<4)&0xff00u);
            d[2]=((z>>4)&0xff00u)|((z>>12)&0xf0000u)|((z<<12)&0xf00000u)|
                 ((z<<4)&0xff0000ffu)|(y>>28);
            n-=12;src+=12;dst+=12;
        }
    }
    u10_pack(dst,src,n);
}
#if TEST_NEON
extern void pack_vec(uint8_t *,const uint8_t *,unsigned);
static void pack_simd(uint8_t *dst,const uint8_t *src,unsigned n){
    unsigned span=n-n%24;
    if(span)pack_vec(dst,src,span);
    u10_pack(dst+span,src+span,n-span);
}
#endif
