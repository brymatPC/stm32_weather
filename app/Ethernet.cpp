#include "Ethernet.h"
#include "SimpleLogger.h"

#include <lwip.h>
#include <lwip/init.h>
#include <lwip/tcp.h>
#include <lwip/ip4_addr.h>
#include <lwip/apps/sntp.h>

static void linkStatusUpdated(struct netif *netif);

static void linkStatusUpdated(struct netif *netif) {
    if(netif_is_up(netif)) {
        LOG_INFO("Ethernet up");
    } else {
        LOG_INFO("Ethernet down");
    }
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
void Ethernet::initSntp() {
    sntp_setoperatingmode(SNTP_OPMODE_POLL);
    sntp_setservername(0, "time.nrc.ca");
    sntp_init();
}
void Ethernet::slice() {
    ethernetif_input(&m_gnetif);
    sys_check_timeouts();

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
