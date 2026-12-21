#ifndef ETHERNET_H_
#define ETHERNET_H_

// STM / C Libraries


// External components
#include <utility/IntervalTimer.h>
#include <utility/Sliceable.h>
#include <utility/CircularQ.h>

#include <lwip.h>

class Ethernet : public Sliceable {
private:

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

    void initSntp();
    void printIpAddress();

public:
    Ethernet();
    ~Ethernet();
    virtual const char* sliceName() { return "Ethernet"; }
    virtual void init();
    virtual void slice();

    bool isNetworkConnected();

    void getHostIp(char *buf, uint16_t maxLen);
};

#endif