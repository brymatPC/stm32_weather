#ifndef SIMPLE_LOGGER_H_
#define SIMPLE_LOGGER_H_

#ifdef __cplusplus
extern "C" {
#endif
typedef enum {
	LOG_LEVEL_TRACE,
	LOG_LEVEL_INFO,
	LOG_LEVEL_WARNING,
	LOG_LEVEL_ERROR,
	LOG_LEVEL_FATAL,
} logLevel_t;

//#define LOG_LEVEL_TRACE_EN
#define LOG_LEVEL_INFO_EN

#ifdef LOG_LEVEL_TRACE_EN
#define LOG_LEVEL_INFO_EN
#endif

#ifdef LOG_LEVEL_INFO_EN
#define LOG_LEVEL_WARNING_EN
#endif

#ifdef LOG_LEVEL_WARNING_EN
#define LOG_LEVEL_ERROR_EN
#endif

#define LOG_X(x, ...) log_message(__FILE_NAME__, __LINE__, x, __VA_ARGS__)

#ifdef LOG_LEVEL_TRACE_EN
	#define LOG_TRACE(...) LOG_X(LOG_LEVEL_TRACE, __VA_ARGS__)
#else
	#define LOG_TRACE(...)
#endif
#ifdef LOG_LEVEL_INFO_EN
	#define LOG_INFO(...) LOG_X(LOG_LEVEL_INFO, __VA_ARGS__)
#else
	#define LOG_INFO(...)
#endif
#ifdef LOG_LEVEL_INFO_EN
	#define LOG_WARNING(...) LOG_X(LOG_LEVEL_WARNING, __VA_ARGS__)
#else
	#define LOG_WARNING(...)
#endif
#ifdef LOG_LEVEL_ERROR_EN
	#define LOG_ERROR(...) LOG_X(LOG_LEVEL_ERROR, __VA_ARGS__)
#else
	#define LOG_ERROR(...)
#endif
#define LOG_FATAL(...)

void log_message(char const * const filename, int const linenum, logLevel_t const level, char const * const msg, ...);

#ifdef __cplusplus
}
#endif

#endif // SIMPLE_LOGGER_H_