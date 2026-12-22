#ifndef WOLFSSLFAKEPARSECERT_H
#define WOLFSSLFAKEPARSECERT_H

/* wolfSSL 5.9.6 changed the type of wc_ParseCert's last parameter. The fake
 * has a file for each signature, and the release it is compiled against
 * selects one. */
#define WOLFSSLFAKE_TYPED_MANAGER_RELEASE 0x05009006

int WolfSslFake_RecordParseCert(int type, int verify, void* cm);

#endif /* WOLFSSLFAKEPARSECERT_H */
