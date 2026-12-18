#include "Ethernet.h"
#include "SimpleLogger.h"

#include <lwip.h>
#include <lwip/init.h>
#include <lwip/tcp.h>
#include <lwip/ip4_addr.h>
#include <lwip/apps/sntp.h>

static void linkStatusUpdated(struct netif *netif);
static err_t acceptConnection(void *arg, struct tcp_pcb *newpcb, err_t err);
static err_t receiveEvent(void *arg, struct tcp_pcb *tpcb, struct pbuf *p, err_t err);

static void linkStatusUpdated(struct netif *netif) {
    if(netif_is_up(netif)) {
        LOG_INFO("Ethernet up");
    } else {
        LOG_INFO("Ethernet down");
    }
}

static err_t acceptConnection(void *arg, struct tcp_pcb *newpcb, err_t err) {
    if(arg) {
        ((Ethernet *) arg)->newConnection(newpcb, err);
    }
    return ERR_OK;
}

static err_t receiveEvent(void *arg, struct tcp_pcb *tpcb, struct pbuf *p, err_t err) {
    if(p != NULL) {
        if(arg) {
            ((Ethernet *) arg)->receive(p, err);
        }
        // Acknowledge the data
        tcp_recved(tpcb, p->tot_len);
        pbuf_free(p);
    } else {
        // If p is NULL, the connection was closed
        tcp_close(tpcb);
        if(arg) {
            ((Ethernet *) arg)->closeConnection();
        }
    }

    return ERR_OK;
}

Ethernet::Ethernet() :
    m_lastConnectTime(0),
    m_printConnection(true)
{
    m_timer.setInterval(25);
    m_logTimer.setInterval(2000);
    m_linkCheckTimer.setInterval(100);
    m_sntpStartTimer.setInterval(5000);
}
Ethernet::~Ethernet() {

}
void Ethernet::init(CircularQBase<char> *inQ, CircularQBase<char> *outQ) {
    m_inQ = inQ;
    m_outQ = outQ;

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
    tcp_arg(m_plistener, (void *) this);
    tcp_accept(m_plistener, acceptConnection);
}
void Ethernet::initSntp() {
    sntp_setoperatingmode(SNTP_OPMODE_POLL);
    sntp_setservername(0, "time.nrc.ca");
    sntp_init();
}
void Ethernet::slice() {
    static char *m_txBuf;
    static size_t m_txLen = 0;
    ethernetif_input(&m_gnetif);
    sys_check_timeouts();

    if(m_timer.isNextInterval()) {
        if(m_outQ && m_txLen > 0) {
            m_outQ->drop(m_txLen);
            m_txLen = 0;
        }

        if(isNetworkConnected() && m_pclient) {
            if(m_outQ) {
                m_txLen = m_outQ->getLinearReadBufferSize();
                if(m_txLen > 0) {
                    m_txBuf = m_outQ->getLinearReadBuffer();
                    tcp_write(m_pclient, m_txBuf, m_txLen, TCP_WRITE_FLAG_COPY);
                }
            }
        }
    }
    if(m_logTimer.isNextInterval()) {
        //printf("Ethernet is %s\r\n", isNetworkConnected() ? "connected" : "disconnected");
        if(isNetworkConnected()) {
            if(m_printConnection) {
                m_printConnection = false;
                printIpAddress();
            }
        } else {
            m_printConnection = true;
        }
    }

    if(m_linkCheckTimer.isNextInterval()) {
        ethernet_link_check_state(&m_gnetif);
    }

    if(m_sntpStartTimer.isNextInterval()) {
        if(sntp_enabled() != 1 && isNetworkConnected()) {
            LOG_INFO("Initializing SNTP");
            initSntp();
        }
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

void Ethernet::printIpAddress() {
    if (!ip4_addr_isany_val(*netif_ip4_addr(&m_gnetif))) {
        char *ip_str = ip4addr_ntoa(netif_ip4_addr(&m_gnetif));
        LOG_INFO("IP Address: %s", ip_str);
    }
}
void Ethernet::getHostIp(char *buf, uint16_t maxLen) {
    if (!ip4_addr_isany_val(*netif_ip4_addr(&m_gnetif))) {
        char *ip_str = ip4addr_ntoa(netif_ip4_addr(&m_gnetif));
        snprintf(buf, maxLen, "%s", ip_str);
    }
}

bool Ethernet::isNetworkConnected() {
    return netif_is_link_up(&m_gnetif);
}

void Ethernet::newConnection(struct tcp_pcb *newpcb, err_t err) {
    if(newpcb) {
        m_pclient = newpcb;
        tcp_arg(m_pclient, (void *) this);
        tcp_recv(m_pclient, receiveEvent);
        LOG_INFO("TCP Connection, IP %s, Port: %u", ipaddr_ntoa(&m_pclient->remote_ip), m_pclient->remote_port);
    }
}
void Ethernet::closeConnection() {
    LOG_INFO("Client disconnected\r\n");
    m_pclient = nullptr;
}
void Ethernet::receive(struct pbuf *p, err_t err) {
    if(p) {
        for(uint16_t i=0; i < p->len; i++) {
            if(m_inQ) {
                m_inQ->put(((char *)p->payload)[i]);
            }
        }
    }
}