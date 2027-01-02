#pragma once
// Binary property lists: what a CarPlay session speaks. Reading looks into the received
// bytes and trusts none of them; writing gathers nodes in a fixed room.
namespace plist {
using Byte=unsigned char;
using Big=unsigned long long;
static unsigned length(const char *s) { unsigned n=0; while(s[n]) n++; return n; }
struct Ref { unsigned at; };                              // 0: there is nothing
class Reader {
    const Byte *d=0; unsigned size=0,table=0,offsetSize=0,refSize=0,count=0,root_=0;
    Big be(unsigned at,unsigned n) const { Big v=0; for(unsigned i=0;i<n && at+i<size;i++) v=v<<8|d[at+i]; return v; }
    Ref object(Big i) const {
        if(i>=count) return {0};
        const Big at=be(table+(unsigned)i*offsetSize,offsetSize);
        return at>=8 && at<table ? Ref{(unsigned)at} : Ref{0};
    }
    // The number of things and where they begin
    bool body(Ref r,unsigned kind,unsigned &n,unsigned &at) const {
        if(!r.at || d[r.at]>>4!=kind) return false;
        n=d[r.at]&15; at=r.at+1;
        if(n==15) {
            if(at>=table || d[at]>>4!=1 || (d[at]&15)>3) return false;
            const unsigned w=1u<<(d[at]&15);
            const Big v=be(at+1,w);
            if(v>size) return false;
            n=(unsigned)v; at+=1+w;
        }
        const unsigned each=kind==0xd ? 2*refSize : kind==0xa ? refSize : kind==6 ? 2 : 1;
        return at<=table && n<=(table-at)/each;
    }
public:
    bool open(const Byte *data,unsigned n) {
        d=0;
        if(n<40 || memcmp(data,"bplist00",8)) return false;
        d=data; size=n;
        offsetSize=d[n-26]; refSize=d[n-25];
        const Big c=be(n-24,8),r=be(n-16,8),t=be(n-8,8);
        if(!offsetSize || offsetSize>8 || !refSize || refSize>8 || !c || c>n || r>=c || t<8 || t>n-32 || c>(n-32-t)/offsetSize) { d=0; return false; }
        count=(unsigned)c; root_=(unsigned)r; table=(unsigned)t;
        return true;
    }
    Ref root() const { return d ? object(root_) : Ref{0}; }
    unsigned items(Ref r) const { unsigned n,at; return body(r,0xa,n,at) ? n : 0; }
    Ref item(Ref r,unsigned i) const { unsigned n,at; return body(r,0xa,n,at) && i<n ? object(be(at+i*refSize,refSize)) : Ref{0}; }
    bool is(Ref r,const char *text) const {
        unsigned n,at;
        return body(r,5,n,at) && n==length(text) && !memcmp(d+at,text,n);
    }
    Ref get(Ref r,const char *key) const {
        unsigned n,at;
        if(!body(r,0xd,n,at)) return {0};
        for(unsigned i=0;i<n;i++) if(is(object(be(at+i*refSize,refSize)),key)) return object(be(at+(n+i)*refSize,refSize));
        return {0};
    }
    bool number(Ref r,Big &v) const {
        if(!r.at || d[r.at]>>4!=1 || (d[r.at]&15)>4) return false;
        const unsigned w=1u<<(d[r.at]&15);
        if(r.at+1+w>table) return false;
        v=be(r.at+1,w);                                  // of 16 bytes the last eight stay
        return true;
    }
    unsigned small(Ref r) const { Big v=0; return number(r,v) && v<=0xffffffffu ? (unsigned)v : 0; }
    // A number with a sign or a fraction, cut to a whole one; none: it is not there, or beyond a million
    int whole(Ref r,int none) const {
        Big v=0;
        if(r.at && d[r.at]>>4==2) {
            const unsigned w=1u<<(d[r.at]&15);
            if((w!=4 && w!=8) || r.at+1+w>table) return none;
            v=be(r.at+1,w);
            double x; if(w==8) memcpy(&x,&v,8); else { float f; const unsigned u=(unsigned)v; memcpy(&f,&u,4); x=f; }
            return x>-1e6 && x<1e6 ? (int)x : none;
        }
        if(!number(r,v)) return none;
        const long long n=(long long)v;
        return n>-1000000 && n<1000000 ? (int)n : none;
    }
    const Byte *data(Ref r,unsigned &n) const { unsigned at; return body(r,4,n,at) ? d+at : 0; }
    bool truth(Ref r) const { Big v=0; return r.at && (d[r.at]==9 || (number(r,v) && v)); }
    // Plain text only, cut to the room
    bool text(Ref r,char *to,unsigned room) const {
        unsigned n,at,i=0;
        to[0]=0;
        if(!body(r,5,n,at)) return false;
        for(;i<n && i+1<room;i++) to[i]=(char)d[at+i];
        to[i]=0;
        return true;
    }
};
struct Node { Byte kind; Big value; const void *data; unsigned size; Node *child,*last,*next; const char *key; };
class Writer {
    enum { Room=640 };
    Node pool[Room]; unsigned used=0;
    Byte *out=0; unsigned at=0,limit=0;
    unsigned offsets[2*Room],objects=0,refSize=1;
    bool full=false;
    Node *make(Byte kind) {
        if(used==Room) { full=true; return &pool[Room-1]; }
        Node *n=&pool[used++]; memset(n,0,sizeof *n); n->kind=kind; return n;
    }
    void byte(unsigned v) { if(at<limit) out[at++]=(Byte)v; else full=true; }
    void be(Big v,unsigned n) { while(n--) byte((unsigned)(v>>(8*n))&255); }
    void whole(Big v) { const unsigned w=v>0xffffffffu?3:v>0xffff?2:v>0xff?1:0; byte(0x10|w); be(v,1u<<w); }
    void head(unsigned kind,unsigned n) { if(n<15) byte(kind<<4|n); else { byte(kind<<4|15); whole(n); } }
    static unsigned total(const Node *n) { unsigned c=1; for(const Node *k=n->child;k;k=k->next) c+=total(k)+(k->key?1:0); return c; }
    void string(const char *s) { offsets[objects++]=at; const unsigned n=length(s); head(5,n); for(unsigned i=0;i<n;i++) byte((Byte)s[i]); }
    // Every object gets the next number; a container is followed by its keys and then by its things.
    void write(const Node *n) {
        offsets[objects++]=at;
        if(n->kind==0xd || n->kind==0xa) {
            unsigned items=0;
            for(const Node *k=n->child;k;k=k->next) items++;
            head(n->kind,items);
            unsigned id=objects;
            if(n->kind==0xd) { for(unsigned i=0;i<items;i++) be(id+i,refSize); id+=items; }
            for(const Node *k=n->child;k;k=k->next) { be(id,refSize); id+=total(k); }
            if(n->kind==0xd) for(const Node *k=n->child;k;k=k->next) string(k->key);
            for(const Node *k=n->child;k;k=k->next) write(k);
        } else if(n->kind==1) whole(n->value);
        else if(n->kind==2) { byte(0x23); be(n->value,8); }
        else if(n->kind==0) byte(n->value?9:8);
        else { head(n->kind,n->size); for(unsigned i=0;i<n->size;i++) byte(((const Byte*)n->data)[i]); }
    }
public:
    void clear() { used=0; full=false; }
    Node *dict() { return make(0xd); }
    Node *array() { return make(0xa); }
    Node *number(Big v) { Node *n=make(1); n->value=v; return n; }
    Node *minusOne() { Node *n=make(2); n->value=0xbff0000000000000ull; return n; }
    Node *truth(bool v) { Node *n=make(0); n->value=v; return n; }
    Node *text(const char *s) { Node *n=make(5); n->data=s; n->size=length(s); return n; }
    Node *data(const void *p,unsigned size) { Node *n=make(4); n->data=p; n->size=size; return n; }
    Node *add(Node *to,Node *n) { if(full) return n; if(to->last) to->last->next=n; else to->child=n; to->last=n; return n; }
    Node *set(Node *to,const char *key,Node *n) { n->key=key; return add(to,n); }
    Node *set(Node *to,const char *key,unsigned v) { return set(to,key,number(v)); }
    Node *set(Node *to,const char *key,const char *v) { return set(to,key,text(v)); }
    // 0: it does not fit
    unsigned finish(const Node *root,Byte *to,unsigned room) {
        out=to; limit=room; at=0; objects=0;
        const unsigned count=total(root);
        if(full || count>2*Room) return 0;
        refSize=count>255 ? 2 : 1;
        for(const char *c="bplist00";*c;c++) byte((Byte)*c);
        write(root);
        const unsigned table=at;
        for(unsigned i=0;i<objects;i++) be(offsets[i],4);
        be(0,6); byte(4); byte(refSize); be(count,8); be(0,8); be(table,8);
        return full || objects!=count ? 0 : at;
    }
};
}
