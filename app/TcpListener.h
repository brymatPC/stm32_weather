#ifndef TCP_LISTENER_H_
#define TCP_LISTENER_H_

// STM / C Libraries
#include <lwip.h>

// External components
#include <utility/IntervalTimer.h>
#include <utility/Sliceable.h>
#include <utility/CircularQ.h>

typedef CircularQBase<char> CircularByteQ;


class TcpListener : public Sliceable {
private:
    uint32_t m_port;
    CircularQBase<char> *m_outQ;
    CircularQBase<char> *m_inQ;
    IntervalTimer m_timer;
    size_t m_txLen = 0;

    struct tcp_pcb *m_plistener;
    struct tcp_pcb *m_pclient;

public:
    TcpListener(uint32_t port);
    ~TcpListener();
    virtual const char* sliceName() { return "TcpListener"; }
    virtual void init(CircularQBase<char> *inQ, CircularQBase<char> *outQ);
    virtual void slice();

    void newConnection(struct tcp_pcb *newpcb, err_t err);
    void closeConnection();
    void receive(struct pbuf *p, err_t err);
};

#endif