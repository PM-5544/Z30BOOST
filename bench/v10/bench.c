/* Z30 C1.20. No shutter hooks, no direct peripheral writes. One run / boot.
 * One private pool16 block per request. Never free/reuse submitted storage. */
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
enum {W=5568,H=128,P=W*H,N=2*P,G=4096,C=1048576,SIZE=N+3*G+C,SPAN=0x34c800,CH=4096};
enum {IDLE,BOOT,LOAD_SD,SERIAL,PAIR,DONE,FILEERR,POOLERR,INITERR,BUSY,JOBERR,OUTPUTERR,COLLISION,DATAERR,PEERERR,DEVICEERR};
typedef struct {U task[13],conf[7],entered;} Task;
typedef struct {U h,rec,base,sample,lane,copy_ticks,clean_ticks,t0,t1,rc,n,crc,guard,src_crc,history[6];} Row;
typedef struct {U magic,version,mode,status,count,step,pools[4],sd[2],dev[2],post[2];Row row[8];U crc;} Report;
typedef struct {U j[56],args[12],desc[7],out[4];} Job;
typedef struct {U phase,token,ack,status;Task t[2];Report r;Job job[8];B dma[CH+64];} State;
_Static_assert(sizeof(State)<16384 && offsetof(State,status)==12 && sizeof(Report)==177*4,"layout");
static U now(void){U lo,hi;asm volatile("mrrc p15,0,%0,%1,c14":"=&r"(lo),"=&r"(hi));return lo;}
static U word(U a){return a>=0xc1800000&&a<0xc7a00000&&!(a&3)?*(volatile U*)a:0;}
static int idle(void){return !(word(0xc1f87a74)&0xc0000000)&&!PHOTO()&&!(word(0xc1f87a74)&0xc0000000);}
__attribute__((noinline,noclone)) U check(const B *p,U n){
 U x=~0u;
 while(n--){x^=*p++;for(int k=0;k<8;k++)x=(x>>1)^((0-(x&1))&0xedb88320u);}
 return ~x;
}
__attribute__((noinline,noclone)) void fill(B*p,U n){while(n--)*p++=165;}
static void cache(B*p,int invalidate){
 for(U i=0;i<SIZE;i+=65536)(invalidate?INV:CLEAN)(p+i,SIZE-i>65536?65536:SIZE-i);
 asm volatile("dsb sy":::"memory");
}
static int absent(const char *name){
 int fd=OPEN(name,0,0);if(fd>=0)CLOSE(fd);
 return (U)fd==0x80000010u;
}
/* Aligned staging keeps file DMA separate from the hardware leases. */
static int file(State*s,char kind,U id,B*p,U n){
 char path[]="A:\\Z30\\E6P0.BIN";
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
static int owned(Row*x){
 return x->h && x->rec && word(x->h)==1&&word(x->h+4)==x->rec&&word(x->rec)==x->base&&
 word(x->rec+4)==SPAN&&word(x->rec+8)==x->h&&x->base>=0xd4e00000u&&
 x->base<=0xe55e8000u-SPAN&&!(x->base&511);
}
static U expected(U id){return id?0x2da5c47cu:0xf157d68cu;}
static U prepare(State*s,U i){
 Row*x=s->r.row+i;Job*q=s->job+i;
 x->sample=((i>>1)^i)&1;x->lane=i&1;
 if(!idle())return BUSY;
 if(!ON(16)||REMAIN(16,0)<13)return POOLERR;
 x->h=GET(1,16,SIZE);x->rec=word(x->h+4);x->base=word(x->rec);
 if(!owned(x))return POOLERR;
 for(U k=0;k<i;k++){
  Row*v=s->r.row+k;
  if(!owned(v)|| (v->base<x->base+SPAN && x->base<v->base+SPAN))return POOLERR;
 }
 B*base=(B*)x->base,*y=base+G,*dst=y+N+G;
 cache(base,1);fill(base,SIZE);
 U t=now();
 if(i<2){
  if(!file(s,'S',i,y,N))return FILEERR;
  s->r.sd[i]=now()-t;
 }else{
  COPY(y,(B*)s->r.row[x->sample].base+G,N);
  x->copy_ticks=now()-t;
 }
 if(check(y,N)!=expected(x->sample))return DATAERR;
 U*d=q->desc,*a=q->args,*j=q->j;
 d[0]=1+(W<<16);d[1]=W+(W<<16);d[2]=H+(W<<16);d[3]=H;
 d[5]=(U)y;d[6]=(U)y+P;q->out[2]=(U)dst;
 a[0]=(U)d;a[1]=(U)q->out;a[2]=C;a[4]=5;a[7]=2<<16;
 for(U k=0;k<6;k++)j[40+k]=a[4+k];
 BUILD(a,j+40,j);
 if(j[5]!=(U)y||j[6]!=(U)y+P||j[7]!=(U)dst||j[8]!=C||j[0]!=d[0]||j[1]!=H||j[3]!=W||j[4]!=W||j[13]!=(U)(j+40))return JOBERR;
 j[11]=~0u;j[12]=0;
 t=now();cache(base,0);x->clean_ticks=now()-t;
 return 0;
}
typedef U (*Sync)(U*,U);
static void submit(State*s,U i){
 Row*x=s->r.row+i;
 if(!idle()||!owned(x)){x->rc=~0u;return;}
 Sync fn=(Sync)(x->lane?0x10125cafu:0x10219469u);
 x->t0=now();x->rc=fn(s->job[i].j,50);x->t1=now();
}
static U verify(State*s,U i){
 Row*x=s->r.row+i;U*j=s->job[i].j;
 if(x->rc||!owned(x))return JOBERR;
 for(U k=0;k<6;k++)x->history[k]=j[16+k];
 U n=x->n=j[18];
 if(j[16]||j[17]!=32768||n<600||n>=C||j[19]!=1||j[20]!=j[17]||j[21]!=n)return JOBERR;
 B*b=(B*)x->base,*y=b+G,*dst=y+N+G;
 cache(b,1);
 for(U k=0;k<G;k++)if(b[k]!=165||y[N+k]!=165||dst[C+k]!=165)x->guard=1;
 x->src_crc=check(y,N);x->crc=check(dst,n);
 if(x->guard||x->src_crc!=expected(x->sample)||dst[0]!=255||dst[1]!=216||dst[n-2]!=255||dst[n-1]!=217)return OUTPUTERR;
 if(!file(s,'J',i,dst,n))return FILEERR;
 if(!x->lane && x->crc!=(x->sample?0x2b95068bu:0xf2007ef8u))return OUTPUTERR;
 if(i>=4 && x->crc!=s->r.row[i-4].crc)return OUTPUTERR;
 if(i==3&&x->crc==s->r.row[1].crc)return OUTPUTERR;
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
 char probe[]="A:\\Z30\\E6P0.BIN";
 for(U i=0;i<9;i++){
  probe[10]='0'+i;
  if(!absent(probe))return COLLISION;
 }
 probe[9]='J';probe[12]='J';probe[13]='P';probe[14]='G';
 for(U i=0;i<8;i++){probe[10]='0'+i;if(!absent(probe))return COLLISION;}
 if(!save(s,0))return FILEERR;
 if(r->pools[3]<20||r->pools[3]>80)return POOLERR;
 if(r->dev[0]!=0xc1801cd8u)return DEVICEERR;
 U limit=r->mode||r->dev[1]!=0xc1801cccu?1:8;
 for(U i=0;i<limit;i++){U err=prepare(s,i);if(err)return err;}
 s->status=SERIAL;
 if(!save(s,1))return FILEERR;
 for(U i=0;i<limit&&i<4;i++){
  submit(s,i);U err=verify(s,i);if(err)return err;
  if(!save(s,2+i))return FILEERR;
 }
 if(limit==1)return r->mode?DONE:DEVICEERR;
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
  if(!save(s,6+(i-4)/2))return FILEERR;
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
 s->status=BOOT;s->r.magic=0x31423645;s->r.version=1;s->r.mode=row;
 for(U i=0;i<(row?1u:2u);i++){
  U*t=s->t[i].task,*c=s->t[i].conf;
  c[0]=1;c[1]=32;c[2]=16384;c[4]=0x42453657;c[5]=0x3030+i;
  EVENT(t+8,c+4);t[11]=ptr[2*i+1];t[12]=1;
  if((int32_t)t[8]<=0||CREATE(t,ptr[2*i],c)||(int32_t)t[0]<=0||START(t)){s->status=INITERR;return;}
 }
 if(POST(s->t[0].task,1))s->status=INITERR;
}
