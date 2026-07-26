#pragma once
#include <cstdio>

#define LOG_ERR(origin, format, ...) fprintf(stderr, "[ERR][" origin "] " format "\n", ##__VA_ARGS__)
#define LOG_INF(origin, format, ...) fprintf(stderr, "[INF][" origin "] " format "\n", ##__VA_ARGS__)
#define LOG_DBG(origin, format, ...) fprintf(stderr, "[DBG][" origin "] " format "\n", ##__VA_ARGS__)
