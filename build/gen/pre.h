#pragma once
/* what the XDK headers brought in on their own */
#include <stdarg.h>
#include <stddef.h>
#include <string.h>
#ifndef INADDR_LOOPBACK
#define INADDR_LOOPBACK 0x7f000001
#endif
#ifndef NO_ERROR
#define NO_ERROR 0L
#endif
#ifndef MAXULONG_PTR
#define MAXULONG_PTR (~0ul)
#endif
#define WIN32_FIND_DATA WIN32_FIND_DATAA
#ifndef __cplusplus
#include "fwd.h"
#endif
#include "consts.h"
