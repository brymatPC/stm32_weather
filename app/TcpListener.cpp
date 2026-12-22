#include "TcpListener.h"
#include "SimpleLogger.h"

#include <lwip.h>
#include <lwip/init.h>
#include <lwip/tcp.h>
#include <lwip/ip4_addr.h>
#include <lwip/apps/sntp.h>

static err_t acceptConnection(void *arg, struct tcp_pcb *newpcb, err_t err);
static err_t receiveEvent(void *arg, struct tcp_pcb *tpcb, struct pbuf *p, err_t err);

static err_t acceptConnection(void *arg, struct tcp_pcb *newpcb, err_t err) {
    if(arg) {
        ((TcpListener *) arg)->newConnection(newpcb, err);
    }
    return ERR_OK;
}

static err_t receiveEvent(void *arg, struct tcp_pcb *tpcb, struct pbuf *p, err_t err) {
    if(p != NULL) {
        if(arg) {
            ((TcpListener *) arg)->receive(p, err);
        }
        // Acknowledge the data
        tcp_recved(tpcb, p->tot_len);
        pbuf_free(p);
    } else {
        // If p is NULL, the connection was closed
        tcp_close(tpcb);
        if(arg) {
            ((TcpListener *) arg)->closeConnection();
        }
    }
    return ERR_OK;
}

TcpListener::TcpListener() :
    m_port(0),
    m_outQ(nullptr),
    m_inQ(nullptr),
    m_plistener(nullptr),
    m_pclient(nullptr)
{
    m_timer.setInterval(25);
}
TcpListener::~TcpListener() {

}
void TcpListener::init(uint16_t port, CircularQBase<char> *inQ, CircularQBase<char> *outQ) {
    m_port = port;
    m_inQ = inQ;
    m_outQ = outQ;

    // Create a listener
    m_plistener = tcp_new();
    tcp_bind(m_plistener, IP_ADDR_ANY, m_port);
    m_plistener = tcp_listen(m_plistener);
    tcp_arg(m_plistener, (void *) this);
    tcp_accept(m_plistener, acceptConnection);

    LOG_INFO("Listening on port %u", m_port);
}
void TcpListener::slice() {
    char *txBuf;

    if(m_timer.isNextInterval()) {
        if(m_outQ && m_txLen > 0) {
            m_outQ->drop(m_txLen);
            m_txLen = 0;
        }

        if(m_pclient) {
            if(m_outQ) {
                m_txLen = m_outQ->getLinearReadBufferSize();
                if(m_txLen > 0) {
                    txBuf = m_outQ->getLinearReadBuffer();
                    tcp_write(m_pclient, txBuf, m_txLen, TCP_WRITE_FLAG_COPY);
                }
            }
        }
    }
}
void TcpListener::newConnection(struct tcp_pcb *newpcb, err_t err) {
    if(newpcb) {
        m_pclient = newpcb;
        tcp_arg(m_pclient, (void *) this);
        tcp_recv(m_pclient, receiveEvent);
        LOG_INFO("TCP Connection, IP %s, Port: %u", ipaddr_ntoa(&m_pclient->remote_ip), m_pclient->remote_port);
    }
}
void TcpListener::closeConnection() {
    LOG_INFO("Client disconnected\r\n");
    m_pclient = nullptr;
}
void TcpListener::receive(struct pbuf *p, err_t err) {
    if(p) {
        for(uint16_t i=0; i < p->len; i++) {
            if(m_inQ) {
                m_inQ->put(((char *)p->payload)[i]);
            }
        }
    }
}