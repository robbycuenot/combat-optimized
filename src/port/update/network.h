#pragma once
#include <stddef.h>
enum { NETWORK_PATIENCE = 12000 }; /* milliseconds without an answer */
enum { NETWORK_OK, NETWORK_NONE, NETWORK_ADDRESS, NETWORK_NAME, NETWORK_SERVER, NETWORK_MEMORY };
int network_open(char const *host, int port, int volatile *stop);
extern int volatile *network_skip; /* when set: what this points to ends the work under way as well */
int network_wait(void); /* keeps the network going for a moment; 0: stop */
void network_hang_up(void); /* ends the connection */
int network_close(void); /* ends everything */
int network_quiet(void); /* 1: the chip has no frame of ours any more */
int network_send(void *, unsigned char const *, size_t); /* both as mbedTLS wants them */
int network_receive(void *, unsigned char *, size_t);
