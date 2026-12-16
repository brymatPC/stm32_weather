#include "YRShellSTM.h"
#include "S2LPInterface.h"
#include "Ethernet.h"

extern RTC_HandleTypeDef hrtc;

static const FunctionEntry yrStmShellExtensionFunctions[] = {
    { SE_CC_hardReset,             "hardReset" },

    { SE_CC_printRtc,              "prtc"},

    { SE_CC_radioInit,             "rinit" },
    { SE_CC_radioStart,            "rstart" },
};

static FunctionDictionary dictionaryExtensionFunction( yrStmShellExtensionFunctions, YRSHELL_DICTIONARY_EXTENSION_FUNCTION );

CompiledDictionary compiledExtensionDictionary( NULL, 0xFFFF , 0x0000 , YRSHELL_DICTIONARY_EXTENSION_COMPILED);

YRShellSTM::YRShellSTM() :
    m_initialized(false),
    m_s2lpInterface(nullptr)
{
  
}

YRShellSTM::~YRShellSTM() {
}

void YRShellSTM::init() {
    YRShellBase::init();
    m_dictionaryList[ YRSHELL_DICTIONARY_EXTENSION_COMPILED_INDEX] = &compiledExtensionDictionary;
    m_dictionaryList[ YRSHELL_DICTIONARY_EXTENSION_FUNCTION_INDEX] = &dictionaryExtensionFunction;
    m_initialized = true;
}

void YRShellSTM::slice() {
    YRShellBase::slice();
}

void rtcToTm2(RTC_TimeTypeDef *sTime, RTC_DateTypeDef *sDate, struct tm *timeinfo) {
    timeinfo->tm_sec  = sTime->Seconds;
    timeinfo->tm_min  = sTime->Minutes;
    timeinfo->tm_hour = sTime->Hours;
    timeinfo->tm_mday = sDate->Date;
    timeinfo->tm_mon  = sDate->Month - 1;
    timeinfo->tm_year = sDate->Year + 100;
    timeinfo->tm_isdst = -1; 
}

void YRShellSTM::printRtc() {
    static char timeBuf[64];
    RTC_TimeTypeDef sTime = {0};
    RTC_DateTypeDef sDate = {0};
    struct tm curTime = {0};
    HAL_RTC_GetTime(&hrtc, &sTime, RTC_FORMAT_BIN);
    HAL_RTC_GetDate(&hrtc, &sDate, RTC_FORMAT_BIN);
    rtcToTm2(&sTime, &sDate, &curTime);
    strftime(timeBuf, sizeof(timeBuf), "%Y%m%d %H:%M:%S", &curTime);
    printf("RTC: %s\r\n", timeBuf);

}

void YRShellSTM::executeFunction( uint16_t n) {
    if( n <= SE_CC_first || n >= SE_CC_last) {
        YRShellBase::executeFunction(n);
    } else {
        switch( n) {
        case SE_CC_hardReset:
            // TODO: Implement
            break;
        case SE_CC_printRtc:
            printRtc();
            break;
        case SE_CC_radioInit:
            if(m_s2lpInterface) {
                m_s2lpInterface->initRadio();
            }
            break;
        case SE_CC_radioStart:
            if(m_s2lpInterface) {
                m_s2lpInterface->start();
            }
            break;
        default:
            shellERROR(__FILE__, __LINE__);
            break;
        }
    }
}