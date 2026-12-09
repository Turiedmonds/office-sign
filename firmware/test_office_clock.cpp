#include "office_clock.h"
#include <cassert>
using namespace office_clock;
int main() {
 uint8_t r[7]; int64_t t=0;
 for(int64_t v=1767225600LL;v<4102444800LL;v+=1234567) {
   assert(encode(v,r)); assert(decode(r,t)); assert(v==t);
 }
 assert(encode(1835395200LL,r)); // leap-year coverage also in round trip
 r[0]|=0x80; assert(!decode(r,t));
 assert(encode(1767225600LL,r)); r[5]=0x13; assert(!decode(r,t));
 assert(encode(1767225600LL,r)); r[3]=0; assert(!decode(r,t));
 assert(!encode(4102444800LL,r));
}
