/* Z30 C1.20. No shutter hooks, no direct peripheral writes. One run / boot.
 * Two immutable full frames. One guarded output lease per job, held until restart. */
#include <stdint.h>
#include <stddef.h>
typedef uint32_t U;
typedef uint8_t B;
#define OPEN ((int32_t (*)(const char*,U,U))0x102c89c5u)
#define READ ((U (*)(int32_t,void*,U,U*))0x102c8a3bu)
#define WRITE ((U (*)(int32_t,void*,U,U*))0x102c8a6bu)
#define CLOSE ((U (*)(int32_t))0x102c89efu)
#define CLEAN ((void (*)(void*,U))0x10204b0du)
#define INV ((void (*)(void*,U))0x10204b7du)
#define COPY ((void *(*)(void*,const void*,U))0x10199bdcu)
#define PHOTO ((U (*)(void))0x1020bb8bu)
#define REMAIN ((U (*)(U,U))0x100cc63du)
#define GET ((U (*)(U,U,U))0x100cc513u)
#define ON ((int (*)(U))0x10141c95u)
#define BUILD ((void (*)(U*,U*,U*))0x100978a5u)
#define SLEEP ((void (*)(U))0x1021994bu)
#define POST ((int (*)(void*,U))0x10199cddu)
#define EVENT ((void (*)(void*,void*))0x10199d79u)
#define CREATE ((int (*)(void*,U,void*))0x10219877u)
#define START ((int (*)(void*))0x10199cd7u)
#define DISPATCH ((void (*)(void*))0x10199c91u)
#define LOAD(x) __atomic_load_n(&(x),__ATOMIC_ACQUIRE)
#define STORE(x,v) __atomic_store_n(&(x),v,__ATOMIC_RELEASE)
enum {W=5568,H=3712,P=W*H,N=2*P,G=4096,JOBS=18,UNIT=0x34c800,CH=32768};
enum {IDLE,BOOT,LOAD_SD,SERIAL,PAIR,DONE,FILEERR,POOLERR,INITERR,BUSY,JOBERR,OUTPUTERR,COLLISION,DATAERR,PEERERR,DEVICEERR,PARTIAL};
typedef struct {U task[13],conf[7],entered;} Task;
typedef struct {U h,rec,base,span;} Lease;
typedef struct {Lease dst;U sample,lane,clean_ticks,t0,t1,rc,n,crc,guard,seed,history[24],capacity,crc_ticks,write_ticks,file_id;} Row;
typedef struct {U magic,version,mode,status,count,step,pools[4],sd[2],dev[2],post[2];Lease src[2];U input_crc[2],audit_crc[2],load_check[2],audit_ticks[2],cache_ticks[2],group_start[6],start,finish,remaining,flags,start_hi,finish_hi;Row row[JOBS];U crc;} Report;
typedef struct {U j[56],args[12],desc[7],out[4],prior[4];} Job;
typedef struct {U phase,token,ack,status;Task t[2];Report r;Job job[JOBS];B dma[CH+64];} State;
_Static_assert(sizeof(State)<49152 && offsetof(State,status)==12 && sizeof(Report)==803*4,"layout");
static U stamp(U *high){U lo,hi;asm volatile("mrrc p15,0,%0,%1,c14":"=&r"(lo),"=&r"(hi));if(high)*high=hi;return lo;}
static U now(void){return stamp(0);}
static U word(U a){return a>=0xc1800000&&a<0xc7a00000&&!(a&3)?*(volatile U*)a:0;}
static int idle(void){return !(word(0xc1f87a74)&0xc0000000)&&!PHOTO()&&!(word(0xc1f87a74)&0xc0000000);}
__attribute__((noinline,noclone)) U check(const B *p,U n){
 static const U tab[256]={
0x0,0x77073096,0xee0e612c,0x990951ba,0x76dc419,0x706af48f,0xe963a535,0x9e6495a3,
0xedb8832,0x79dcb8a4,0xe0d5e91e,0x97d2d988,0x9b64c2b,0x7eb17cbd,0xe7b82d07,0x90bf1d91,
0x1db71064,0x6ab020f2,0xf3b97148,0x84be41de,0x1adad47d,0x6ddde4eb,0xf4d4b551,0x83d385c7,
0x136c9856,0x646ba8c0,0xfd62f97a,0x8a65c9ec,0x14015c4f,0x63066cd9,0xfa0f3d63,0x8d080df5,
0x3b6e20c8,0x4c69105e,0xd56041e4,0xa2677172,0x3c03e4d1,0x4b04d447,0xd20d85fd,0xa50ab56b,
0x35b5a8fa,0x42b2986c,0xdbbbc9d6,0xacbcf940,0x32d86ce3,0x45df5c75,0xdcd60dcf,0xabd13d59,
0x26d930ac,0x51de003a,0xc8d75180,0xbfd06116,0x21b4f4b5,0x56b3c423,0xcfba9599,0xb8bda50f,
0x2802b89e,0x5f058808,0xc60cd9b2,0xb10be924,0x2f6f7c87,0x58684c11,0xc1611dab,0xb6662d3d,
0x76dc4190,0x1db7106,0x98d220bc,0xefd5102a,0x71b18589,0x6b6b51f,0x9fbfe4a5,0xe8b8d433,
0x7807c9a2,0xf00f934,0x9609a88e,0xe10e9818,0x7f6a0dbb,0x86d3d2d,0x91646c97,0xe6635c01,
0x6b6b51f4,0x1c6c6162,0x856530d8,0xf262004e,0x6c0695ed,0x1b01a57b,0x8208f4c1,0xf50fc457,
0x65b0d9c6,0x12b7e950,0x8bbeb8ea,0xfcb9887c,0x62dd1ddf,0x15da2d49,0x8cd37cf3,0xfbd44c65,
0x4db26158,0x3ab551ce,0xa3bc0074,0xd4bb30e2,0x4adfa541,0x3dd895d7,0xa4d1c46d,0xd3d6f4fb,
0x4369e96a,0x346ed9fc,0xad678846,0xda60b8d0,0x44042d73,0x33031de5,0xaa0a4c5f,0xdd0d7cc9,
0x5005713c,0x270241aa,0xbe0b1010,0xc90c2086,0x5768b525,0x206f85b3,0xb966d409,0xce61e49f,
0x5edef90e,0x29d9c998,0xb0d09822,0xc7d7a8b4,0x59b33d17,0x2eb40d81,0xb7bd5c3b,0xc0ba6cad,
0xedb88320,0x9abfb3b6,0x3b6e20c,0x74b1d29a,0xead54739,0x9dd277af,0x4db2615,0x73dc1683,
0xe3630b12,0x94643b84,0xd6d6a3e,0x7a6a5aa8,0xe40ecf0b,0x9309ff9d,0xa00ae27,0x7d079eb1,
0xf00f9344,0x8708a3d2,0x1e01f268,0x6906c2fe,0xf762575d,0x806567cb,0x196c3671,0x6e6b06e7,
0xfed41b76,0x89d32be0,0x10da7a5a,0x67dd4acc,0xf9b9df6f,0x8ebeeff9,0x17b7be43,0x60b08ed5,
0xd6d6a3e8,0xa1d1937e,0x38d8c2c4,0x4fdff252,0xd1bb67f1,0xa6bc5767,0x3fb506dd,0x48b2364b,
0xd80d2bda,0xaf0a1b4c,0x36034af6,0x41047a60,0xdf60efc3,0xa867df55,0x316e8eef,0x4669be79,
0xcb61b38c,0xbc66831a,0x256fd2a0,0x5268e236,0xcc0c7795,0xbb0b4703,0x220216b9,0x5505262f,
0xc5ba3bbe,0xb2bd0b28,0x2bb45a92,0x5cb36a04,0xc2d7ffa7,0xb5d0cf31,0x2cd99e8b,0x5bdeae1d,
0x9b64c2b0,0xec63f226,0x756aa39c,0x26d930a,0x9c0906a9,0xeb0e363f,0x72076785,0x5005713,
0x95bf4a82,0xe2b87a14,0x7bb12bae,0xcb61b38,0x92d28e9b,0xe5d5be0d,0x7cdcefb7,0xbdbdf21,
0x86d3d2d4,0xf1d4e242,0x68ddb3f8,0x1fda836e,0x81be16cd,0xf6b9265b,0x6fb077e1,0x18b74777,
0x88085ae6,0xff0f6a70,0x66063bca,0x11010b5c,0x8f659eff,0xf862ae69,0x616bffd3,0x166ccf45,
0xa00ae278,0xd70dd2ee,0x4e048354,0x3903b3c2,0xa7672661,0xd06016f7,0x4969474d,0x3e6e77db,
0xaed16a4a,0xd9d65adc,0x40df0b66,0x37d83bf0,0xa9bcae53,0xdebb9ec5,0x47b2cf7f,0x30b5ffe9,
0xbdbdf21c,0xcabac28a,0x53b39330,0x24b4a3a6,0xbad03605,0xcdd70693,0x54de5729,0x23d967bf,
0xb3667a2e,0xc4614ab8,0x5d681b02,0x2a6f2b94,0xb40bbe37,0xc30c8ea1,0x5a05df1b,0x2d02ef8d};
 U x=~0u;
 while(n--)x=tab[(x^*p++)&255]^(x>>8);
 return ~x;
}
__attribute__((noinline,noclone)) void fill(B*p,U n){while(n--)*p++=165;}
static void cache(B*p,U size,int invalidate){
 for(U i=0;i<size;i+=65536)(invalidate?INV:CLEAN)(p+i,size-i>65536?65536:size-i);
 asm volatile("dsb sy":::"memory");
}
static int absent(const char *name){
 int fd=OPEN(name,0,0);if(fd>=0)CLOSE(fd);
 return (U)fd==0x80000010u;
}
/* Aligned staging keeps file DMA separate from the hardware leases. */
static int file(State*s,char kind,U id,B*p,U n){
 char path[]="A:\\Z30\\W6P0.BIN";
 if(kind=='S')path[7]='F';
 path[9]=kind;path[10]='0'+id;
 if(kind=='J'){path[12]='J';path[13]='P';path[14]='G';}
 if(!idle()||(kind!='S'&&!absent(path)))return 0;
 int fd=OPEN(path,kind=='S'?0:0x101,0);
 if(fd<0)return 0;
 B *b=(B*)(((U)s->dma+63)&~63u);
 int ok=1;
 for(U i=0;i<n;){
  U z=n-i>CH?CH:n-i,got=0;
  if(!idle()){ok=0;break;}
  if(kind=='S'){
   INV(b,z);U rc=READ(fd,b,z,&got);INV(b,z);
   if(rc||!got||got>z){ok=0;break;}
   COPY(p+i,b,got);
  }else{
   COPY(b,p+i,z);CLEAN(b,z);
   if(WRITE(fd,b,z,&got)||!got||got>z){ok=0;break;}
  }
  i+=got;
 }
 if(kind=='S'&&ok){U got=0;INV(b,CH);if(READ(fd,b,1,&got)||got)ok=0;INV(b,CH);}
 return !CLOSE(fd)&&ok;
}
static int save(State*s,U step){
 Report*r=&s->r;if(step!=8)r->status=s->status;r->step=step;
 r->crc=check((B*)r,sizeof(*r)-4);
 return file(s,'P',step,(B*)r,sizeof(*r));
}
static int owned(Lease*x){
 return x->h && x->rec && word(x->h)==1&&word(x->h+4)==x->rec&&word(x->rec)==x->base&&
 word(x->rec+4)==x->span&&word(x->rec+8)==x->h&&x->base>=0xd4e00000u&&
 x->base<=0xe55e8000u-x->span&&!(x->base&511);
}
static int acquire(State*s,Lease*x,U units){
 if(!idle()||!ON(16)||REMAIN(16,0)<units+12)return 0;
 x->span=units*UNIT;
 x->h=GET(1,16,x->span);x->rec=word(x->h+4);x->base=word(x->rec);
 if(!owned(x))return 0;
 for(U k=0;k<JOBS+2;k++){
  Lease*v=k<2?s->r.src+k:&s->r.row[k-2].dst;
  if(v==x||!v->h)continue;
  if(!owned(v)||(v->base<x->base+x->span && x->base<v->base+v->span))return 0;
 }
 return 1;
}
#ifndef SAMPLE_A_CRC
#define SAMPLE_A_CRC 1005748966u
#define SAMPLE_B_CRC 818825793u
#endif
static U expected(U id){return id?SAMPLE_B_CRC:SAMPLE_A_CRC;}
static U load_frame(State*s,U i){
 Lease*x=s->r.src+i;
 if(!acquire(s,x,12))return POOLERR;
 B*b=(B*)x->base;
 cache(b,N+2*G,1);fill(b,G);fill(b+G+N,G);
 U t=now();
 if(!file(s,'S',i,b+G,N))return FILEERR;
 s->r.sd[i]=now()-t;
 t=now();s->r.input_crc[i]=check(b+G,N);s->r.load_check[i]=now()-t;
 if(s->r.input_crc[i]!=expected(i))return DATAERR;
 t=now();cache(b,N+2*G,0);s->r.cache_ticks[i]=now()-t;
 return 0;
}
static U prepare(State*s,U i){
 Row*x=s->r.row+i;Job*q=s->job+i;
 /* cold AB/BA, warm ABBA, ABA+B, BAB+A, wrong-history AB */
 const B samples[JOBS]={0,1,1,0, 0,1,1,0, 0,1,0,1, 1,0,1,0, 0,1};
 x->sample=samples[i];x->lane=(i==2||i==3||i==11||i==15);
 U units=i<4?3:i<16?2:4;
 if(!acquire(s,&x->dst,units))return POOLERR;
 U C=x->capacity=units==2?6717440:units==3?3*UNIT-2*G:12582912;
 B*y=(B*)s->r.src[x->sample].base+G,*dst=(B*)x->dst.base+G;
 cache(dst-G,C+2*G,1);fill(dst-G,G+64);fill(dst+C,G);
 U*d=q->desc,*a=q->args,*j=q->j;
 d[0]=1+(W<<16);d[1]=W+(W<<16);d[2]=H+(W<<16);d[3]=H;
 d[5]=(U)y;d[6]=(U)y+P;q->out[2]=(U)dst;
 a[0]=(U)d;a[1]=(U)q->out;a[2]=6717440;a[3]=x->lane;
 a[7]=1<<16; /* Photo Normal, private no-prior history, stock feedback. */
 for(U k=0;k<6;k++)j[40+k]=a[4+k];
 BUILD(a,j+40,j);
 if(j[5]!=(U)y||j[6]!=(U)y+P||j[7]!=(U)dst||j[8]!=6717440||j[0]!=d[0]||j[1]!=H||j[3]!=W||j[4]!=W||j[13]!=(U)(j+40))return JOBERR;
 /* Keep Normal feedback thresholds independent of the physical lease. */
 if(j[10]!=5167104||j[11]!=6711180||j[12]!=4127628)return JOBERR;
 j[8]=C;
 U t=now();cache(dst-G,G+64,0);cache(dst+C,G,0);x->clean_ticks=now()-t;
 return 0;
}
typedef U (*Sync)(U*,U);
/* Private, stable per-job history. Force eligibility only on these two
 * known test samples. No metadata or previous camera job is modified. */
