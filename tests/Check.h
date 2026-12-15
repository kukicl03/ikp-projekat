#pragma once

#include <stdio.h>

// Provere ostaju ukljucene i u Release konfiguraciji.
#define CHECK(expression) do { \
    if (!(expression)) { \
        fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #expression); \
        return 1; \
    } \
} while (0)
