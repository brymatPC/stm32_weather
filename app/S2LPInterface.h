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
        S2LP_OFF,
        S2LP_RESTART,
        S2LP_RESTART_WAIT,
        S2LP_READY_WAIT,
        S2LP_GET_VERSION,
        S2LP_CHECK_EEPROM,
        S2LP_INIT_FREQ,
        S2LP_IDLE,
        S2LP_RUNNING,
        S2LP_CHECK_FIFO,
        S2LP_READ_FIFO,
        S2LP_PARSE,
        S2LP_READ_RSSI,
        S2LP_COMPLETE
    };

    // All sensors use the 915 MHz band (In Canada)
    static const uint32_t s_FREQ_BASE = 915000000;
    // These three values were taken from various online posts
    static const uint32_t s_DATA_RATE = 17200;
    static const uint32_t s_FREQ_DEV = 33500;
    static const uint32_t s_BANDWIDTH = 250000;
    // All sensors use 2 FSK encoding

    // This is the maximum expected length of a valid packet
    static const uint16_t s_EXP_PACKET_LEN = 24;
    // All valid packets will have a minimum preamble consisting of 8, 2 bit '01' pairs
    static const uint16_t s_PACKET_PREAMBLE_LEN = 8;
    // All valid packets will have 24 sync bits
    static const uint8_t s_PACKET_SYNC_LEN = 24;
    // All valid packets will have a specific sync word
    static const uint32_t s_PACKET_SYNC_WORD = 0xAA2DD400;

    // Based on local testing
    static const int32_t s_DEFAULT_RSSI_THRESH = -120;

    bool m_initialized;
    bool m_radioInitialized;
    IntervalTimer m_timer;
    IntervalTimer m_fifoTimer;
    States m_state;
    PacketDecoder &m_packetDecoder;
    uint32_t m_startupTime;
    bool m_eepromPresent;
    int32_t m_oscillatorOffset;
    int32_t m_rssiThreshold;

    bool m_startRadioRequest;
    bool m_stopRadioRequest;

    uint8_t m_numFifoBytes;
    uint8_t m_fifoBuf[MAX_FIFO_BYTES];
    int32_t m_rssi;

    bool checkRadioEeprom();
    void initRadioOscillator();
    void logRadioVersion();

public:
    S2LPInterface(PacketDecoder &packetDecoder);
    virtual ~S2LPInterface();
    virtual const char* sliceName( void) { return "S2LPInterface"; }
    virtual void init(int16_t minRssi);
    virtual void slice(void);
    void initRadio();
    void start();
    void stop();

    void dumpEeprom();

};



#endif // STLP_INTERFACE_H_