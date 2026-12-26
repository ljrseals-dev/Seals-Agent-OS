/* Seals Agent OS: freestanding, written from scratch. No model or sandbox yet. */
typedef unsigned char u8; typedef unsigned short u16; typedef unsigned int u32;
#ifdef HOST
#include <stdio.h>
#include <stdlib.h>
static u16 V[2000];
static char getkey(void){int c=getchar(); if(c==EOF)exit(0); return c;}
#else
static volatile u16 *const V=(u16*)0xB8000;
static u8 inb(u16 p){u8 v;__asm__ volatile("inb %1,%0":"=a"(v):"Nd"(p));return v;}
static char getkey(void){ /* PS/2 set 1, polled, unshifted */
 static const char m[58]="\0\0331234567890-=\b\tqwertyuiop[]\n\0asdfghjkl;'`\0\\zxcvbnm,./\0*\0 ";
 for(;;){ if(!(inb(0x64)&1))continue; u8 s=inb(0x60); if(s<58&&m[s])return m[s]; }}
#endif
static void put(int x,int y,const char*s,u8 c){for(;*s&&x<80;s++,x++)V[y*80+x]=(u16)(c<<8|(u8)*s);}
static void fill(int y0,int y1,u8 c){for(int i=y0*80;i<y1*80;i++)V[i]=(u16)(c<<8|' ');}
static int has(const char*s,const char*p){for(;*s;s++){int i=0;while(p[i]&&s[i]==p[i])i++;if(!p[i])return 1;}return 0;}

/* SHA-256 ported from zero-qemu block_device.cpp (MIT, Zero-QEMU Contributors). Input <= 119 bytes. */
static u32 rotr(u32 x,u32 n){return (x>>n)|(x<<(32-n));}
static void sha256(const u8*msg,u32 len,u8 out[32]){
  static const u32 K[64] = {
    0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,
    0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,
    0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,
    0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,
    0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,
    0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,
    0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,
    0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2
  };

  u32 h[8] = {
    0x6a09e667,0xbb67ae85,0x3c6ef372,0xa54ff53a,
    0x510e527f,0x9b05688c,0x1f83d9ab,0x5be0cd19
  };

  u8 buf[128]; u32 pad_len=len+9>64?128:64,bit_len=len*8;
  for(u32 i=0;i<pad_len;i++)buf[i]=i<len?msg[i]:0;
  buf[len]=0x80;
  for(int i=0;i<4;i++)buf[pad_len-1-i]=(u8)(bit_len>>(8*i));
  for(u32 chunk=0;chunk<pad_len;chunk+=64){
    u32 w[64];
    for (int i = 0; i < 16; ++i) {
      w[i] = ((u32)(buf[chunk + i*4]) << 24) | ((u32)(buf[chunk + i*4+1]) << 16) |
             ((u32)(buf[chunk + i*4+2]) << 8) | (u32)(buf[chunk + i*4+3]);
    }
    for (int i = 16; i < 64; ++i) {
      u32 s0 = rotr(w[i-15],7) ^ rotr(w[i-15],18) ^ (w[i-15] >> 3);
      u32 s1 = rotr(w[i-2],17) ^ rotr(w[i-2],19) ^ (w[i-2] >> 10);
      w[i] = w[i-16] + s0 + w[i-7] + s1;
    }
    u32 a=h[0],b=h[1],c=h[2],d=h[3],e=h[4],f=h[5],g=h[6],hh=h[7];
    for (int i = 0; i < 64; ++i) {
      u32 S1 = rotr(e,6) ^ rotr(e,11) ^ rotr(e,25);
      u32 ch = (e & f) ^ ((~e) & g);
      u32 t1 = hh + S1 + ch + K[i] + w[i];
      u32 S0 = rotr(a,2) ^ rotr(a,13) ^ rotr(a,22);
      u32 maj = (a & b) ^ (a & c) ^ (b & c);
      u32 t2 = S0 + maj;
      hh=g; g=f; f=e; e=d+t1; d=c; c=b; b=a; a=t1+t2;
    }
    h[0]+=a; h[1]+=b; h[2]+=c; h[3]+=d; h[4]+=e; h[5]+=f; h[6]+=g; h[7]+=hh;
  }
  for(int i=0;i<32;i++)out[i]=(u8)(h[i/4]>>(24-8*(i%4)));
}
/* Hash chain: SHA-256 over previous hash + event. Tamper-evident only; not anchored. */
struct rec{u8 prev[32],hash[32];char ev[40];}; static struct rec L[64]; static int n;
static void rh(const struct rec*r,u8 out[32]){u8 m[72];for(int i=0;i<32;i++)m[i]=r->prev[i];for(int i=0;i<40;i++)m[32+i]=(u8)r->ev[i];sha256(m,72,out);}
static int same(const u8*a,const u8*b){for(int i=0;i<32;i++)if(a[i]!=b[i])return 0;return 1;}
static int logev(const char*e){if(n==64)return 0;struct rec*r=&L[n];for(int i=0;i<32;i++)r->prev[i]=n?L[n-1].hash[i]:0;int i=0;for(;e[i]&&i<39;i++)r->ev[i]=e[i];for(;i<40;i++)r->ev[i]=0;rh(r,r->hash);n++;return 1;}
static int verify(void){static const u8 z[32];const u8*p=z;for(int i=0;i<n;i++){u8 h[32];rh(&L[i],h);if(!same(L[i].prev,p)||!same(L[i].hash,h))return 0;p=L[i].hash;}return 1;}

