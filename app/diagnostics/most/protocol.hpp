#pragma once
#include "../readings.hpp"
#include "../link.hpp"

// Only the F80 dashboard channels. No caller-supplied ECU, DID, payload or command.
namespace most {
using namespace f80;
inline unsigned little16(const Byte* p){return p[0]|unsigned(p[1])<<8;}
inline unsigned little32(const Byte* p){return little16(p)|(little16(p+2)<<16);}
constexpr unsigned registryKey=0x06f0;
inline unsigned route(const Byte* p,unsigned len){
    if(!p||len<4)return 0;
    unsigned n=little32(p),address=0;
    if(n>(len-4)/4)return 0;
    for(unsigned i=0;i<n;++i){
        auto r=p+4+i*4;
        if(little16(r+2)!=registryKey)continue;
        unsigned a=little16(r);
        if(!a)continue;
        if(a==65535 || (address && address!=a))return 0;
        address=a;
    }
    return address;
}
inline bool roundedCelsius(int quarters,int& degrees){
    degrees=(quarters+(quarters<0?-2:2))/4;
    return degrees>=-40 && degrees<=150;
}
inline Spec spec(Id id){
    if(id==air)return Spec{18,0x580f,1};
    if((id>=charge && id<=mis6 && id!=gear) || id==dmeGear)return specs[id];
    return Spec{};
}
struct Request {unsigned words[12];};
static_assert(sizeof(Request)==48,"DSI request");
inline bool request(Id id,unsigned client,unsigned device,unsigned target,Request& out){
    Spec s=spec(id);
    if(!s.size||client==~0u||!device||device>=65535||!target||target>=65535)return false;
    out=Request{{client,0,1,0,target|(device<<16),0x0050f006,0,client,12,
        0x0131f063,0x0b0f|(unsigned(s.ecu)<<16),0x2203|(unsigned(s.key>>8)<<16)|(unsigned(s.key&255)<<24)}};
    return true;
}
enum Result {waiting,progress,valid,refused,unsupported,bad,failed,temporary};
inline Result decode(Id id,const Byte* p,unsigned len,int& value){
    Spec s=spec(id);
    if(!s.size||!p||len<5||word(p)!=0xf063)return waiting;
    if(p[2]==0x7f && p[3]==0x31)return p[4]==0x78?progress:refused;
    if(len<9||p[2]!=0x71||p[3]!=1||word(p+4)!=0x0f0b||p[6]!=s.ecu)return waiting;
    const unsigned size=word(p+7);
    if(size!=len-9)return failed;
    p+=9;
    if(size==3 && p[0]==0x7f && p[1]==0x22){
        // Temporary busy/conditions: invalidate this sample, leave the next
        // scheduled slot intact. No immediate retry or extra request.
        if(p[2]==0x21)return temporary;
        if(p[2]==0x21 || p[2]==0x22)return bad;
        return p[2]==0x78?progress:unsupported;
    }
    if(size<3||p[0]!=0x62||word(p+1)!=s.key)return waiting;
    if(size>5 || size!=s.size+3u)return bad;
    if(id==air||id==dmeGear){
        if(!p[3]||p[3]==255)return bad;
        int quarters=int(p[3])*3-192;
        return roundedCelsius(quarters,value)?valid:bad;
    }
    Byte record[7]={s.ecu,0xf4};
    for(unsigned i=0;i<size;++i)record[2+i]=p[i];
    if(parse(id,record,size+2,value)!=ok)return bad;
    if(id==baro && (value<12800 || value>28160))return bad;
    if(id==charge && (value<2560 || value>44800))return bad;
    return valid;
}
// One outstanding request. Ignore other events, never join partial replies across
// queries or devices. A split response must retain the same return tag.
struct Exchange {
    unsigned src,dst,tag;
    Id id;
    Byte bytes[64];
    unsigned used,segmentTag;
    Result accept(const Byte* p,unsigned length,int& value){
        if(!p||length<32||little32(p+4)!=2||little16(p+14)!=src||
           little16(p+12)!=dst||p[16]!=6||p[17]!=0xf0||little16(p+18)!=0x50||
           p[20]!=12)return waiting;
        unsigned n=little32(p+28),kind=little32(p+8),label=little32(p+24);
        if(label!=tag && label!=0 && label!=0xffffu){
            // F80 Classic returned label 4 on a complete DME read. This case
            // accepts only the positive reply for the single outstanding DID.
            if(label!=4 || kind!=0 || used || n!=length-32 || n!=12u+spec(id).size)
                return waiting;
            return decode(id,p+32,n,value)==valid?valid:waiting;
        }
        if(kind>=4 && kind<=9)return waiting;
        if(n>length-32||!n||n>sizeof(bytes))return failed;
        if(little32(p)==1 && kind>=19 && kind<=21){
            if(kind==19){
                if(used)return failed;
                segmentTag=label;
            }else if(!used||label!=segmentTag)return waiting;
            if(n>sizeof(bytes)-used)return failed;
            for(unsigned i=0;i<n;++i)bytes[used++]=p[32+i];
            if(kind!=21)return waiting;
            unsigned total=used;used=0;
            return decode(id,bytes,total,value);
        }
        return decode(id,p+32,n,value);
    }
};
// Same 18 slots. Keep pressure/flag spacing, bring both temperatures forward.
constexpr Id sequence[]={baro,charge,lube,angle,dmeGear,air,
                         mis1,charge,lube,angle,mis2,mis3,
                         mis4,charge,lube,angle,mis5,mis6};
struct Readings {
    unsigned eventAt;
    live::Frame data;
    int ambient,total;
    unsigned pressureAt,first,mask;
    void put(live::Channel c,int v,unsigned t){data.field[c]={v,t};}
    void update(Id id,bool good,int v,unsigned t){
        if(id==baro){ambient=v;pressureAt=good?t:0;}
        if(id==air)put(live::air,v,good?t:0);
        if(id==dmeGear)put(live::gear,v,good?t:0);
        if(id==angle){
            // Hold a sampled event only while new, valid observations continue.
            if(!live::fresh(t,data.field[live::timing].when,950))eventAt=0;
            if(!good || (v!=0 && v!=1)){eventAt=0;good=false;}
            else if(v==1)eventAt=t;
            v=live::fresh(t,eventAt,2000)?1:0;
            if(!v)eventAt=0;
            put(live::timing,v,good?t:0);++data.cycles;
        }
        if(id==charge||id==lube){
            bool fresh=good && live::fresh(t,pressureAt,3000);
            if(id==charge)put(live::boost,fresh?boost100(v,ambient):0,fresh?t:0);
            else put(live::oil,fresh?oil100(v,ambient):0,fresh?t:0);
        }
        if(id>=mis1 && id<=mis6){
            if(id==mis1){first=t;mask=0;total=0;}
            if(good){mask|=1u<<(id-mis1);total+=v;}
            else put(live::counts,0,0);
            if(id==mis6)put(live::counts,total,(mask==63 && live::fresh(t,first,3000))?t:0);
        }
    }
};
}
