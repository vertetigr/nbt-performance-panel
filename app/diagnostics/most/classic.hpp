#pragma once
#include "protocol.hpp"
#include "../vehicle.hpp"
// Compatibility profile: myNBT-iD4-Apps 73d7643 (Classic x86 DSI 4.4).
// Only instantiated inside the isolated, short-lived reader. No HMI dependencies.
extern "C" {
void* dlopen(const char*,int);
void* dlsym(void*,const char*);
int pthread_create(unsigned*,const void*,void*(*)(void*),void*);
int pthread_mutex_init(void*,const void*);
int pthread_mutex_lock(void*);
int pthread_mutex_unlock(void*);
}
namespace most {
static_assert(sizeof(void*)==4 && sizeof(unsigned)==4,"Classic x86 only");
struct Api {
    void (*connection)(void*);
    int (*add)(void*,void*);
    void (*run)(void*);
    void (*client)(void*,const char*,const char*,int,int);
    void (*notify)(void*,unsigned);
    void (*stream)(void*,void*,void*,unsigned,unsigned,unsigned,const void*,const void*,int);
    void (*append)(void*,const int*);
    int (*send)(void*,int);
    void (*destroy)(void*);
    void** base;
    bool resolve(){
        void* lib=dlopen("/opt/sys/lib/libsys_dsi_colibry.so.3",2);
        if(!lib)return false;
#define DSI_BIND(field,name) field=reinterpret_cast<decltype(field)>(dlsym(lib,name));if(!field)return false
        DSI_BIND(connection,"_ZN14CDSIConnectionC1Ev");
        DSI_BIND(add,"_ZN14CDSIConnection3addER10CDSIClient");
        DSI_BIND(run,"_ZN14CDSIConnection5startEv");
        DSI_BIND(client,"_ZN10CDSIClientC1EPKcS1_ii");
        DSI_BIND(notify,"_ZN10CDSIClient15setNotificationEj");
        DSI_BIND(stream,"_ZN11CDSIOStreamC1ER11CDSIChannelR13CDSITCPSocketN3DSI11RequestTypeENS4_7CommandEjRK8SPartyIDS9_i");
        DSI_BIND(append,"_ZN11CDSIOStream5writeIiEEvRKT_");
        DSI_BIND(send,"_ZN11CDSIOStream4sendEi");
        DSI_BIND(destroy,"_ZN11CDSIOStreamD1Ev");
        DSI_BIND(base,"_ZTV10CDSIClient");
#undef DSI_BIND
        return true;
    }
};
static Api api;
#ifndef PANEL_DSI_CHECK
struct Session {
    alignas(16) Byte connection[1024],client[1024],mutex[64];
    void* methods[10];
    unsigned address,device,handle;
    bool attached,registered,ready,lost,inFlight,seenComm;
    Exchange exchange;
    int number;
    Result result;
};
static Session s;
struct Lock {
    Lock(){if(pthread_mutex_lock(s.mutex))_exit(41);}
    ~Lock(){if(pthread_mutex_unlock(s.mutex))_exit(41);}
};
// The only DSI calls are registering this client, subscribing to its diagnostic
// service and submitting a fixed read. No blocking library call while locked.
inline void sendWords(unsigned event,const unsigned* words,unsigned count){
    alignas(16) Byte stream[512]={};
    auto c=s.client;
    api.stream(stream,c+0x130,c+0x138,0x100,7,event,c+0x110,c+0x118,0);
    for(unsigned i=0;i<count;i++){
        int w=int(words[i]);
        api.append(stream,&w);
    }
    api.send(stream,-1);
    api.destroy(stream);
}
static void attach(void* client){
    if(client!=s.client)return;
    {Lock g;if(s.lost||s.attached)return;s.attached=true;}
    constexpr char name[]="F80_PANEL";
    unsigned registration[4]={sizeof name};
    for(unsigned i=0;i<sizeof name;i++)registration[1+i/4]|=unsigned(name[i])<<(8*(i%4));
    sendWords(15,registration,4);
    const unsigned events[]={0xc0000002u,0xc0000003u,0xc0000001u,
        0x80000001u,0x80000002u,0x80000003u,0x80000004u,0x80000005u,0x80000006u,0x80000007u};
    for(unsigned event:events)api.notify(client,event);
}
static void detach(void* client){
    if(client==s.client){Lock g;s.lost=true;}
}
static void onEvent(void* client,void* stream){
    if(client!=s.client||!stream)return;
    const auto b=static_cast<const Byte*>(stream);
    const unsigned id=little32(b+0x48),len=little32(b+8);
    const auto data=reinterpret_cast<const Byte*>(little32(b+16));
    if(!data||len>65536)return;
    unsigned registration[3]={};
    {
        Lock g;
        if(!s.attached||s.lost)return;
        switch(id){
            case 0x80000000u:{
                if(len<6){s.lost=true;return;}
                unsigned h=little32(data),d=little16(data+4);
                if(h==~0u||!d||d==65535){s.lost=true;return;}
                if(s.registered){if(s.handle!=h||d!=s.device)s.lost=true;return;}
                s.handle=h;s.device=d;s.registered=true;
                registration[0]=h;registration[1]=1;registration[2]=registryKey;
                break;
            }
            case 0xc0000000u:
                if(len>=4 && little32(data)==2)s.seenComm=true;
                else if(s.seenComm)s.lost=true;
                return;
            case 0xc0000001u:{
                unsigned target=route(data,len);
                if(s.address && s.address!=target)s.lost=true;
                s.address=target;
                return;
            }
            case 0x80000001u:{
                if(!s.inFlight)return;
                Result result=s.exchange.accept(data,len,s.number);
                if(result!=waiting)s.result=result;
                if(result!=waiting && result!=progress)s.inFlight=false;
                return;
            }
            default:return;
        }
    }
    api.notify(client,0xc0000000u);
    sendWords(1,registration,3);
    {Lock g;s.ready=true;}
}
static void* dispatch(void*){
    api.run(s.connection);
    Lock g;s.lost=true;return nullptr;
}
inline bool start(){
    if(!api.resolve()||pthread_mutex_init(s.mutex,nullptr))return false;
    api.connection(s.connection);
    api.client(s.client,"DSYSMOSTServer","MOSTSubSystemIntel",4,4);
    // Client-owned callback table. Never modify library tables or other clients.
    auto object=reinterpret_cast<void***>(s.client);
    if(*object!=api.base+2)return false;
    for(unsigned i=0;i<10;++i)s.methods[i]=api.base[i];
    s.methods[2+3]=reinterpret_cast<void*>(&attach);
    s.methods[2+4]=reinterpret_cast<void*>(&detach);
    s.methods[2+7]=reinterpret_cast<void*>(&onEvent);
    *object=s.methods+2;
    api.add(s.connection,s.client);
    unsigned thread=0;
    return pthread_create(&thread,nullptr,dispatch,nullptr)==0;
}
inline Result ready(){
    Lock g;
    if(s.lost)return failed;
    return s.ready&&s.address?valid:waiting;
}
inline bool submit(Id id){
    Request req={};
    {
        Lock g;
        if(s.lost || !s.ready || s.inFlight ||
           !request(id,s.handle,s.device,s.address,req))return false;
        s.exchange=Exchange{};
        s.exchange.id=id;s.exchange.dst=s.device;s.exchange.src=s.address;s.exchange.tag=s.handle;
        s.inFlight=true;s.result=waiting;s.number=0;
    }
    sendWords(2,req.words,12);
    return true;
}
inline Result response(int& v){
    Lock g;
    if(s.lost)return failed;
    if(s.result==valid)v=s.number;
    return s.result;
}
#endif
}
