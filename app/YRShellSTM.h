#ifndef YRSHELL_STM_H_
#define YRSHELL_STM_H_

// C Libraries
#include <stdio.h>

// External components
#include <YRShell.h>

class S2LPInterface;
class PacketDecoder;

typedef enum {
    SE_CC_first = YRSHELL_DICTIONARY_EXTENSION_FUNCTION,

    SE_CC_hardReset,

    SE_CC_printRtc,

    // Configuration Values
    SE_CC_setLoggerIpPort,
    SE_CC_setShellIpPort,
    SE_CC_setUploadIpAddr,
    SE_CC_setUploadIpPort,
    SE_CC_setRadioRssiThreshold,

    SE_CC_getLoggerIpPort,
    SE_CC_getShellIpPort,
    SE_CC_getUploadIpAddr,
    SE_CC_getUploadIpPort,
    SE_CC_getRadioRssiThreshold,

    SE_CC_radioInit,
    SE_CC_radioStart,
    SE_CC_radioStop,
    SE_CC_radioDumpEeprom,
    SE_CC_radioDumpStats,
    SE_CC_radioPins,

    SE_CC_readBackupSRAM,
    SE_CC_writeBackupSRAM,
    SE_CC_clearBackupSRAM,
    SE_CC_crcBackupSRAM,

    SE_CC_last
} SE_CC_functions;

class YRShellSTM : public virtual YRShellBase<2048, 128, 128, 16, 16, 16, 8, 256, 512, 256, 512, 128> {
protected:
    bool m_initialized;

    S2LPInterface *m_s2lpInterface;
    PacketDecoder *m_packetDecoder;

    virtual void executeFunction( uint16_t n);
    virtual uint32_t shellSize( void) { return sizeof( *this); }
    virtual const char* shellClass( void) { return "YRShellSTM"; }
    virtual const char* mainFileName( ) { return "main.cpp"; }

public:
    YRShellSTM( );
    virtual ~YRShellSTM( );
    void init();

    // Provide object instances to drive testing, can be nullptr
    void setS2LPInterface(S2LPInterface *s2lpInterface) {m_s2lpInterface = s2lpInterface;}
    void setPacketDecoder(PacketDecoder *packetDecoder) {m_packetDecoder = packetDecoder;}

    virtual void slice( void);
};

#endif