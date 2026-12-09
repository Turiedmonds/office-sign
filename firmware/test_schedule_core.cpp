#include "schedule_core.h"
#include <cassert>
using namespace office_schedule;
int main() {
    const int64_t t = MIN_TIME + 86400;
    Schedule s{};
    s.enabled=true; s.revision=1; s.valid_from=t; s.valid_until=t+5*86400;
    s.initial_mode=Awake; s.initial_image=1; s.count=3;
    s.events[0]={t+9*3600,Sleep,2};
    s.events[1]={t+24*3600,Awake,1};
    s.events[2]={t+33*3600,Sleep,2};
    assert(valid(s));
    assert(decide(s,t,true).mode==Awake);
    assert(decide(s,t+9*3600-1,true).mode==Awake);
    assert(decide(s,t+9*3600,true).mode==Sleep);
    assert(decide(s,t+24*3600,true).mode==Awake);
    assert(decide(s,t+33*3600,true).next_at==s.valid_until);
    assert(decide(s,t+33*3600,true,t+34*3600).overridden);
    assert(decide(s,t+34*3600,true,t+34*3600).mode==Sleep);
    assert(!decide(s,t,false).valid);
    assert(!decide(s,s.valid_until,true).valid);
    assert(decide(s,s.valid_until,true).mode==Awake);
    assert(!decide(s,t-1,true).valid);
    s.enabled=false; assert(decide(s,t+33*3600,true).mode==Awake);
    s.enabled=true; s.events[1].at=s.events[0].at; assert(!valid(s));
    s.count=MAX_EVENTS+1; assert(!valid(s));
}
