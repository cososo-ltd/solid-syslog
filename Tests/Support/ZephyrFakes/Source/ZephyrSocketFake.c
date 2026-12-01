#include "ZephyrSocketFake.h"

#include <stddef.h>
#include <stdint.h>

#include <zephyr/net/net_ip.h>
#include <zephyr/net/socket.h>

enum
{
    SOCKET_FAKE_NO_HINTS = -1
};

static struct net_sockaddr_in socketFakeAnswerAddress;
static struct zsock_addrinfo socketFakeAnswer;
static uint32_t socketFakeLookupResult;
static int socketFakeLookupFamily = NET_AF_INET;
static int socketFakeLookupReturn;

static unsigned socketFakeGetAddrInfoCount;
static const char* socketFakeHost;
static const char* socketFakeService;
static int socketFakeHintsFamily = SOCKET_FAKE_NO_HINTS;
static unsigned socketFakeFreeAddrInfoCount;
static const struct zsock_addrinfo* socketFakeFreed;

void ZephyrSocketFake_Reset(void)
{
    socketFakeLookupResult = 0;
    socketFakeLookupFamily = NET_AF_INET;
    socketFakeLookupReturn = 0;
    socketFakeGetAddrInfoCount = 0;
    socketFakeHost = NULL;
    socketFakeService = NULL;
    socketFakeHintsFamily = SOCKET_FAKE_NO_HINTS;
    socketFakeFreeAddrInfoCount = 0;
    socketFakeFreed = NULL;
}

void ZephyrSocketFake_SetLookupResult(uint32_t address)
{
    socketFakeLookupResult = address;
}

void ZephyrSocketFake_SetLookupFamily(int family)
{
    socketFakeLookupFamily = family;
}

void ZephyrSocketFake_SetLookupReturn(int value)
{
    socketFakeLookupReturn = value;
}

unsigned ZephyrSocketFake_GetAddrInfoCallCount(void)
{
    return socketFakeGetAddrInfoCount;
}

const char* ZephyrSocketFake_LastHost(void)
{
    return socketFakeHost;
}

const char* ZephyrSocketFake_LastService(void)
{
    return socketFakeService;
}

int ZephyrSocketFake_LastHintsFamily(void)
{
    return socketFakeHintsFamily;
}

unsigned ZephyrSocketFake_FreeAddrInfoCallCount(void)
{
    return socketFakeFreeAddrInfoCount;
}

const struct zsock_addrinfo* ZephyrSocketFake_LastFreed(void)
{
    return socketFakeFreed;
}

int zsock_getaddrinfo(
    const char* host,
    const char* service,
    const struct zsock_addrinfo* hints,
    struct zsock_addrinfo** res
)
{
    socketFakeGetAddrInfoCount++;
    socketFakeHost = host;
    socketFakeService = service;
    socketFakeHintsFamily = (hints != NULL) ? hints->ai_family : SOCKET_FAKE_NO_HINTS;
    *res = NULL;
    if (socketFakeLookupReturn == 0)
    {
        socketFakeAnswerAddress.sin_family = (net_sa_family_t) socketFakeLookupFamily;
        socketFakeAnswerAddress.sin_port = 0;
        socketFakeAnswerAddress.sin_addr.s_addr = net_htonl(socketFakeLookupResult);
        socketFakeAnswer.ai_next = NULL;
        socketFakeAnswer.ai_family = socketFakeLookupFamily;
        socketFakeAnswer.ai_addrlen = sizeof(socketFakeAnswerAddress);
        socketFakeAnswer.ai_addr = (struct net_sockaddr*) &socketFakeAnswerAddress;
        *res = &socketFakeAnswer;
    }
    return socketFakeLookupReturn;
}

void zsock_freeaddrinfo(struct zsock_addrinfo* ai)
{
    socketFakeFreeAddrInfoCount++;
    socketFakeFreed = ai;
}
