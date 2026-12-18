#ifndef REAL_TIME_CLOCK_H_
#define REAL_TIME_CLOCK_H_

#include <time.h>

#ifdef __cplusplus
extern "C" {
#endif

void updateRtcTimeSec(uint32_t sec);
void updateRtcTime(struct tm *newTime);
void printRtc(void);
void getRtc(char *buf, uint16_t maxLen);

#ifdef __cplusplus
}
#endif

#endif // REAL_TIME_CLOCK_H_