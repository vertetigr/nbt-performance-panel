// Fixed, one-pass parked trial. No HSFZ and no interaction with the live panel files.
#define PANEL_DME_ONLY
#define PANEL_MOST_TRIAL
#include "most/runtime.hpp"
extern "C" __attribute__((noreturn)) void _start(){
    alarm(12);
    most::run(1);
}
