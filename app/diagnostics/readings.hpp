#ifndef NBT_F80_READINGS_HPP
#define NBT_F80_READINGS_HPP
// F80 instrument channels. Only current values (01) and read data (22).
namespace f80 {
using Byte=unsigned char;
enum Id {speed,rpm,air,charge,baro,lube,gear,angle,mis1,mis2,mis3,mis4,mis5,mis6,dmeGear,channels};
struct Spec { Byte ecu; unsigned short key; Byte size; };
constexpr Spec specs[channels]={
    {18,0x0d,1},{18,0x0c,2},{18,0x0f,1},{18,0x4205,2},{18,0x4201,2},{18,0x4436,2},
#ifdef PANEL_DME_ONLY
    {0,0,0},
#else
    {24,0xde31,38},
#endif
    {18,0x4a36,1}, // reuse the angle slot, never issue both requests
    {18,0x4b23,2},{18,0x4b24,2},{18,0x4b25,2},
    {18,0x4b30,2},{18,0x4b31,2},{18,0x4b32,2},{18,0x4650,1}
};
inline unsigned pack(Id id,Byte (&out)[11]){
    if(id>=channels)return 0;
#ifdef PANEL_DME_ONLY
    if(id==gear || specs[id].ecu!=18)return 0;
#endif
    Spec q=specs[id];
    bool obd=q.key<=255;
    out[0]=out[1]=out[2]=out[4]=0;out[3]=obd?4:5;out[5]=1;
    out[6]=0xf4;out[7]=q.ecu;out[8]=obd?1:0x22;
    if(!obd)out[9]=q.key>>8;
    out[obd?9:10]=q.key&255;
    return obd?10:11;
}
inline unsigned word(const Byte* p){return (unsigned(p[0])<<8)|p[1];}
inline int signedWord(const Byte* p){int n=word(p);return n<32768?n:n-65536;}
enum Status {invalid=-1,ignore,ok,denied};
inline Status parse(Id id,const Byte* b,unsigned len,int& value) {
    if(id>=channels || len<2)return invalid;
#ifdef PANEL_DME_ONLY
    if(id==gear || specs[id].ecu!=18)return invalid;
#endif
    Spec q=specs[id];
    if(b[0]!=q.ecu||b[1]!=0xf4)return ignore;
    const bool obd=q.key<=255;
    if(len==5 && b[2]==0x7f && b[3]==(obd?1:0x22))return b[4]==0x78?ignore:denied;
    const unsigned start=obd?4:5;
    if(len!=start+q.size || b[2]!=(obd?0x41:0x62) || (obd?unsigned(b[3]):word(b+3))!=q.key)return invalid;
    const Byte* p=b+start;
    unsigned raw=q.size==1?p[0]:word(p);
    if(id==gear){
        int n=signedWord(p+20);
        if(n<=-48||n>180)return invalid;
        value=n;
    }else if(id==speed){value=int(raw);}
    else if(id==dmeGear){if(raw==0||raw==255)return invalid;value=int(raw)*3-192;}
    else if(id==air){if(raw==255)return invalid;value=int(raw)-40;}
    else if(id==angle){
        if(raw>1)return invalid;
        value=int(raw);
    }else{
        if(raw==65535||(!raw&&(id==charge||id==baro||id==lube)))return invalid;
        value=int(raw);
    }
    return ok;
}
// Relative pressures in hundredths of a bar, integer arithmetic.
inline int relative(int scaled){return (scaled+(scaled<0?-1280:1280))/2560;}
inline int boost100(int chargeRaw,int ambientRaw){return relative(chargeRaw*20-ambientRaw*10);}
inline int oil100(int oilRaw,int ambientRaw){return relative(oilRaw*256-ambientRaw*10);}
}
#endif