/* Update states from NORTHSTAR src/boot_state.c (MIT, Lewis James Seals Jr.). */
typedef enum{NS_STABLE,NS_STAGING,NS_PENDING,NS_PROBATION,NS_COMMITTING,NS_ROLLING_BACK}ns_state;
typedef enum{NS_OK,NS_ERR_TRANSITION}ns_err;
static ns_err ns_transition_ok(ns_state f, ns_state t) {
    switch (f) {
    case NS_STABLE:      return t == NS_STAGING ? NS_OK : NS_ERR_TRANSITION;
    case NS_STAGING:     return (t == NS_PENDING || t == NS_STABLE) ? NS_OK : NS_ERR_TRANSITION;
    case NS_PENDING:     return (t == NS_PROBATION || t == NS_ROLLING_BACK) ? NS_OK : NS_ERR_TRANSITION;
    case NS_PROBATION:   return (t == NS_COMMITTING || t == NS_ROLLING_BACK) ? NS_OK : NS_ERR_TRANSITION;
    case NS_COMMITTING:  return t == NS_STABLE ? NS_OK : NS_ERR_TRANSITION;
    case NS_ROLLING_BACK:return t == NS_STABLE ? NS_OK : NS_ERR_TRANSITION;
    }
    return NS_ERR_TRANSITION;
}

static ns_state st; static int good;
static int go(ns_state t){if(ns_transition_ok(st,t)!=NS_OK)return 0;st=t;return 1;}

static char code[70],fact[50]; static int pending,validated,slot;
static const char*gear="none";
static void readline(char*b,int max){int i=0;b[0]=0;for(;;){char c=getkey();if(c=='\n')return;if(c=='\b'){if(i)i--;}else if(c>=' '&&i<max-1)b[i++]=c;b[i]=0;fill(20,21,0x70);put(1,20,b,0x70);}}
static const char*names[6]={"1 Brain-L","2 Brain-C","3 Router","4 Memory","5 Ledger","6 Northstar"};
static void desktop(void){fill(0,25,0x17);fill(0,1,0x4F);put(1,0,"Seals Agent OS",0x4F);
 for(int i=0;i<6;i++){int x=4+(i%3)*26,y=3+(i/3)*5;put(x,y," [###] ",0x70);put(x,y+1," [###] ",0x70);put(x,y+2,names[i],0x1F);}
 put(1,13,"Press 1-6 to open an agent.",0x1E);}
static void msg(const char*s){fill(22,23,0x1E);put(1,22,s,0x1E);}

static void open(char k){desktop();
 if(k=='1'){put(1,19,"Type one line of candidate code, then Enter:",0x1F);readline(code,sizeof code);
  gear=has(code,"password")||has(code,"token")?"max":"high";
  /* text screen only, not isolation */
  int bad=!code[0]||has(code,"eval(")||has(code,"exec(")||has(code,"subprocess")||has(code,"system(")||has(code,"rm -rf");
  int ok=logev(bad?"gate REJECT":"gate PASS");pending=!bad&&ok;msg(!ok?"Ledger full: halted.":bad?"Gate rejected it.":"Passed. Brain-C must decide.");}
 else if(k=='2'){if(!pending){msg("Nothing waiting.");return;}put(1,19,code,0x1F);put(1,21,"Approve? y/n",0x1F);char c=getkey();
  if(c=='y'||c=='n'){int ok=logev(c=='y'?"approved":"rejected");pending=0;msg(!ok?"Ledger full: not recorded.":c=='y'?"Approved.":"Rejected.");}else msg("No decision.");}
 else if(k=='3'){put(1,19,"Last advised gear:",0x1F);put(20,19,gear,0x1E);}
 else if(k=='4'){put(1,17,fact[0]?fact:"No fact stored.",0x1F);put(1,18,validated?"VALIDATED":fact[0]?"CANDIDATE":"",0x1E);put(1,19,"a = add fact, v = validate",0x1F);
  char c=getkey();if(c=='a'){readline(fact,sizeof fact);validated=0;logev("fact candidate");}else if(c=='v'&&fact[0]){validated=1;logev("fact validated");}msg("Done.");}
 else if(k=='5'){int s=n>6?n-6:0;for(int i=s;i<n;i++)put(1,15+i-s,L[i].ev,0x1F);msg(verify()?"Chain verified.":"CHAIN BROKEN.");}
 else if(k=='6'){static const char*sn[]={"STABLE","STAGING","PENDING","PROBATION","COMMITTING","ROLLING_BACK"};
  put(1,18,slot?"Active slot: B":"Active slot: A",0x1F);put(1,19,sn[st],0x1E);put(1,21,"u = update, h = healthy boot, f = failed boot",0x1F);char c=getkey();
  if(c=='u'&&go(NS_STAGING)){go(NS_PENDING);good=0;logev("update pending");msg("Pending: needs 2 healthy boots.");}
  else if(c=='h'&&(st==NS_PENDING||st==NS_PROBATION)){if(st==NS_PENDING)go(NS_PROBATION);logev("healthy boot");
   if(++good==2){go(NS_COMMITTING);slot^=1;go(NS_STABLE);logev("committed");msg("Committed.");}else msg("1 boot left.");}
  else if(c=='f'&&go(NS_ROLLING_BACK)){go(NS_STABLE);logev("rollback");msg("Rolled back.");}else msg("Not available now.");}
}
void kmain(void){desktop();for(;;){char k=getkey();if(k>='1'&&k<='6'){open(k);
#ifdef HOST
 char b[81]={0};for(int i=0;i<80;i++)b[i]=(char)V[22*80+i];printf("%c: %.50s\n",k,b);
#endif
}}}
#ifdef HOST
int main(void){kmain();}
#endif
