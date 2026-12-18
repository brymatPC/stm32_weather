#include "main.h"
#include "RealTimeClock.h"
#include "SimpleLogger.h"

#include <stdlib.h>

extern RTC_HandleTypeDef hrtc;

static void rtcToTm(RTC_TimeTypeDef *sTime, RTC_DateTypeDef *sDate, struct tm *timeinfo) {
    timeinfo->tm_sec  = sTime->Seconds;
    timeinfo->tm_min  = sTime->Minutes;
    timeinfo->tm_hour = sTime->Hours;
    timeinfo->tm_mday = sDate->Date;
    timeinfo->tm_mon  = sDate->Month - 1;
    timeinfo->tm_year = sDate->Year + 100;
    timeinfo->tm_isdst = -1; 
}

static void printDateTime(char *prefix, struct tm *time) {
    static char timeBuf[64];
    strftime(timeBuf, sizeof(timeBuf), "%Y%m%d %H:%M:%S", time);
    LOG_INFO("%s%s\r\n", prefix, timeBuf);
}

void printRtc(void) {
    RTC_TimeTypeDef sTime = {0};
    RTC_DateTypeDef sDate = {0};
    struct tm curTime = {0};
    HAL_RTC_GetTime(&hrtc, &sTime, RTC_FORMAT_BIN);
    HAL_RTC_GetDate(&hrtc, &sDate, RTC_FORMAT_BIN);
    rtcToTm(&sTime, &sDate, &curTime);
    printDateTime("RTC: ", &curTime);
}

void getRtc(char *buf, uint16_t maxLen) {
    RTC_TimeTypeDef sTime = {0};
    RTC_DateTypeDef sDate = {0};
    struct tm curTime = {0};
    HAL_RTC_GetTime(&hrtc, &sTime, RTC_FORMAT_BIN);
    HAL_RTC_GetDate(&hrtc, &sDate, RTC_FORMAT_BIN);
    rtcToTm(&sTime, &sDate, &curTime);
    strftime(buf, maxLen, "%FT%H:%M:%SZ", &curTime);
}

void updateRtcTime(struct tm *newTime) {
    RTC_TimeTypeDef sTime = {0};
    RTC_DateTypeDef sDate = {0};
    struct tm curTime = {0};
    HAL_RTC_GetTime(&hrtc, &sTime, RTC_FORMAT_BIN);
    HAL_RTC_GetDate(&hrtc, &sDate, RTC_FORMAT_BIN);

    rtcToTm(&sTime, &sDate, &curTime);

    time_t curTimeSec = mktime(&curTime);
    time_t newTimeSec = mktime(newTime);

    if(llabs(newTimeSec - curTimeSec) > 30) {
        LOG_INFO("SNTP time differs by more than 30 seconds, updating RTC\r\n");
        printDateTime("SNTP: ", &curTime);
        printDateTime("RTC:  ", newTime);
        sTime.Hours = newTime->tm_hour;
        sTime.Minutes = newTime->tm_min;
        sTime.Seconds = newTime->tm_sec;
        sTime.DayLightSaving = 0;
        sTime.StoreOperation = RTC_STOREOPERATION_RESET;
        if (HAL_RTC_SetTime(&hrtc, &sTime, RTC_FORMAT_BIN) != HAL_OK) {
            LOG_WARNING("Failed to set rtc time\r\n");
        }
        sDate.WeekDay = newTime->tm_wday;
        sDate.Month = newTime->tm_mon + 1;
        sDate.Date = newTime->tm_mday;
        sDate.Year = newTime->tm_year - 100;
        if (HAL_RTC_SetDate(&hrtc, &sDate, RTC_FORMAT_BIN) != HAL_OK) {
            LOG_WARNING("Failed to set rtc date\r\n");
        }
    } else {
        LOG_INFO("SNTP time matches RTC, not updating\r\n");
        LOG_INFO("SNTP: ", &curTime);
        LOG_INFO("RTC:  ", newTime);
    }
}

void updateRtcTimeSec(uint32_t sec) {
    time_t unix = sec;
    struct tm timeinfo = {0};
    gmtime_r(&unix, &timeinfo);
    updateRtcTime(&timeinfo);
}