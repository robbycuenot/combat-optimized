/* memory that will be wanted soon, fetched a line at a time from loops that calculate much and read little: many fetches at once only wait for each other. PORT_TRICKLE has no branch, and stays on the last line when there
   is nothing left to fetch. Who sets the two pieces: object_ahead.h */
#pragma once
#include "port/system/port.h"
struct port_trickle { char const *at, *end; };
extern struct port_trickle port_trickle_bones, port_trickle_next;
#define PORT_TRICKLE(t) (PORT_FETCH((t).at), (t).at += (((long)(t).at - (long)(t).end) >> 31) & 32)
