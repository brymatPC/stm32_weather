#include "AppInterface.h"
#include "PacketDecoder.h"
#include "YRShellSTM.h"
#include "S2LPInterface.h"
#include "MultiplexerQ.h"
#include "Ethernet.h"

#include <utility/BufferedSerial.h>
#include <utility/DebugLog.h>


#include "main.h"

#define LOCAL_LOG_BUFFER_SIZE 8192

YRShellSTM m_shell;
MultiplexerQ serialMux;
MultiplexerQ ethernetMux;
Ethernet m_ethernet;
PacketDecoder m_packetDecoder;
S2LPInterface m_radio;

CircularQ<char, LOCAL_LOG_BUFFER_SIZE> m_logQ;
CircularQ<char, LOCAL_LOG_BUFFER_SIZE> m_ethLogQ;
DebugLog dlog;


extern RTC_HandleTypeDef hrtc;

int logChar(char c) {
    m_logQ.put(c);
    m_ethLogQ.put(c);
    return c;
}


void initializeApp() {
    BSerial3.begin(115200);
    BSerial3.init(*serialMux.getInQ(), *serialMux.getOutQ());

    serialMux.init();
    serialMux.set(0, nullptr, &m_logQ);
    //serialMux.set(1, &m_shell.getInq(), &m_shell.getOutq());
    ethernetMux.init();
    ethernetMux.set(0, nullptr, &m_ethLogQ);
    ethernetMux.set(1, &m_shell.getInq(), &m_shell.getOutq());
    m_shell.init();
    m_shell.setS2LPInterface(&m_radio);
    m_ethernet.init(ethernetMux.getInQ(), ethernetMux.getOutQ());
    m_packetDecoder.init();
    m_radio.init();

}

void updateApp() {
    Sliceable::sliceAll();
}

void rtcToTm(RTC_TimeTypeDef *sTime, RTC_DateTypeDef *sDate, struct tm *timeinfo) {
    timeinfo->tm_sec  = sTime->Seconds;
    timeinfo->tm_min  = sTime->Minutes;
    timeinfo->tm_hour = sTime->Hours;
    timeinfo->tm_mday = sDate->Date;
    timeinfo->tm_mon  = sDate->Month - 1;
    timeinfo->tm_year = sDate->Year + 100;
    timeinfo->tm_isdst = -1; 
}

void updateRtcTime(struct tm *newTime) {
    static char curTimeBuf[64];
    static char newTimeBuf[64];
    RTC_TimeTypeDef sTime = {0};
    RTC_DateTypeDef sDate = {0};
    struct tm curTime = {0};
    HAL_RTC_GetTime(&hrtc, &sTime, RTC_FORMAT_BIN);
    HAL_RTC_GetDate(&hrtc, &sDate, RTC_FORMAT_BIN);

    rtcToTm(&sTime, &sDate, &curTime);

    time_t curTimeSec = mktime(&curTime);
    time_t newTimeSec = mktime(newTime);

    if(abs(newTimeSec - curTimeSec) > 30) {
        printf("SNTP time differs by more than 30 seconds, updating RTC\r\n");
        strftime(curTimeBuf, sizeof(curTimeBuf), "%Y%m%d %H:%M:%S", &curTime);
        strftime(newTimeBuf, sizeof(newTimeBuf), "%Y%m%d %H:%M:%S", newTime);
        printf("SNTP: %s, RTC: %s\r\n", newTimeBuf, curTimeBuf);
        sTime.Hours = newTime->tm_hour;
        sTime.Minutes = newTime->tm_min;
        sTime.Seconds = newTime->tm_sec;
        sTime.DayLightSaving = 0;
        sTime.StoreOperation = RTC_STOREOPERATION_RESET;
        if (HAL_RTC_SetTime(&hrtc, &sTime, RTC_FORMAT_BIN) != HAL_OK) {
            printf("Failed to set rtc time\r\n");
        }
        sDate.WeekDay = newTime->tm_wday;
        sDate.Month = newTime->tm_mon + 1;
        sDate.Date = newTime->tm_mday;
        sDate.Year = newTime->tm_year - 100;
        if (HAL_RTC_SetDate(&hrtc, &sDate, RTC_FORMAT_BIN) != HAL_OK) {
            printf("Failed to set rtc date\r\n");
        }
    } else {
        printf("SNTP time matches RTC, not updating\r\n");
        strftime(curTimeBuf, sizeof(curTimeBuf), "%Y%m%d %H:%M:%S", &curTime);
        strftime(newTimeBuf, sizeof(newTimeBuf), "%Y%m%d %H:%M:%S", newTime);
        printf("SNTP: %s, RTC: %s\r\n", newTimeBuf, curTimeBuf);
    }
}

// This callback gets triggered if the LWIP SNTP stack is initialized 
void sntp_time_callback(uint32_t sec) {
    time_t unix = sec;
    struct tm timeinfo = {0};
    gmtime_r(&unix, &timeinfo); // Converts unix time to human format. Unix must be global
    updateRtcTime(&timeinfo);
}