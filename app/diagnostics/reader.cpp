// Use the head unit's internal MOST route. No external gateway address.
#define PANEL_DME_ONLY
#include "most/runtime.hpp"
extern "C" __attribute__((noreturn)) void _start(){
    alarm(5);
    live::Request request={};
    if(!live::load(live::demand,request) || !request.token)_exit(1);
    most::session=request.token;
    most::beforeRead(request.token);
    most::run(request.token);
}