static int seed(State*s,U i){
 Row*x=s->r.row+i; Job*q=s->job+i;
 U sample=x->sample^(i>=16);
 U from=x->lane?3-sample:sample;
 Row*v=s->r.row+from;
 if(s->r.count<=from||v->lane!=x->lane||v->sample!=sample||!v->n||!v->history[1]||v->rc||v->guard)return 0;
 x->seed=from+1;
 q->prior[0]=1;q->prior[1]=1u<<24;q->prior[2]=v->history[1];q->prior[3]=v->n;
 q->j[41]=1;q->j[42]=1u<<24;q->j[45]=(U)q->prior;
 return 1;
}
static void submit(State*s,U i){
 Row*x=s->r.row+i;
 if(!idle()||!owned(&x->dst)||!owned(&s->r.src[x->sample])){x->rc=~0u;return;}
 Sync fn=(Sync)(x->lane?0x10125cafu:0x10219469u);
 x->t0=now();x->rc=fn(s->job[i].j,50);x->t1=now();
 if(!x->rc&&(s->job[i].j[16]||!s->job[i].j[18]||s->job[i].j[18]>x->capacity))x->rc=~1u;
}
static U verify(State*s,U i){
 Row*x=s->r.row+i;U*j=s->job[i].j,C=x->capacity;
 if(x->rc||!owned(&x->dst)||!owned(&s->r.src[x->sample]))return JOBERR;
 for(U k=0;k<24;k++)x->history[k]=j[16+k];
 U n=x->n=j[18],tries=j[19];
 if(j[16]||!j[17]||n<600||n>C||!tries||tries>10||j[18+2*tries]!=j[17]||j[19+2*tries]!=n)return JOBERR;
 B*b=(B*)x->dst.base,*dst=b+G,*src=(B*)s->r.src[x->sample].base;
 cache(b,C+2*G,1);cache(src,G,1);cache(src+N+G,G,1);
 for(U k=0;k<G;k++)if(b[k]!=165||dst[C+k]!=165||src[k]!=165||src[G+N+k]!=165)x->guard=1;
 if(x->guard||dst[0]!=255||dst[1]!=216||dst[n-2]!=255||dst[n-1]!=217)return OUTPUTERR;
 U t=now();x->crc=check(dst,n);x->crc_ticks=now()-t;
 /* Keep every distinct scene / lane / history combination. Repeats
  * must agree with the primary warm reference for that scene. */
 if(i>=6 && i<16 && !x->lane){
  Row*ref=s->r.row+4+x->sample;
  if(x->crc!=ref->crc||x->n!=ref->n)return OUTPUTERR;
 }
 if(i==1&&x->crc==s->r.row[0].crc)return OUTPUTERR;
 const B files[JOBS]={1,2,0,0,3,4,0,0,0,0,0,5,0,0,0,6,7,8};
 x->file_id=files[i];
 if(x->file_id){
  t=now();if(!file(s,'J',x->file_id-1,dst,n))return FILEERR;
  x->write_ticks=now()-t;
 }
 s->r.count++;return 0;
}
static U group(State*s,U g,U first,U end,int paired){
 Report*r=&s->r;U id=end-1;
 if(first>=4)for(U i=first;i<end;i++)if(!seed(s,i))return JOBERR;
 if(!idle())return BUSY;
 if(paired)STORE(s->token,id);
 r->group_start[g]=now();
 if(paired){
  r->post[g-3]=r->group_start[g];
  if(POST(s->t[1].task,1)){STORE(s->token,0);return PEERERR;}
 }
 for(U i=first;i<end-(U)paired;i++){
  if(paired&&LOAD(s->ack)==id&&r->row[id].rc)return JOBERR;
  submit(s,i);
  if(r->row[i].rc){
   if(paired&&LOAD(s->ack)!=id)return PEERERR;
   return JOBERR;
  }
 }
 if(paired){
  for(U w=0;LOAD(s->ack)!=id;w++){
   if(w>=700){STORE(s->token,0);return PEERERR;}
   SLEEP(10);
  }
  if(r->row[id].rc)return JOBERR;
 }
 for(U i=first;i<end;i++){U err=verify(s,i);if(err)return err;}
 return save(s,g+2)?0:FILEERR;
}
static U audit(State*s){
 for(U i=0;i<2;i++){
  Lease*x=s->r.src+i;if(!owned(x))return POOLERR;
  B*p=(B*)x->base+G;
  U t=now();cache(p,N,1);s->r.audit_crc[i]=check(p,N);
  s->r.audit_ticks[i]=now()-t;
  if(s->r.audit_crc[i]!=expected(i))return DATAERR;
 }
 return DONE;
}
static U run(State*s){
 Report*r=&s->r;
 for(U i=0;i<4;i++){
  U k=i==0?0:i==1?8:i==2?9:16;
  r->pools[i]=ON(k)?REMAIN(k,0):~0u;
 }
 r->dev[0]=word(0xc1809044);r->dev[1]=word(0xc1809060);
 char probe[]="A:\\Z30\\W6P0.BIN";
 for(U i=0;i<9;i++){
  probe[10]='0'+i;
  if(!absent(probe))return COLLISION;
 }
 probe[9]='J';probe[12]='J';probe[13]='P';probe[14]='G';
 for(U i=0;i<8;i++){probe[10]='0'+i;if(!absent(probe))return COLLISION;}
 if(!save(s,0))return FILEERR;
 if(r->pools[3]>80||r->pools[3]<58)return POOLERR;
 if(r->dev[0]!=0xc1801cd8u)return DEVICEERR;
 int dual=!r->mode&&r->dev[1]==0xc1801cccu&&r->pools[3]>=80;
 r->flags=dual?1:0;
 for(U i=0;i<2;i++){U err=load_frame(s,i);if(err)return err;}
 for(U i=0;i<JOBS;i++){
  if(!dual&&(i==2||i==3||(i>=8&&i<16)))continue;
  U err=prepare(s,i);if(err)return err;
 }
 r->remaining=REMAIN(16,0);
 s->status=SERIAL;
 if(!save(s,1))return FILEERR;
 U err=group(s,0,0,2,0);if(err)return err;
 if(dual){err=group(s,1,2,4,0);if(err)return err;}
 err=group(s,2,4,8,0);if(err)return err;
 if(dual){
  s->status=PAIR;
  err=group(s,3,8,12,1);if(err)return err;
  err=group(s,4,12,16,1);if(err)return err;
 }
 s->status=SERIAL;
 err=group(s,5,16,18,0);if(err)return err;
 err=audit(s);return err==DONE&&!dual&&!r->mode?PARTIAL:err;
}
void peer(State*s,U ev){
 if(!s||!(ev&1))return;
 U id=__atomic_exchange_n(&s->token,0,__ATOMIC_ACQ_REL);
 if(id!=11&&id!=15)return;
 submit(s,id);STORE(s->ack,id);
}
void worker(State*s,U ev){
 if(!s||!(ev&1))return;
 U old=1;
 if(!__atomic_compare_exchange_n(&s->phase,&old,2,0,__ATOMIC_ACQ_REL,__ATOMIC_ACQUIRE))return;
 SLEEP(250);s->status=LOAD_SD;
 if(!idle()){s->status=BUSY;STORE(s->phase,3);return;}
 s->r.start=stamp(&s->r.start_hi);U status=run(s);s->r.finish=stamp(&s->r.finish_hi);s->r.status=status;
 if(status!=COLLISION&&status!=PEERERR&&!save(s,8))status=FILEERR;
 s->status=status;
 STORE(s->phase,3);
}
void entry0(State*s){STORE(s->t[0].entered,1);DISPATCH(s->t[0].task);}
void entry1(State*s){STORE(s->t[1].entered,1);DISPATCH(s->t[1].task);}
void action(State*s,U row,U slot,const U*ptr){
 (void)slot;
 U old=0;
 if(!s||row>1||LOAD(s->phase))return;
 if(!idle()){s->status=BUSY;return;}
 if(!__atomic_compare_exchange_n(&s->phase,&old,1,0,__ATOMIC_ACQ_REL,__ATOMIC_ACQUIRE))return;
 s->status=BOOT;s->r.magic=0x33423657;s->r.version=3;s->r.mode=row;
 for(U i=0;i<(row?1u:2u);i++){
  U*t=s->t[i].task,*c=s->t[i].conf;
  c[0]=1;c[1]=32;c[2]=16384;c[4]=0x42453657;c[5]=0x3030+i;
  EVENT(t+8,c+4);t[11]=ptr[2*i+1];t[12]=1;
  if((int32_t)t[8]<=0||CREATE(t,ptr[2*i],c)||(int32_t)t[0]<=0||START(t)){s->status=INITERR;return;}
 }
 if(POST(s->t[0].task,1))s->status=INITERR;
}
