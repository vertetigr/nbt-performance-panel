#ifndef PANEL_ISOLATED_HPP
#define PANEL_ISOLATED_HPP
// QNX 6.5 x86 spawn.h ABI prefix. Leave all unused scheduling/extension fields zero.
// See the launcher notes in docs/ENGINEERING.md.
namespace isolated {
struct Signals { unsigned bits[2]; };
struct alignas(8) Inherit {
    unsigned flags;
    int group;
    Signals mask,defaults;
    unsigned reserved[26];
};
static_assert(sizeof(Inherit)==128 && __builtin_offsetof(Inherit,mask)==8 &&
              __builtin_offsetof(Inherit,defaults)==16, "QNX spawn ABI");
constexpr unsigned groupFlag=1,maskFlag=2,defaultsFlag=4,noZombie=0x2000;
constexpr int newGroup=0,readWrite=2;
}
extern "C" {
int spawn(const char*,int,const int*,const isolated::Inherit*,char* const*,char* const*);
int sigemptyset(isolated::Signals*);
int sigfillset(isolated::Signals*);
int open(const char*,int,...);
int close(int);
int* __get_errno_ptr();
}
namespace live {
void trace(const char*,int);
// The command is fixed at build time. $1 is the installed reader, never shell text.
// A private directory doubles as a single-reader lock. A busy lock is never stolen.
// Keep the launcher alive to report the actual reader status, even on early exit.
static char script[]=R"panel(
umask 077
work=/fs/ram3/PerformancePanel-v31.run
log=/fs/ram3/PerformancePanel-v31.reader
mkdir -m 700 "$work" || { echo "lock busy or mkdir failed" >"$log.busy"; exit 20; })panel"
R"panel(
cleanup() {
    rm -f "$work/panel_values" || return 1
    listing=$(ls -1a "$work") || return 1
    for entry in $listing; do
        case "$entry" in
            .|..) ;;
            *) echo "unexpected file, keeping directory"; return 1 ;;
        esac
    done
    rm -R "$work" && echo "released"
}
trap 'cleanup' 0
)panel"
R"panel(exec >"$log" 2>&1 || exit 21
echo "stage copy"
cp "$1" "$work/panel_values" || { echo "copy failed"; exit 22; }
chmod 700 "$work/panel_values" || { echo "chmod failed"; exit 23; }
[ -f /fs/ram3/PerformancePanel-v3.want ] || { echo "focus lost"; exit 24; }
echo "stage reader"
"$work/panel_values"
result=$?
echo "reader exit $result"
exit "$result"
)panel";
inline bool launch(){
    isolated::Inherit policy={};
    policy.flags=isolated::groupFlag|isolated::maskFlag|isolated::defaultsFlag|isolated::noZombie;
    policy.group=isolated::newGroup;
    if(sigemptyset(&policy.mask)!=0 || sigfillset(&policy.defaults)!=0){
        trace("signals errno",*__get_errno_ptr());return false;
    }
    const int fd=open("/dev/null",isolated::readWrite);
    if(fd<0){trace("stdio errno",*__get_errno_ptr());return false;}
    const int streams[]={fd,fd,fd};
    char sh[]="/bin/sh",flag[]="-c",name[]="PerformancePanel";
    char paths[]="PATH=/bin:/usr/bin:/boot/bin:/sbin:/usr/sbin";
    char libs[]="LD_LIBRARY_PATH=/opt/sys/lib:/lib:/usr/lib:/boot/lib";
    char* args[]={sh,flag,script,name,const_cast<char*>(reader),nullptr};
    char* env[]={paths,libs,nullptr};
    const int pid=spawn(sh,3,streams,&policy,args,env);
    const int error=pid<0?*__get_errno_ptr():0;
    close(fd);
    if(pid<=0){trace("spawn errno",error);return false;}
    trace("launcher pid",pid);
    return true;
}
}
#endif
