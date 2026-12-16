#ifndef PACKET_DECODER_H_
#define PACKET_DECODER_H_

// STM / C Libraries


// External components
#include <utility/IntervalTimer.h>
#include <utility/Sliceable.h>
#include <utility/CircularQ.h>

#define MAX_FIFO_BYTES (64)
#define NUM_DEVICES (7)
#define MAX_NUM_DEVICE_RSSI (50)


typedef struct {
    uint32_t numPackets;
    int maxRssi;
    int minRssi;
    int rssi[MAX_NUM_DEVICE_RSSI];
    uint16_t rssiIndex;
    bool rssiFull;
} deviceStats_t;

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

    enum Devices {
        WH24,
        WH31E,
        WH32B,
        WN34,
        WH45,
        WH51,
        WH0290
    };

    enum ParseErrors {
        PE_OK = 0,
        PE_WRONG_LENGTH = 1,
        PE_BAD_CRC = 2,
        PE_UNKNOWN_DEVICE = 3,
    };

    deviceStats_t m_deviceStats[NUM_DEVICES];

    static int calcRssi(uint8_t rssiReg);
    static int calcChecksum(uint8_t *buf, uint8_t len);

    static int decodeWH24(uint8_t *buf, uint8_t len, int rssi);
    static int decodeWH31E(uint8_t *buf, uint8_t len, int rssi);
    static int decodeWH32B(uint8_t *buf, uint8_t len, int rssi);
    static int decodeWN34(uint8_t *buf, uint8_t len, int rssi);
    static int decodeWH45(uint8_t *buf, uint8_t len, int rssi);
    static int decodeWH51(uint8_t *buf, uint8_t len, int rssi);
    static int decodeWH0290(uint8_t *buf, uint8_t len, int rssi);

    static void getDeviceName(char *buf, Devices device);

    void parse();
    void updateStats(Devices device, int rssi);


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

    void dumpStats();

};

#endif //PACKET_DECODER_H_