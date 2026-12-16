#ifndef YRSHELL_STM_H_
#define YRSHELL_STM_H_

// C Libraries
#include <stdio.h>

// External components
#include <YRShell.h>

class DebugLog;
class S2LPInterface;

typedef enum {
    SE_CC_first = YRSHELL_DICTIONARY_EXTENSION_FUNCTION,

    SE_CC_hardReset,

    SE_CC_printRtc,

    SE_CC_radioInit,
    SE_CC_radioStart,

    SE_CC_last
} SE_CC_functions;

class YRShellSTM : public virtual YRShellBase<2048, 128, 128, 16, 16, 16, 8, 256, 512, 256, 512, 128> {
private:

    void printRtc();
protected:
    bool m_initialized;

    S2LPInterface *m_s2lpInterface;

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

    virtual void slice( void);
};

#endif