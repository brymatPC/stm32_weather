#ifndef PACKET_DECODER_H_
#define PACKET_DECODER_H_

// STM / C Libraries


// External components
#include <utility/IntervalTimer.h>
#include <utility/Sliceable.h>
#include <utility/CircularQ.h>

#define MAX_FIFO_BYTES (64)


class PacketDecoder : public Sliceable {
private:
    enum States {
        IDLE,
        CHECK_FIFO,
        READ_FIFO,
        PARSE,
        READ_RSSI,
        COMPLETE
    };

    static int calcRssi(uint8_t rssiReg);
    static int calcChecksum(uint8_t *buf, uint8_t len);

    static void decodeWH24(uint8_t *buf, uint8_t len, int rssi);
    static void decodeWH31E(uint8_t *buf, uint8_t len, int rssi);
    static void decodeWH32B(uint8_t *buf, uint8_t len, int rssi);
    static void decodeWN34(uint8_t *buf, uint8_t len, int rssi);
    static void decodeWH45(uint8_t *buf, uint8_t len, int rssi);
    static void decodeWH51(uint8_t *buf, uint8_t len, int rssi);
    static void decodeWH0290(uint8_t *buf, uint8_t len, int rssi);

    void parse();


protected:
    bool m_initialized;
    States m_state;
    IntervalTimer m_timer;
    IntervalTimer m_fifoTimer;
    uint8_t m_numFifoBytes;
    uint8_t m_fifoBuf[MAX_FIFO_BYTES];
    uint8_t m_rssi;
public:
    PacketDecoder();
    virtual ~PacketDecoder();
    virtual const char* sliceName( void) { return "PacketDecoder"; }
    virtual void init();
    virtual void slice(void);

};

#endif //PACKET_DECODER_H_