#ifndef UPLOAD_DATA_CLIENT_H_
#define UPLOAD_DATA_CLIENT_H_

#include "Ethernet.h"

// External components
#include <Sliceable.h>
#include <CircularQ.h>
#include <IntervalTimer.h>

#define MAX_HEADER_BUF_SIZE 128
#define UDC_IP_LEN 16

#define MAX_UP_QUEUE    (8)
#define MAX_UP_JSON_LEN (256)
#define MAX_UP_ROUTE_LEN (64)

typedef struct {
    uint8_t route[MAX_UP_ROUTE_LEN];
    uint8_t json[MAX_UP_JSON_LEN];
    uint32_t len;
    bool inUse;
} dataUpload2_t;

class UploadDataClient : public Sliceable {
private:

    bool m_connected;
    uint32_t m_ip32;
    uint32_t m_port;
    uint8_t m_state;
    uint32_t m_connectTimer;
    uint32_t m_startTime;
    uint32_t m_connectStartTime;
    char m_headerBuf[MAX_HEADER_BUF_SIZE];

    dataUpload2_t m_internalData[MAX_UP_QUEUE];
    uint8_t m_internalDataIndex;
    CircularQ<dataUpload2_t*, MAX_UP_QUEUE> m_dataUploadQ;
    dataUpload2_t* m_currentUpload;
    IntervalTimer m_holdOffTimer;

    struct tcp_pcb *m_pclient = nullptr;

    char m_hostIp[UDC_IP_LEN];

    void changeState( uint8_t newState);
    void sendHeader();
    int32_t socketConnect();
public:
    UploadDataClient();
    virtual ~UploadDataClient();
    virtual const char* sliceName( ) { return "UploadDataClient"; }
    void init();
    virtual void slice( void);
    void setTargetIp(const char *ip);
    void setTargetIp32(uint32_t ip);
    void setTargetPort(unsigned port);
    void sendFile(char *route, char *file, unsigned len);
    dataUpload2_t* getUpload();
    void addUpload(dataUpload2_t* data);
    bool busy();
    void updateConnectionStatus(bool connected, const char *hostIp);
    err_t clientConnected(struct tcp_pcb *tpcb, err_t err);
};

#endif // #ifndef UPLOAD_DATA_CLIENT_H_