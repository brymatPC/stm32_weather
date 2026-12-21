#ifndef STLP_INTERFACE_H_
#define STLP_INTERFACE_H_

#include "PacketDecoder.h"

// External components
#include <utility/IntervalTimer.h>
#include <utility/Sliceable.h>
#include <utility/CircularQ.h>

#define MAX_FIFO_BYTES (64)

class S2LPInterface : public Sliceable {
private:
    enum States {
        S2LP_IDLE,
        S2LP_RUNNING,
        S2LP_CHECK_FIFO,
        S2LP_READ_FIFO,
        S2LP_PARSE,
        S2LP_READ_RSSI,
        S2LP_COMPLETE
    };

    bool m_initialized;
    bool m_radioInitialized;
    IntervalTimer m_timer;
    IntervalTimer m_fifoTimer;
    States m_state;
    PacketDecoder &m_packetDecoder;
    int32_t m_oscillatorOffset;

    bool m_startRadioRequest;
    bool m_stopRadioRequest;

    uint8_t m_numFifoBytes;
    uint8_t m_fifoBuf[MAX_FIFO_BYTES];
    uint8_t m_rawRssi;

    static int calcRssi(uint8_t rssiReg);

    uint8_t idEeprom();
    void idRfBoard();

public:
    S2LPInterface(PacketDecoder &packetDecoder);
    virtual ~S2LPInterface();
    virtual const char* sliceName( void) { return "S2LPInterface"; }
    virtual void init();
    virtual void slice(void);
    void initRadio();
    void start();
    void stop();

    void dumpEeprom();

};



#endif // STLP_INTERFACE_H_