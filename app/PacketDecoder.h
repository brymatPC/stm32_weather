#ifndef PACKET_DECODER_H_
#define PACKET_DECODER_H_

// STM / C Libraries


// External components
#include <utility/IntervalTimer.h>
#include <utility/Sliceable.h>
#include <utility/CircularQ.h>

#define NUM_DEVICES (7)
#define MAX_NUM_DEVICE_RSSI (50)
#define ISM_MAX_JSON_LEN (256)
#define ISM_MAX_ROUTE_LEN (64)
#define ISM_NUM_DATA   (12)

typedef struct {
    uint32_t numPackets;
    int maxRssi;
    int minRssi;
    int rssi[MAX_NUM_DEVICE_RSSI];
    uint16_t rssiIndex;
    bool rssiFull;
    uint32_t numCrcFailures;
} deviceStats_t;

typedef struct {
    uint8_t device;
    uint8_t jsonIndex;
} dataUpload_t;

enum Devices {
    WH24,
    WH31E,
    WH32B,
    WN34,
    WH45,
    WH51,
    WH0290
};

class PacketDecoder : public Sliceable {
private:

    enum ParseErrors {
        PE_OK = 0,
        PE_WRONG_LENGTH = 1,
        PE_BAD_CRC = 2,
        PE_UNKNOWN_DEVICE = 3,
    };

    deviceStats_t m_deviceStats[NUM_DEVICES];
    char m_deviceJson[ISM_NUM_DATA][ISM_MAX_JSON_LEN];
    char m_deviceRoutes[NUM_DEVICES][ISM_MAX_ROUTE_LEN];
    uint8_t m_jsonIndex;
    CircularQ<dataUpload_t, 8> m_dataUploadQ;

    char m_timestamp[64];

    static int calcChecksum(uint8_t *buf, uint8_t len);

    int decodeWH24(uint8_t *buf, uint8_t len, int rssi);
    int decodeWH31E(uint8_t *buf, uint8_t len, int rssi);
    int decodeWH32B(uint8_t *buf, uint8_t len, int rssi);
    int decodeWN34(uint8_t *buf, uint8_t len, int rssi);
    int decodeWH45(uint8_t *buf, uint8_t len, int rssi);
    int decodeWH51(uint8_t *buf, uint8_t len, int rssi);
    int decodeWH0290(uint8_t *buf, uint8_t len, int rssi);

    static void getDeviceName(char *buf, Devices device);

    void updateStats(Devices device, int rssi);
    void addDataUpload(Devices device);

protected:
    bool m_initialized;
    IntervalTimer m_timer;
public:
    PacketDecoder();
    virtual ~PacketDecoder();
    virtual const char* sliceName( void) { return "PacketDecoder"; }
    virtual void init();
    virtual void slice(void);

    void parse(uint8_t *buf, uint16_t len, int rssi);
    void dumpStats();

    char *deviceJson(uint8_t index);
    char *deviceRoute(uint8_t device);

    bool getUpload(dataUpload_t &data);

};

#endif //PACKET_DECODER_H_