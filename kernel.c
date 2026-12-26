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

/* Hash chain: FNV-1a detects accidental change only; it is not cryptographic. */
struct rec{u32 prev,hash;char ev[40];}; static struct rec L[64]; static int n;
static u32 fnv(u32 h,const char*s){for(;*s;s++)h=(h^(u8)*s)*16777619u;return h;}
static u32 rh(u32 p,const char*e){u32 h=2166136261u;for(int i=0;i<4;i++)h=(h^((p>>(8*i))&255))*16777619u;return fnv(h,e);}
static int logev(const char*e){if(n==64)return 0;L[n].prev=n?L[n-1].hash:0;int i=0;for(;e[i]&&i<39;i++)L[n].ev[i]=e[i];L[n].ev[i]=0;L[n].hash=rh(L[n].prev,L[n].ev);n++;return 1;}
static int verify(void){u32 p=0;for(int i=0;i<n;i++){if(L[i].prev!=p||L[i].hash!=rh(p,L[i].ev))return 0;p=L[i].hash;}return 1;}

static char code[70],fact[50]; static int pending,validated,slot,probation;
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
 else if(k=='6'){put(1,19,slot?"Active slot: B":"Active slot: A",0x1F);put(1,21,"u = update, h = healthy boot, f = failed boot",0x1F);char c=getkey();
  if(c=='u'&&!probation){slot^=1;probation=2;logev("update staged");msg("On probation: 2 boots.");}
  else if(c=='h'&&probation){probation--;logev("healthy boot");msg(probation?"1 boot left.":"Committed.");}
  else if(c=='f'&&probation){slot^=1;probation=0;logev("rollback");msg("Rolled back.");}else msg("Not available now.");}
}
void kmain(void){desktop();for(;;){char k=getkey();if(k>='1'&&k<='6'){open(k);
#ifdef HOST
 char b[81]={0};for(int i=0;i<80;i++)b[i]=(char)V[22*80+i];printf("%c: %.50s\n",k,b);
#endif
}}}
#ifdef HOST
int main(void){kmain();}
#endif
