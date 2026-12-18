#include "SimpleLogger.h"
#include "main.h"

#include <stdio.h>
#include <stdarg.h>

void log_message(char const * const filename, int const linenum, logLevel_t const level, char const * const msg, ...) {
    printf("%-8u ", HAL_GetTick());

    char file_str[30];
    snprintf(file_str, 29, "%s.%d", filename, linenum);
    printf("%-29s", file_str);

    switch (level) {
    	case LOG_LEVEL_TRACE:
    		printf("%-8s", "TRACE");
        break;
        case LOG_LEVEL_INFO:
            printf("%-8s", "INFO");
            break;
        case LOG_LEVEL_WARNING:
            printf("%-8s", "WARNING");
            break;
        case LOG_LEVEL_ERROR:
            printf("%-8s", "ERROR");
            break;
        case LOG_LEVEL_FATAL:
            printf("%-8s", "FATAL");
            break;
        default:
            printf("%-8s", "");
            break;
    }

    va_list args;
    va_start(args, msg);
    vprintf(msg, args);
    va_end(args);

    printf("\r\n");
}