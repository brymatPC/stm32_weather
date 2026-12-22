#include "YRShellSTM.h"
#include "S2LPInterface.h"
#include "PacketDecoder.h"
#include "Ethernet.h"
#include "RealTimeClock.h"
#include "SimpleLogger.h"
#include "BackupSRAM.h"
#include "ConfigMgr.h"

#include <ip4_addr.h>

extern RTC_HandleTypeDef hrtc;

static const FunctionEntry yrStmShellExtensionFunctions[] = {
    { SE_CC_hardReset,             "hardReset" },

    { SE_CC_printRtc,              "prtc"},

    { SE_CC_setLoggerIpPort,        "slport"},
    { SE_CC_setShellIpPort,         "ssport"},
    { SE_CC_setUploadIpAddr,        "suaddr"},
    { SE_CC_setUploadIpPort,        "suport"},
    { SE_CC_setRadioRssiThreshold,  "srthresh"},

    { SE_CC_getLoggerIpPort,        "glport"},
    { SE_CC_getShellIpPort,         "gsport"},
    { SE_CC_getUploadIpAddr,        "guaddr"},
    { SE_CC_getUploadIpPort,        "guport"},
    { SE_CC_getRadioRssiThreshold,  "grthresh"},

    { SE_CC_radioInit,             "rinit"  },
    { SE_CC_radioStart,            "rstart" },
    { SE_CC_radioStop,             "rstop"  },
    { SE_CC_radioDumpEeprom,       "ree"    },
    { SE_CC_radioDumpStats,        "rdump"  },
    { SE_CC_radioPins,             "rpins"  },

    { SE_CC_readBackupSRAM,        "rbs"  },
    { SE_CC_writeBackupSRAM,       "wbs"  },
    { SE_CC_clearBackupSRAM,       "cbs"  },
    { SE_CC_crcBackupSRAM,         "crcbs"  },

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
    uint8_t buf[32];
    uint32_t t1;
    uint32_t t2;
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
        case SE_CC_setLoggerIpPort:
            t1 = popParameterStack();
            ConfigMgr::getInstance().setLoggerIpPort((uint16_t) t1);
            break;
        case SE_CC_setShellIpPort:
            t1 = popParameterStack();
            ConfigMgr::getInstance().setShellIpPort((uint16_t) t1);
            break;
        case SE_CC_setUploadIpAddr:
            t1 = popParameterStack();
            {
                const char *temp = getAddressFromToken(t1);
                t2 = ipaddr_addr(temp);
                LOG_INFO("Setting ip address '%s' to %u", temp, t2);
                ConfigMgr::getInstance().setUploadIpAddr(t2);
            }
            break;
        case SE_CC_setUploadIpPort:
            t1 = popParameterStack();
            ConfigMgr::getInstance().setUploadIpPort((uint16_t) t1);
            break;
        case SE_CC_setRadioRssiThreshold:
            t1 = popParameterStack();
            ConfigMgr::getInstance().setRadioRSSIThreshold((int16_t) t1);
            break;
        case SE_CC_getLoggerIpPort:
            t1 = (uint32_t) ConfigMgr::getInstance().loggerIpPort();
            pushParameterStack(t1);
            break;
        case SE_CC_getShellIpPort:
            t1 = (uint32_t) ConfigMgr::getInstance().shellIpPort();
            pushParameterStack(t1);
            break;
        case SE_CC_getUploadIpAddr:
            t1 = (uint32_t) ConfigMgr::getInstance().uploadIpAddr();
            {
                ip4_addr_t ipAddr = {t1};
                strcpy(m_textBuffer, ipaddr_ntoa(&ipAddr));
                pushParameterStack(0);
            }
            break;
        case SE_CC_getUploadIpPort:
            t1 = (uint32_t) ConfigMgr::getInstance().uploadIpPort();
            pushParameterStack(t1);
            break;
        case SE_CC_getRadioRssiThreshold:
            t1 = (uint32_t) ConfigMgr::getInstance().radioRssiThreshold();
            pushParameterStack(t1);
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

            LOG_INFO("CPS: %u, CSD: %u, CTX: %u", pinCPS, pinCSD, pinCTX);
        }
        case SE_CC_readBackupSRAM:
            readBackupSram(4, buf, 8);
            LOG_INFO("B-SRAM: 0x%02X, 0x%08X", buf[0], *((uint32_t*) (&buf[1])));
            break;
        case SE_CC_writeBackupSRAM:
            buf[0] = 1;
            buf[1] = 0;
            buf[2] = 0;
            buf[3] = 0;
            buf[4] = 0;
            writeBackupSram(4, buf, 5);
            break;
        case SE_CC_clearBackupSRAM:
            t1 = popParameterStack();
            clearBackupSram(t1);
            break;
        case SE_CC_crcBackupSRAM:
            t1 = popParameterStack();
            t2 = calcBackupSramCRC(4, t1);
            pushParameterStack(t2);
            break;
        default:
            shellERROR(__FILE__, __LINE__);
            break;
        }
    }
}