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
enum {W=5568,H=3712,P=W*H,N=2*P,G=4096,C=12582912,UNIT=0x34c800,CH=32768};
enum {IDLE,BOOT,LOAD_SD,SERIAL,PAIR,DONE,FILEERR,POOLERR,INITERR,BUSY,JOBERR,OUTPUTERR,COLLISION,DATAERR,PEERERR,DEVICEERR};
typedef struct {U task[13],conf[7],entered;} Task;
typedef struct {U h,rec,base,span;} Lease;
typedef struct {Lease dst;U sample,lane,clean_ticks,t0,t1,rc,n,crc,guard,src_crc,history[24];} Row;
typedef struct {U magic,version,mode,status,count,step,pools[4],sd[2],dev[2],post[2];Lease src[2];Row row[8];U crc;} Report;
typedef struct {U j[56],args[12],desc[7],out[4];} Job;
typedef struct {U phase,token,ack,status;Task t[2];Report r;Job job[8];B dma[CH+64];} State;
_Static_assert(sizeof(State)<49152 && offsetof(State,status)==12 && sizeof(Report)==329*4,"layout");
static U now(void){U lo,hi;asm volatile("mrrc p15,0,%0,%1,c14":"=&r"(lo),"=&r"(hi));return lo;}
static U word(U a){return a>=0xc1800000&&a<0xc7a00000&&!(a&3)?*(volatile U*)a:0;}
static int idle(void){return !(word(0xc1f87a74)&0xc0000000)&&!PHOTO()&&!(word(0xc1f87a74)&0xc0000000);}
__attribute__((noinline,noclone)) U check(const B *p,U n){
 static const U tab[16]={0,0x1db71064,0x3b6e20c8,0x26d930ac,0x76dc4190,0x6b6b51f4,0x4db26158,0x5005713c,
 0xedb88320,0xf00f9344,0xd6d6a3e8,0xcb61b38c,0x9b64c2b0,0x86d3d2d4,0xa00ae278,0xbdbdf21c};
 U x=~0u;
 while(n--){x^=*p++;x=tab[x&15]^(x>>4);x=tab[x&15]^(x>>4);}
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
 char path[]="A:\\Z30\\F6P0.BIN";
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
 for(U k=0;k<10;k++){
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
 if(check(b+G,N)!=expected(i))return DATAERR;
 cache(b,N+2*G,0);
 return 0;
}
static U prepare(State*s,U i){
 Row*x=s->r.row+i;Job*q=s->job+i;
 x->sample=((i>>1)^i)&1;x->lane=i<4?i/2:i&1;
 if(!acquire(s,&x->dst,4))return POOLERR;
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
 /* Keep the stock 6,717,440 B Normal sizing policy, but give the driver
  * a larger physical destination for the first encoding attempt. */
 if(j[10]!=5167104||j[11]!=6711180||j[12]!=4127628)return JOBERR;
 j[8]=C;
 U t=now();cache(dst-G,G+64,0);cache(dst+C,G,0);x->clean_ticks=now()-t;
 return 0;
}
typedef U (*Sync)(U*,U);
static void submit(State*s,U i){
 Row*x=s->r.row+i;
 if(!idle()||!owned(&x->dst)||!owned(&s->r.src[x->sample])){x->rc=~0u;return;}
 Sync fn=(Sync)(x->lane?0x10125cafu:0x10219469u);
 x->t0=now();x->rc=fn(s->job[i].j,50);x->t1=now();
}
static U verify(State*s,U i){
 Row*x=s->r.row+i;U*j=s->job[i].j;
 if(x->rc||!owned(&x->dst)||!owned(&s->r.src[x->sample]))return JOBERR;
 for(U k=0;k<24;k++)x->history[k]=j[16+k];
 U n=x->n=j[18],tries=j[19];
 if(j[16]||!j[17]||n<600||n>C||!tries||tries>10||j[18+2*tries]!=j[17]||j[19+2*tries]!=n)return JOBERR;
 B*b=(B*)x->dst.base,*dst=b+G,*src=(B*)s->r.src[x->sample].base;
 cache(b,C+2*G,1);cache(src,N+2*G,1);
 for(U k=0;k<G;k++)if(b[k]!=165||dst[C+k]!=165||src[k]!=165||src[G+N+k]!=165)x->guard=1;
 x->src_crc=check(src+G,N);x->crc=check(dst,n);
 if(x->guard||x->src_crc!=expected(x->sample)||dst[0]!=255||dst[1]!=216||dst[n-2]!=255||dst[n-1]!=217)return OUTPUTERR;
 if(!file(s,'J',i,dst,n))return FILEERR;
 if(i>=4 && x->crc!=s->r.row[x->lane?3-x->sample:x->sample].crc)return OUTPUTERR;
 if((i==1||i==3)&&x->crc==s->r.row[i-1].crc)return OUTPUTERR;
 s->r.count=i+1;
 return 0;
}
static U run(State*s){
 Report*r=&s->r;
 for(U i=0;i<4;i++){
  U k=i==0?0:i==1?8:i==2?9:16;
  r->pools[i]=ON(k)?REMAIN(k,0):~0u;
 }
 r->dev[0]=word(0xc1809044);r->dev[1]=word(0xc1809060);
 char probe[]="A:\\Z30\\F6P0.BIN";
 for(U i=0;i<9;i++){
  probe[10]='0'+i;
  if(!absent(probe))return COLLISION;
 }
 probe[9]='J';probe[12]='J';probe[13]='P';probe[14]='G';
 for(U i=0;i<8;i++){probe[10]='0'+i;if(!absent(probe))return COLLISION;}
 if(!save(s,0))return FILEERR;
 if(r->pools[3]<(r->mode?44u:68u)||r->pools[3]>80)return POOLERR;
 if(r->dev[0]!=0xc1801cd8u)return DEVICEERR;
 U limit=r->mode||r->dev[1]!=0xc1801cccu?2:8;
 for(U i=0;i<2;i++){U err=load_frame(s,i);if(err)return err;}
 for(U i=0;i<limit;i++){U err=prepare(s,i);if(err)return err;}
 s->status=SERIAL;
 if(!save(s,1))return FILEERR;
 for(U i=0;i<limit&&i<4;i+=2){
  /* No card, CRC or image transfer between the two synchronous calls. */
  submit(s,i);if(r->row[i].rc||s->job[i].j[16]||!s->job[i].j[18]||s->job[i].j[18]>C)return JOBERR;
  submit(s,i+1);if(r->row[i+1].rc)return JOBERR;
  U err=verify(s,i);if(err)return err;
  err=verify(s,i+1);if(err)return err;
  if(!save(s,2+i/2))return FILEERR;
 }
 if(limit==2)return r->mode?DONE:DEVICEERR;
 s->status=PAIR;
 for(U i=4;i<8;i+=2){
  U id=i+1;
  if(!idle())return BUSY;
  STORE(s->token,id);
  r->post[(i-4)/2]=now();
  if(POST(s->t[1].task,1))return PEERERR;
  submit(s,i);
  for(U w=0;LOAD(s->ack)!=id;w++){
   if(w>=700)return PEERERR;
   SLEEP(10);
  }
  if(r->row[i].rc||r->row[id].rc)return JOBERR;
  U err=verify(s,i);if(err)return err;
  err=verify(s,id);if(err)return err;
  if(!save(s,4+(i-4)/2))return FILEERR;
 }
 return DONE;
}
void peer(State*s,U ev){
 if(!s||!(ev&1))return;
 U id=__atomic_exchange_n(&s->token,0,__ATOMIC_ACQ_REL);
 if(id!=5&&id!=7)return;
 submit(s,id);STORE(s->ack,id);
}
void worker(State*s,U ev){
 if(!s||!(ev&1))return;
 U old=1;
 if(!__atomic_compare_exchange_n(&s->phase,&old,2,0,__ATOMIC_ACQ_REL,__ATOMIC_ACQUIRE))return;
 SLEEP(250);s->status=LOAD_SD;
 if(!idle()){s->status=BUSY;STORE(s->phase,3);return;}
 U status=run(s);s->r.status=status;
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
 s->status=BOOT;s->r.magic=0x32423646;s->r.version=2;s->r.mode=row;
 for(U i=0;i<(row?1u:2u);i++){
  U*t=s->t[i].task,*c=s->t[i].conf;
  c[0]=1;c[1]=32;c[2]=16384;c[4]=0x42453657;c[5]=0x3030+i;
  EVENT(t+8,c+4);t[11]=ptr[2*i+1];t[12]=1;
  if((int32_t)t[8]<=0||CREATE(t,ptr[2*i],c)||(int32_t)t[0]<=0||START(t)){s->status=INITERR;return;}
 }
 if(POST(s->t[0].task,1))s->status=INITERR;
}
