#ifndef F80_LINK_HPP
#define F80_LINK_HPP
// Two small snapshots in volatile RAM. Only one producer per file, fixed schema.
#ifndef PANEL_HOST_TEST
extern "C" {
void* fopen(const char*,const char*);
unsigned fread(void*,unsigned,unsigned,void*);
unsigned fwrite(const void*,unsigned,unsigned,void*);
int fclose(void*);
int rename(const char*,const char*);
int unlink(const char*);
}
#endif
namespace live {
constexpr const char* demand="/fs/ram3/PerformancePanel-v3.want";
constexpr const char* requestTmp="/fs/ram3/PerformancePanel-v3.want.new";
constexpr const char* reply="/fs/ram3/PerformancePanel-v3.data";
constexpr const char* replyTmp="/fs/ram3/PerformancePanel-v3.data.new";
constexpr const char* reader="/var/opt/hmi/data/rw/Plugins/PerformancePanel/panel_values";
// A v3.4 angle frame (even 0 or 1) must never look like an event.
constexpr unsigned magic=0x35505046;
struct Request {unsigned version,token,when;};
enum Channel {gear,air,boost,oil,counts,timing,end};
struct Measure {int value;unsigned when;};
struct Frame {unsigned version,token,when,cycles;Measure field[end];};
static_assert(sizeof(Frame)==64 && sizeof(Request)==12,"wire layout");
inline bool fresh(unsigned now,unsigned when,unsigned age){return now && when && now-when<age;}
#ifndef PANEL_HOST_TEST
template<class T> bool load(const char* path,T& out){
    void* f=fopen(path,"rb");
    if(!f)return false;
    bool ok=fread(&out,sizeof(T),1,f)==1;
    return fclose(f)==0 && ok && out.version==magic;
}
template<class T> bool save(const char* path,const char* tmp,const T& data){
    void* f=fopen(tmp,"wb");
    if(!f)return false;
    bool ok=fwrite(&data,sizeof(T),1,f)==1;
    if(fclose(f)!=0 || !ok || rename(tmp,path)!=0){unlink(tmp);return false;}
    return true;
}
#endif
}
#endif
