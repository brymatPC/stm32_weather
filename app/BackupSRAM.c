#include "BackupSRAM.h"

#include "stm32f4xx_hal.h"
#include <string.h>

#ifdef HAL_CRC_MODULE_ENABLED
extern CRC_HandleTypeDef hcrc;
#endif

void enableBackupSram(void) {
    HAL_PWR_EnableBkUpAccess();
    __HAL_RCC_BKPSRAM_CLK_ENABLE();
    HAL_PWREx_EnableBkUpReg();
}
bool readBackupSram(uint32_t start, void *data, uint32_t len) {
    if(data == NULL) return false;
    if((start + len) > BACKUP_SRAM_LEN) return false;
    if(len == 0) return true;
    void* ptr = (void *) (BKPSRAM_BASE + start);
    memcpy(data, ptr, len);
    return true;
}
bool writeBackupSram(uint32_t start, void *data, uint32_t len) {
    if(data == NULL) return false;
    if((start + len) > BACKUP_SRAM_LEN) return false;
    if(len == 0) return true;
    void* ptr = (void *) (BKPSRAM_BASE + start);
    memcpy(ptr, data, len);
    return true;
}
void clearBackupSram(uint32_t len) {
    void* ptr = (void *) BKPSRAM_BASE;
    memset(ptr, 0, len);
}
uint32_t calcBackupSramCRC(uint32_t start, uint32_t len) {
    if((start + len) > BACKUP_SRAM_LEN) return 0;
#ifdef HAL_CRC_MODULE_ENABLED
    void* ptr = (void *) (BKPSRAM_BASE + start);
    // CRC module uses 4 byte words
    uint32_t lenW = len / 4;
    uint32_t crc = HAL_CRC_Calculate(&hcrc, ptr, len);
    return crc;
#else
    return 0;
#endif
}
