#pragma once
// One writer under the existing reader lock. Only timing and status codes,
// never vehicle values. Journal failure must not stop the panel.
namespace most {
enum Event { online=1, pauseUi, resumeUi, expiredUi, delayed, rejected, timeout, lostLink, switchLink };
struct Entry { unsigned ms,session,kind,did,elapsed,mask; };
struct History { unsigned version,format,total; Entry entries[16]; };
static_assert(sizeof(History)==396,"v34 history format");
static unsigned session,mask;
inline void note(Event kind,unsigned did=0,unsigned elapsed=0){
    constexpr char path[]="/fs/ram3/PerformancePanel-v34.events";
    constexpr char tmp[]="/fs/ram3/PerformancePanel-v34.events.new";
    constexpr unsigned format=0x34335050;
    History h={};
    if(!live::load(path,h)||h.format!=format){
        h=History{};
        h.version=live::magic;
        h.format=format;
    }
    h.entries[h.total++%16]={now(),session,kind,did,elapsed,mask};
    live::save(path,tmp,h);
}
}
