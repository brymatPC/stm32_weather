#include "Ethernet.h"

#include <lwip.h>
#include <lwip/init.h>
#include <lwip/tcp.h>
#include <lwip/ip4_addr.h>

static void linkStatusUpdated(struct netif *netif);
static err_t acceptConnection(void *arg, struct tcp_pcb *newpcb, err_t err);
err_t receiveEvent(void *arg, struct tcp_pcb *tpcb, struct pbuf *p, err_t err);

struct netif m_gnetif;
ip4_addr_t m_ipaddr;
ip4_addr_t m_netmask;
ip4_addr_t m_gw;

struct tcp_pcb *m_plistener;
struct tcp_pcb *m_pclient = nullptr;

static void linkStatusUpdated(struct netif *netif) {
    if(netif_is_up(netif)) {
        printf("Ethernet up\r\n");
    } else {
        printf("Ethernet down\r\n");
    }
}

static err_t acceptConnection(void *arg, struct tcp_pcb *newpcb, err_t err) {
    /* Set the receive callback function for the new connection */
    printf("TCP Connection\r\n");
    tcp_recv(newpcb, receiveEvent);
    m_pclient = newpcb;
    return ERR_OK;
}

err_t receiveEvent(void *arg, struct tcp_pcb *tpcb, struct pbuf *p, err_t err) {
    if (p != NULL) {
        /* Process the received data */
        char *data = (char *)p->payload;
        data[p->len] = '\0';  // Null-terminate the data
        printf("Received data: %s\n", data);  // Print received data

        /* Send a response back to the client */
        // const char *response = "HTTP/1.1 200 OK\r\nContent-Type: text/plain\r\n\r\nHello, World!";
        // tcp_write(tpcb, response, strlen(response), TCP_WRITE_FLAG_COPY);

        /* Acknowledge that we've received the data */
        tcp_recved(tpcb, p->tot_len);

        /* Free the pbuf */
        pbuf_free(p);
    } else {
        /* If p is NULL, the connection was closed */
        tcp_close(tpcb);
        m_pclient = nullptr;
    }

    return ERR_OK;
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

    // Create a listener
    m_plistener = tcp_new();
    tcp_bind(m_plistener, IP_ADDR_ANY, 7000);
    m_plistener = tcp_listen(m_plistener);
    tcp_accept(m_plistener, acceptConnection);
}
void Ethernet::slice() {
    static char *m_txBuf;
    static size_t m_txLen = 0;
    ethernetif_input(&m_gnetif);
    sys_check_timeouts();

    if(m_timer.isNextInterval()) {
        if(m_txLen > 0) {
            m_transmitQ.drop(m_txLen);
            m_txLen = 0;
        }

        if(isNetworkConnected() && m_pclient) {
            m_txLen = m_transmitQ.getLinearReadBufferSize();
            if(m_txLen > 0) {
                m_txBuf = m_transmitQ.getLinearReadBuffer();
                tcp_write(m_pclient, m_txBuf, m_txLen, TCP_WRITE_FLAG_COPY);
            }
        }
    }
    if(m_logTimer.isNextInterval()) {
        printf("Ethernet is %s\r\n", isNetworkConnected() ? "connected" : "disconnected");
        if(isNetworkConnected()) {
            if (!ip4_addr_isany_val(*netif_ip4_addr(&m_gnetif))) {
                char *ip_str = ip4addr_ntoa(netif_ip4_addr(&m_gnetif));
                printf("IP Address: %s\n", ip_str);
            }
        }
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