#include "YRShellSTM.h"
#include "S2LPInterface.h"
#include "Ethernet.h"
#include "RealTimeClock.h"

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