#include "Ethernet.h"

#include <lwip.h>

Ethernet::Ethernet() :
    m_lastConnectTime(0)
{
    m_timer.setInterval(25);
    m_logTimer.setInterval(2000);
}
Ethernet::~Ethernet() {

}
void Ethernet::init() {
    //MX_LWIP_Init();
}
void Ethernet::slice() {
    // static char *m_txBuf;
    // static size_t m_txLen = 0;
    MX_LWIP_Process();
    // if(m_timer.isNextInterval()) {
    //     if(m_txLen > 0) {
    //         m_transmitQ.drop(m_txLen);
    //         m_txLen = 0;
    //     }

    //     if(isNetworkConnected() && m_pclient) {
    //         m_txLen = m_transmitQ.getLinearReadBufferSize();
    //         if(m_txLen > 0) {
    //             m_txBuf = m_transmitQ.getLinearReadBuffer();
    //             mg_send(m_pclient, m_txBuf, m_txLen);
    //         }
    //     }
    // }
    if(m_logTimer.isNextInterval()) {
        printf("Ethernet is %s\r\n", isNetworkConnected() ? "connected" : "disconnected");
    }

    if(isNetworkConnected()) {
        m_lastConnectTime = HAL_GetTick();
    } else {
        if(HAL_GetTick() > (m_lastConnectTime + 30000)) {
            // printf("Restarting Ethernet\r\n");
            // mg_mgr_free(&mgr);
            // plisten = mg_listen(&mgr, "tcp://127.0.0.1:7000", eth_callback, this);
            // if (plisten == NULL) {
            //     printf("Failed to create listener\r\n");
            // }
        }
    }
}

bool Ethernet::isNetworkConnected() {
    return MX_LWIP_Connected();
}

void Ethernet::put(char c) {
    if(m_transmitQ.spaceAvailable(1)) {
        m_transmitQ.put(c);
    }
}