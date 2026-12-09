#pragma once
#include <stdint.h>
#include <time.h>
namespace office_clock {
inline bool bcd(uint8_t raw, unsigned max, int& out) {
    if ((raw & 15)>9 || (raw>>4)>9) return false;
    out=(raw>>4)*10+(raw&15); return unsigned(out)<=max;
}
inline uint8_t pack(int n) { return uint8_t((n/10)*16+n%10); }
inline bool leap(int y) { return y%4==0 && (y%100!=0 || y%400==0); }
inline int days(int y,int m) {
    static const int lengths[]={31,28,31,30,31,30,31,31,30,31,30,31};
    return lengths[m-1]+(m==2 && leap(y));
}
// PCF8563 registers 0x02..0x08. Store UTC, never local wall time.
// Treat low-voltage flag and invalid BCD/calendar fields as invalid clock.
inline bool decode(const uint8_t r[7], int64_t& epoch) {
    int sec,min,h,day,month,y;
    if ((r[0]&0x80) || !bcd(r[0]&0x7f,59,sec) ||
        !bcd(r[1]&0x7f,59,min) || !bcd(r[2]&0x3f,23,h) ||
        !bcd(r[3]&0x3f,31,day) || !bcd(r[5]&0x1f,12,month) ||
        !bcd(r[6],99,y) || month<1 || day<1) return false;
    y+=2000;
    if (y<2026 || day>days(y,month)) return false;
    int64_t d=0;
    for(int i=1970;i<y;++i) d+=365+leap(i);
    for(int i=1;i<month;++i) d+=days(y,i);
    epoch=(d+day-1)*86400+h*3600+min*60+sec;
    return true;
}
inline bool encode(int64_t epoch,uint8_t r[7]) {
    if(epoch<1767225600LL || epoch>=4102444800LL) return false;
    int64_t d=epoch/86400; int sec=int(epoch%86400);
    int y=1970,m=1;
    const int weekday=int((d+4)%7);
    while(d>=365+leap(y)) { d-=365+leap(y); ++y; }
    while(d>=days(y,m)) { d-=days(y,m); ++m; }
    r[0]=pack(sec%60); r[1]=pack(sec/60%60); r[2]=pack(sec/3600);
    r[3]=pack(int(d)+1); r[4]=uint8_t(weekday); r[5]=pack(m);
    r[6]=pack(y-2000); return true;
}
}
