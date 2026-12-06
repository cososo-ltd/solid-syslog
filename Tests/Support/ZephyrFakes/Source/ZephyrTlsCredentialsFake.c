#include "ZephyrTlsCredentialsFake.h"

#include <errno.h>
#include <stddef.h>

#include <zephyr/net/tls_credentials.h>

enum
{
    CREDENTIALS_FAKE_TAGS = 4,
    CREDENTIALS_FAKE_CERTIFICATE_BYTES = 567
};

static int credentialsFakeTag[CREDENTIALS_FAKE_TAGS];
static int credentialsFakeResult[CREDENTIALS_FAKE_TAGS];
static size_t credentialsFakeTagCount;
static unsigned credentialsFakeGetCount;
static size_t credentialsFakeRoom;
static int credentialsFakeType;

void ZephyrTlsCredentialsFake_Reset(void)
{
    credentialsFakeTagCount = 0;
    credentialsFakeGetCount = 0;
    credentialsFakeRoom = 0;
    credentialsFakeType = 0;
}

void ZephyrTlsCredentialsFake_SetCaResult(int tag, int result)
{
    if (credentialsFakeTagCount < (size_t) CREDENTIALS_FAKE_TAGS)
    {
        credentialsFakeTag[credentialsFakeTagCount] = tag;
        credentialsFakeResult[credentialsFakeTagCount] = result;
        credentialsFakeTagCount++;
    }
}

unsigned ZephyrTlsCredentialsFake_GetCallCount(void)
{
    return credentialsFakeGetCount;
}

size_t ZephyrTlsCredentialsFake_LastGetRoom(void)
{
    return credentialsFakeRoom;
}

int ZephyrTlsCredentialsFake_LastGetType(void)
{
    return credentialsFakeType;
}

int tls_credential_get(sec_tag_t tag, enum tls_credential_type type, void* cred, size_t* credlen)
{
    int result = -ENOENT;
    (void) cred;
    credentialsFakeGetCount++;
    credentialsFakeRoom = *credlen;
    credentialsFakeType = (int) type;
    for (size_t index = 0; index < credentialsFakeTagCount; index++)
    {
        if (credentialsFakeTag[index] == tag)
        {
            result = credentialsFakeResult[index];
        }
    }
    if (result == -EFBIG)
    {
        /* As Zephyr does: the room the credential would have needed. */
        *credlen = (size_t) CREDENTIALS_FAKE_CERTIFICATE_BYTES;
    }
    return result;
}
