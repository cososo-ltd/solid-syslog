#include "LwipNetdbFake.h"

#include <stddef.h>
#include <string.h>

#include "lwip/ip4_addr.h"
#include "lwip/sockets.h"

enum
{
    MAX_RECORDED_CALLS = 4
};

static unsigned getAddrInfoCallCount = 0U;
static int hintsFamilyOfCall[MAX_RECORDED_CALLS];
static int hintsFlagsOfCall[MAX_RECORDED_CALLS];
static int numericHostReturn = EAI_NONAME;
static const char* lastNodename = NULL;
static const char* lastServname = NULL;
static int lastHintsFamily = 0;
static int getAddrInfoReturn = 0;
static int familyWithNoAddress = AF_UNSPEC;
static int resultFamily = AF_INET;
static ip4_addr_t resultIp;
static u8_t resultIp6[16];
static u32_t resultScopeId = 0U;

static unsigned freeAddrInfoCallCount = 0U;
static const struct addrinfo* lastFreed = NULL;

/* The answer handed back by reference, standing in for the MEMP_NETDB entry the
   real lookup allocates. Static rather than allocated so a test that forgets to
   free leaks nothing; the free count is what the tests assert on instead. */
static struct addrinfo answer;
static struct sockaddr_storage answerSockaddr;

void LwipNetdbFake_Reset(void)
{
    getAddrInfoCallCount = 0U;
    (void) memset(hintsFamilyOfCall, 0, sizeof(hintsFamilyOfCall));
    (void) memset(hintsFlagsOfCall, 0, sizeof(hintsFlagsOfCall));
    numericHostReturn = EAI_NONAME;
    lastNodename = NULL;
    lastServname = NULL;
    lastHintsFamily = 0;
    getAddrInfoReturn = 0;
    familyWithNoAddress = AF_UNSPEC;
    resultFamily = AF_INET;
    ip4_addr_set_zero(&resultIp);
    (void) memset(resultIp6, 0, sizeof(resultIp6));
    resultScopeId = 0U;

    freeAddrInfoCallCount = 0U;
    lastFreed = NULL;

    (void) memset(&answer, 0, sizeof(answer));
    (void) memset(&answerSockaddr, 0, sizeof(answerSockaddr));
}

void LwipNetdbFake_SetIpv4Result(const char* literal)
{
    (void) ip4addr_aton(literal, &resultIp);
}

void LwipNetdbFake_SetIpv6Result(const uint8_t* address, uint32_t scopeId)
{
    (void) memcpy(resultIp6, address, sizeof(resultIp6));
    resultScopeId = scopeId;
    resultFamily = AF_INET6;
}

void LwipNetdbFake_SetResultFamily(int family)
{
    resultFamily = family;
}

void LwipNetdbFake_SetReturn(int value)
{
    getAddrInfoReturn = value;
}

void LwipNetdbFake_SetFamilyWithNoAddress(int family)
{
    familyWithNoAddress = family;
}

void LwipNetdbFake_SetNumericHostReturn(int value)
{
    numericHostReturn = value;
}

unsigned LwipNetdbFake_GetAddrInfoCallCount(void)
{
    return getAddrInfoCallCount;
}

int LwipNetdbFake_HintsFamilyOfCall(unsigned call)
{
    return (call < (unsigned) MAX_RECORDED_CALLS) ? hintsFamilyOfCall[call] : 0;
}

int LwipNetdbFake_HintsFlagsOfCall(unsigned call)
{
    return (call < (unsigned) MAX_RECORDED_CALLS) ? hintsFlagsOfCall[call] : 0;
}

const char* LwipNetdbFake_LastNodename(void)
{
    return lastNodename;
}

const char* LwipNetdbFake_LastServname(void)
{
    return lastServname;
}

int LwipNetdbFake_LastHintsFamily(void)
{
    return lastHintsFamily;
}

unsigned LwipNetdbFake_FreeAddrInfoCallCount(void)
{
    return freeAddrInfoCallCount;
}

const struct addrinfo* LwipNetdbFake_LastFreed(void)
{
    return lastFreed;
}

int lwip_getaddrinfo(const char* nodename, const char* servname, const struct addrinfo* hints, struct addrinfo** res)
{
    int flags = (hints != NULL) ? hints->ai_flags : 0;
    if (getAddrInfoCallCount < (unsigned) MAX_RECORDED_CALLS)
    {
        hintsFamilyOfCall[getAddrInfoCallCount] = (hints != NULL) ? hints->ai_family : 0;
        hintsFlagsOfCall[getAddrInfoCallCount] = flags;
    }
    getAddrInfoCallCount++;
    lastNodename = nodename;
    lastServname = servname;
    lastHintsFamily = (hints != NULL) ? hints->ai_family : 0;

    int result = ((flags & AI_NUMERICHOST) != 0) ? numericHostReturn : getAddrInfoReturn;
    if ((familyWithNoAddress != AF_UNSPEC) && (lastHintsFamily == familyWithNoAddress))
    {
        result = EAI_FAIL;
    }
    if (result == 0)
    {
        (void) memset(&answerSockaddr, 0, sizeof(answerSockaddr));
        if (resultFamily == AF_INET6)
        {
            struct sockaddr_in6* sin6 = (struct sockaddr_in6*) &answerSockaddr;
            sin6->sin6_family = AF_INET6;
            (void) memcpy(&sin6->sin6_addr, resultIp6, sizeof(resultIp6));
            sin6->sin6_scope_id = resultScopeId;
        }
        else
        {
            struct sockaddr_in* sin = (struct sockaddr_in*) &answerSockaddr;
            sin->sin_family = (u8_t) resultFamily;
            sin->sin_addr.s_addr = resultIp.addr;
        }
        answer.ai_family = resultFamily;
        answer.ai_addr = (struct sockaddr*) &answerSockaddr;
        answer.ai_addrlen = sizeof(answerSockaddr);
        *res = &answer;
    }
    else
    {
        *res = NULL;
    }
    return result;
}

void lwip_freeaddrinfo(struct addrinfo* ai)
{
    freeAddrInfoCallCount++;
    lastFreed = ai;
}
