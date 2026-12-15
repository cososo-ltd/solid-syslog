#ifndef BDDTARGETLOGGERTLS_H
#define BDDTARGETLOGGERTLS_H

#include <stdbool.h>

/* The test credentials, registered with Zephyr under the security tags
 * Kconfig gives the logger. A build without TLS registers nothing. */
void BddTargetLoggerTls_Register(void);

/* The settings the harness sends a TLS target. True where the name is one of
 * them and the image can honour the value. */
bool BddTargetLoggerTls_SetByName(const char* name, const char* value);

/* The device's own certificate and key, in an image whose Kconfig names a
 * client tag. */
void BddTargetLoggerTlsClient_Register(void);

/* Register one credential, saying so on the console where Zephyr refuses. */
void BddTargetLoggerTls_Add(int tag, int type, const char* pem, unsigned long size);

#endif /* BDDTARGETLOGGERTLS_H */
