#include "BackupSRAM.h"

#include "stm32f4xx_hal.h"
#include <string.h>

void enableBackupSram(void) {
    HAL_PWR_EnableBkUpAccess();
    __HAL_RCC_BKPSRAM_CLK_ENABLE();
    HAL_PWREx_EnableBkUpReg();
}
bool readBackupSram(void *data, uint32_t len) {
    if(data == NULL) return false;
    if(len == 0) return true;
    void* ptr = (void *) BKPSRAM_BASE;
    memcpy(data, ptr, len);
    return true;
}
bool writeBackupSram(void *data, uint32_t len) {
    if(data == NULL) return false;
    if(len == 0) return true;
    void* ptr = (void *) BKPSRAM_BASE;
    memcpy(ptr, data, len);
    return true;
}
void clearBackupSram(uint32_t len) {
    void* ptr = (void *) BKPSRAM_BASE;
    memset(ptr, 0, len);
}