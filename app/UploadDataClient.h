#ifndef UPLOAD_DATA_CLIENT_H_
#define UPLOAD_DATA_CLIENT_H_

#include "Ethernet.h"

// External components
#include <Sliceable.h>

#define MAX_HEADER_BUF_SIZE 128
#define UDC_IP_LEN 16

class UploadDataClient : public Sliceable {
private:

    bool m_connected;
    char m_ip[UDC_IP_LEN];
    uint32_t m_port;
    uint8_t m_state;
    bool m_sendRequest;
    uint32_t m_connectTimer;
    uint32_t m_startTime;
    char m_headerBuf[MAX_HEADER_BUF_SIZE];
    char *m_routeToSend;
    char *m_fileToSend;
    unsigned m_fileLength;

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
    void setTargetPort(unsigned port);
    void sendFile(char *route, char *file, unsigned len);
    bool busy();
    void updateConnectionStatus(bool connected, const char *hostIp);
    err_t clientConnected(struct tcp_pcb *tpcb, err_t err);
};

#endif // #ifndef UPLOAD_DATA_CLIENT_H_