#include "Ethernet.h"

#include <lwip.h>
#include <lwip/init.h>

static void linkStatusUpdated(struct netif *netif);

struct netif m_gnetif;
ip4_addr_t m_ipaddr;
ip4_addr_t m_netmask;
ip4_addr_t m_gw;

static void linkStatusUpdated(struct netif *netif) {
    if(netif_is_up(netif)) {
        printf("Ethernet up\r\n");
    } else {
        printf("Ethernet down\r\n");
    }
}

Ethernet::Ethernet() :
    m_lastConnectTime(0)
{
    m_timer.setInterval(25);
    m_logTimer.setInterval(2000);
    m_linkCheckTimer.setInterval(100);
}
Ethernet::~Ethernet() {

}
void Ethernet::init() {
    lwip_init();

    // IP addresses initialization with DHCP (IPv4)
    m_ipaddr.addr = 0;
    m_netmask.addr = 0;
    m_gw.addr = 0;

    // Add the network interface (IPv4/IPv6) without RTOS
    netif_add(&m_gnetif, &m_ipaddr, &m_netmask, &m_gw, NULL, &ethernetif_init, &ethernet_input);

    // Registers the default network interface
    netif_set_default(&m_gnetif);

    // Always bring the network interface up connection or not...
    netif_set_up(&m_gnetif);

    // Set the link callback function, this function is called on change of link status
    netif_set_link_callback(&m_gnetif, linkStatusUpdated);

    // Start DHCP negotiation for a network interface (IPv4)
    dhcp_start(&m_gnetif);
}
void Ethernet::slice() {
    // static char *m_txBuf;
    // static size_t m_txLen = 0;
    ethernetif_input(&m_gnetif);
    sys_check_timeouts();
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

    if(m_linkCheckTimer.isNextInterval()) {
        ethernet_link_check_state(&m_gnetif);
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
    return netif_is_link_up(&m_gnetif);
}

void Ethernet::put(char c) {
    if(m_transmitQ.spaceAvailable(1)) {
        m_transmitQ.put(c);
    }
}