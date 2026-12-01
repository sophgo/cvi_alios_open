/*
 * AliOS compatibility stub for <ifaddrs.h>
 * Implements getifaddrs() on top of LWIP netif_list so that
 * tlm_get_host_ip() in cvi_ispd2_telemetry.c can enumerate
 * network interfaces and find the host IP address.
 */

#ifndef _ALIOS_IFADDRS_H_
#define _ALIOS_IFADDRS_H_

#include <lwip/sockets.h>
#include <lwip/netif.h>
#include <lwip/netifapi.h>
#include <stdlib.h>
#include <string.h>

/* IFF_* flags matching Linux <net/if.h> */
#define IFF_UP          0x1
#define IFF_LOOPBACK    0x8

struct ifaddrs {
	struct ifaddrs	*ifa_next;
	char		*ifa_name;
	unsigned int	 ifa_flags;
	struct sockaddr	*ifa_addr;
	struct sockaddr	*ifa_netmask;
	struct sockaddr	*ifa_dstaddr;
	void		*ifa_data;
};

/*
 * Walk LWIP's netif_list and build a linked list of ifaddrs.
 * Only IPv4, up, non-point-to-point interfaces are included.
 */
static inline int getifaddrs(struct ifaddrs **ifap)
{
	struct netif *pNetif;
	struct ifaddrs *pHead = NULL;
	struct ifaddrs *pTail = NULL;

	*ifap = NULL;

	for (pNetif = netif_list; pNetif != NULL; pNetif = pNetif->next) {
		const ip4_addr_t *pIp4;

		pIp4 = netif_ip4_addr(pNetif);
		if (pIp4 == NULL || ip4_addr_isany(pIp4))
			continue;

		struct ifaddrs *pIfa = (struct ifaddrs *)calloc(1, sizeof(struct ifaddrs));
		if (pIfa == NULL) {
			/* partial list is still better than nothing */
			break;
		}

		struct sockaddr_in *pSin = (struct sockaddr_in *)calloc(1, sizeof(struct sockaddr_in));
		if (pSin == NULL) {
			free(pIfa);
			break;
		}

		/* Build full name like "eth0" from LWIP's two-char name + number */
		{
			char *s_name = (char *)malloc(8);
			if (s_name == NULL) {
				free(pIfa);
				break;
			}
			snprintf(s_name, 8, "%s%d", pNetif->name, (int)pNetif->num);
			pIfa->ifa_name = s_name;
		}

		pIfa->ifa_flags = 0;
		if (netif_is_up(pNetif))
			pIfa->ifa_flags |= IFF_UP;
		if (ip4_addr_isloopback(pIp4))
			pIfa->ifa_flags |= IFF_LOOPBACK;

		pSin->sin_family = AF_INET;
		pSin->sin_addr.s_addr = pIp4->addr;
		pIfa->ifa_addr = (struct sockaddr *)pSin;

		pIfa->ifa_next = NULL;

		if (pHead == NULL)
			pHead = pIfa;
		else
			pTail->ifa_next = pIfa;
		pTail = pIfa;
	}

	*ifap = pHead;
	return (pHead != NULL) ? 0 : -1;
}

static inline void freeifaddrs(struct ifaddrs *ifa)
{
	struct ifaddrs *p;

	while (ifa != NULL) {
		p = ifa;
		ifa = ifa->ifa_next;
		if (p->ifa_name != NULL)
			free(p->ifa_name);
		if (p->ifa_addr != NULL)
			free(p->ifa_addr);
		free(p);
	}
}

#endif /* _ALIOS_IFADDRS_H_ */
