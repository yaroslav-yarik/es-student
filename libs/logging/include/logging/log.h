#pragma once

#ifndef LOG_LEVEL
#define LOG_LEVEL 2
#endif

void log_message(const char *level, const char *function, int line, const char *format, ...);

#define LOG_ERR(...) do { if (LOG_LEVEL >= 1) log_message("err", __func__, __LINE__, __VA_ARGS__); } while (0)
#define LOG_INF(...) do { if (LOG_LEVEL >= 2) log_message("inf", __func__, __LINE__, __VA_ARGS__); } while (0)
#define LOG_DBG(...) do { if (LOG_LEVEL >= 3) log_message("dbg", __func__, __LINE__, __VA_ARGS__); } while (0)
