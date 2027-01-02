#pragma once
// The lanes before a turn as a picture for the driver display (under.h). It wants a PNG, so one is made here: white arrows, the ways to take in
// full, all others faint. What stays the same as in the row above or as the point before is written once, all else as it is: some kilobytes.
#include "lane-arrows.h"
namespace lanes {
using U=unsigned; using u8=unsigned char;
enum : U { Most=8, Side=48, Step=52, Faint=6 };          // 417 x 48 is the largest the display takes here. Faint: of 17
struct Lane { u8 all,lit; };                              // where it leads, and where to take it: bit 0 ahead, then clockwise by 45 degrees
static bool left;                                         // they drive on the left here: one turns back over the right
static u8 way(U angle) {
    const int a=(short)angle;
    return a<-360 || a>360 ? 0 : (u8)(1u<<((U)(a+720+22)/45&7));
}
static u8 raw[(Most*Step*4+1)*Side],file[24576];
static U size,bits,held; static bool full;
static void byte(U v) { if(size<sizeof file) file[size++]=(u8)v; else full=true; }
static void word(U v) { for(int i=24;i>=0;i-=8) byte(v>>i); }
static void low(U v,U n) { held|=v<<bits; bits+=n; while(bits>=8) { byte(held&255); held>>=8; bits-=8; } }
static void code(U v,U n) { U r=0; for(U i=0;i<n;i++) r|=(v>>i&1)<<(n-1-i); low(r,n); }      // these begin with their highest bit
static void symbol(U v) { if(v<144) code(0x30+v,8); else if(v<256) code(0x190+v-144,9); else if(v<280) code(v-256,7); else code(0xc0+v-280,8); }
static void again(U n,U back) {
    U k=0,more=0,base=3;                                  // the lengths: eight by one, then always four of the same width, 258 by itself
    if(n==258) symbol(285); else { for(;;k++) { more=k<8 ? 0 : k/4-1; if(n<base+(1u<<more)) break; base+=1u<<more; } symbol(257+k); low(n-base,more); }
    for(k=0,base=1;;k++) { more=k<4 ? 0 : k/2-1; if(back<base+(1u<<more)) break; base+=1u<<more; }
    code(k,5); low(back-base,more);
}
static U crc(const u8 *p,U n) { U c=~0u; while(n--) { c^=*p++; for(int i=0;i<8;i++) c=c>>1^(c&1 ? 0xedb88320u : 0u); } return ~c; }
static U begin(const char *name) { word(0); const U at=size; for(int i=0;i<4;i++) byte((U)name[i]); return at; }
static void end(U at) { if(full) return; const U n=size-at-4; for(int i=0;i<4;i++) file[at-4+i]=(u8)(n>>(24-8*i)); word(crc(file+at,n+4)); }
static U picture(const Lane *lane,U many,const u8 *&at) {
    if(!many || many>Most) return 0;
    const U wide=many*Step,row=wide*4+1,all=row*Side;
    memset(raw,0,all);
    for(U i=0;i<many;i++) for(U y=0;y<Side;y++) for(U x=0;x<Side;x++) {
        U v=0;
        for(U d=0;d<8;d++) if(lane[i].all>>d&1) {
            const bool mirror=d>4 || (d==4 && left); const u8 *m=LaneArrows[mirror ? 8-d : d]; const U k=y*Side+(mirror ? Side-1-x : x);
            const U a=(k&1 ? m[k/2]&15u : (U)(m[k/2]>>4))*(lane[i].lit>>d&1 ? 17u : (U)Faint);
            if(a>v) v=a;
        }
        u8 *p=raw+y*row+1+(i*Step+2+x)*4;
        if(v) { p[0]=p[1]=p[2]=255; p[3]=(u8)v; }
    }
    size=bits=held=0; full=false;
    static const u8 sign[]={137,80,78,71,13,10,26,10};
    for(u8 b:sign) byte(b);
    U from=begin("IHDR"); word(wide); word(Side); byte(8); byte(6); byte(0); byte(0); byte(0); end(from);
    from=begin("IDAT"); byte(0x78); byte(1); low(3,3);     // one block, the last, with the codes that need no table
    for(U i=0;i<all;) {
        U best=0,back=0; const U backs[]={4,row};
        for(U d:backs) { U n=0; if(i>=d) while(n<258 && i+n<all && raw[i+n]==raw[i+n-d]) ++n; if(n>best) { best=n; back=d; } }
        if(best>=3) { again(best,back); i+=best; } else symbol(raw[i++]);
    }
    symbol(256); if(bits) low(0,8-bits);
    U a=1,b=0; for(U i=0;i<all;i++) { a+=raw[i]; if(a>=65521) a-=65521; b+=a; if(b>=65521) b-=65521; }
    word(b<<16|a); end(from);
    end(begin("IEND"));
    at=file;
    return full ? 0 : size;
}
}
