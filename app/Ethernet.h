#ifndef ETHERNET_H_
#define ETHERNET_H_

// STM / C Libraries


// External components
#include <utility/IntervalTimer.h>
#include <utility/Sliceable.h>
#include <utility/CircularQ.h>

#define ETHERNET_TX_BUFFER_SIZE 256

class Ethernet : public Sliceable {
private:

    CircularQ<char, ETHERNET_TX_BUFFER_SIZE> m_transmitQ;
    IntervalTimer m_timer;
    IntervalTimer m_logTimer;
    IntervalTimer m_linkCheckTimer;
    uint32_t m_lastConnectTime;

public:
    Ethernet();
    ~Ethernet();
    virtual const char* sliceName() { return "Ethernet"; }
    virtual void init();
    virtual void slice();

    bool isNetworkConnected();

    void put(char c);
};

#endif