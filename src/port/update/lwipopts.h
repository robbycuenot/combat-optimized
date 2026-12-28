/* lwIP, only what the updater needs: DHCP, DNS and one TCP connection */
#define NO_SYS 1
#define SYS_LIGHTWEIGHT_PROT 0
#define LWIP_SOCKET 0
#define LWIP_NETCONN 0
#define LWIP_RAW 0
#define LWIP_DHCP 1
#define LWIP_DNS 1
#define LWIP_ACD 0
#define LWIP_DHCP_DOES_ACD_CHECK 0
#define LWIP_IPV6 0
#define LWIP_STATS 0
#define LWIP_NOASSERT 1
#define LWIP_HAVE_LOOPIF 0
#define LWIP_NETIF_LOOPBACK 0
#define MEM_ALIGNMENT 4
/* the memory of all of it, in what the main menu leaves unused (network_open): ordinary memory is short at 720 lines */
#define MEM_SIZE 163840
#define MEMP_MEM_MALLOC 1
extern unsigned char *update_heap;
#define LWIP_RAM_HEAP_POINTER update_heap
#define PBUF_POOL_SIZE 40
#define MEMP_NUM_TCP_PCB 4
#define MEMP_NUM_TCP_SEG 32
#define TCP_MSS 1460
#define TCP_WND (20 * TCP_MSS)
#define TCP_SND_BUF (4 * TCP_MSS)
#define TCP_QUEUE_OOSEQ 1
#define LWIP_NETIF_TX_SINGLE_PBUF 1
#define LWIP_CHKSUM_ALGORITHM 3
