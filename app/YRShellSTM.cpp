#include "YRShellSTM.h"
#include "S2LPInterface.h"
#include "PacketDecoder.h"
#include "Ethernet.h"
#include "RealTimeClock.h"
#include "SimpleLogger.h"

#include "s2lp_management.h"

extern RTC_HandleTypeDef hrtc;

static const FunctionEntry yrStmShellExtensionFunctions[] = {
    { SE_CC_hardReset,             "hardReset" },

    { SE_CC_printRtc,              "prtc"},

    { SE_CC_radioInit,             "rinit"  },
    { SE_CC_radioStart,            "rstart" },
    { SE_CC_radioStop,             "rstop"  },
    { SE_CC_radioDumpEeprom,       "ree"    },
    { SE_CC_radioDumpStats,        "rdump"  },
    { SE_CC_radioPins,             "rpins"  },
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
        case SE_CC_radioStop:
            if(m_s2lpInterface) {
                m_s2lpInterface->stop();
            }
            break;
        case SE_CC_radioDumpEeprom:
            if(m_s2lpInterface) {
                m_s2lpInterface->dumpEeprom();
            }
            break;
        case SE_CC_radioDumpStats:
            if(m_packetDecoder) {
                m_packetDecoder->dumpStats();
            }
            break;
        case SE_CC_radioPins:
        {
            GPIO_PinState pinCPS = HAL_GPIO_ReadPin(SKY66420_CPS_GPIO_Port, SKY66420_CPS_Pin);
            GPIO_PinState pinCSD = HAL_GPIO_ReadPin(SKY66420_CSD_GPIO_Port, SKY66420_CPS_Pin);
            GPIO_PinState pinCTX = HAL_GPIO_ReadPin(SKY66420_CTX_GPIO_Port, SKY66420_CTX_Pin);
            RangeExtType rType = S2LP_ManagementGetRangeExtender();

            LOG_INFO("CPS: %u, CSD: %u, CTX: %u, Type: %u", pinCPS, pinCSD, pinCTX, rType);
        }
        default:
            shellERROR(__FILE__, __LINE__);
            break;
        }
    }
}