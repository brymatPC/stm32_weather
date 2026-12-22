#include "ConfigMgr.h"
#include "SimpleLogger.h"
#include "BackupSRAM.h"

#include "main.h"

#define CONFIG_VERSION (2)

extern CRC_HandleTypeDef hcrc;

ConfigMgr::ConfigMgr() {
    m_config = {0};
}

ConfigMgr& ConfigMgr::getInstance() {
    static ConfigMgr s_configMgr;
    return s_configMgr;
}

void ConfigMgr::upgrade() {

    LOG_INFO("Upgrading config from ver 0x%02X to 0x%02X", m_config.version, CONFIG_VERSION);
    switch(m_config.version) {
    case 0x00:
        m_config.version = CONFIG_VERSION;
        m_config.bootCount = 1;
        break;
    case 0x01:
        m_config.version = CONFIG_VERSION;
        m_config.loggerIpPort = 7000;
        m_config.shellIpPort = 7001;
        m_config.uploadIpAddr = 0;
        m_config.uploadIpPort = 0;
        m_config.radioRssiThreshold = -130;
        break;
    default:
        // Nothing to do
        LOG_WARNING("No upgrade path for config ver 0x%02X", m_config.version);
        break;
    }
    if(store()) {
        LOG_INFO("Config upgrade successful");
    } else {
        LOG_ERROR("Failed to upgrade config");
    }
}

void ConfigMgr::reset() {
    m_config.version = CONFIG_VERSION;
    m_config.bootCount = 1;
    m_config.loggerIpPort = 7000;
    m_config.shellIpPort = 7001;
    m_config.uploadIpAddr = 0;
    m_config.uploadIpPort = 0;
    m_config.radioRssiThreshold = -130;
    if(store()) {
        LOG_INFO("Config reset successful");
    } else {
        LOG_ERROR("Failed to reset config");
    }
}

void ConfigMgr::load() {
    uint32_t crc = 0;
    if(readBackupSram(0, (void *)&crc, 4)) {
        LOG_TRACE("Config CRC is: 0x%08X", crc);
    } else {
        LOG_WARNING("Failed to read configuration CRC from backup SRAM");
        return;
    }

    if(readBackupSram(4, (void *)&m_config, sizeof(configuration_t))) {
        uint32_t calcCrc = HAL_CRC_Calculate(&hcrc, (uint32_t*) &m_config, sizeof(configuration_t)/4);
        LOG_TRACE("Calc  CRC is: 0x%08X", calcCrc);

        if(crc != calcCrc) {
            LOG_WARNING("Config CRC is invalid, resetting Config");
            reset();
        } else if(m_config.version < CONFIG_VERSION) {
            upgrade();
        } else {
            m_config.bootCount++;
            if(m_config.shellIpPort == 0) {
                m_config.shellIpPort = 7001;
            }
            if(!store()) {
                LOG_ERROR("Failed to write config");
            }
        }
        LOG_INFO("Config: ver 0x%02X, count %u", m_config.version, m_config.bootCount);
    } else {
        LOG_WARNING("Failed to load configuration from backup SRAM");
    }
}

bool ConfigMgr::store() {
    uint32_t calcCrc = HAL_CRC_Calculate(&hcrc, (uint32_t*) &m_config, sizeof(configuration_t)/4);
    if(!writeBackupSram(4, (void*) &m_config, sizeof(configuration_t))) {
        return false;
    }
    if(!writeBackupSram(0, (void*) &calcCrc, 4)) {
        return false;
    }
    return true;
}
