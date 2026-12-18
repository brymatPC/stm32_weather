#ifndef ETHERNET_H_
#define ETHERNET_H_

// STM / C Libraries


// External components
#include <utility/IntervalTimer.h>
#include <utility/Sliceable.h>
#include <utility/CircularQ.h>

#include <lwip.h>

#define ETHERNET_TX_BUFFER_SIZE 256

typedef CircularQBase<char> CircularByteQ;


class Ethernet : public Sliceable {
private:

    CircularQBase<char> *m_outQ;
    CircularQBase<char> *m_inQ;
    IntervalTimer m_timer;
    IntervalTimer m_logTimer;
    IntervalTimer m_linkCheckTimer;
    IntervalTimer m_sntpStartTimer;
    uint32_t m_lastConnectTime;
    bool m_printConnection;

    struct netif m_gnetif;
    ip4_addr_t m_ipaddr;
    ip4_addr_t m_netmask;
    ip4_addr_t m_gw;
    ip4_addr_t m_sntpIp;

    struct tcp_pcb *m_plistener;
    struct tcp_pcb *m_pclient = nullptr;

    void initSntp();
    void printIpAddress();

public:
    Ethernet();
    ~Ethernet();
    virtual const char* sliceName() { return "Ethernet"; }
    virtual void init(CircularQBase<char> *inQ, CircularQBase<char> *outQ);
    virtual void slice();

    bool isNetworkConnected();

    void newConnection(struct tcp_pcb *newpcb, err_t err);
    void closeConnection();
    void receive(struct pbuf *p, err_t err);

    void getHostIp(char *buf, uint16_t maxLen);
};

#endif