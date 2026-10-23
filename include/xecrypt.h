// Adapted from https://github.com/emoose/ExCrypt
#ifndef XECRYPT_H_
#define XECRYPT_H_

#include <stdint.h>

// Structure of RSA & RC4-decrypted signature
// (Signature is RC4-encrypted using hash field as key, and then RSA privkey-encrypted)
typedef struct _XECRYPT_SIG
{
  uint64_t padding[28]; // zeroed
  uint8_t one; // 0x01
  uint8_t salt[10];
  uint8_t hash[20]; // SHA1(sig[0:8] | salt | data-hash)
  uint8_t end; // 0xBC
} XECRYPT_SIG;

// Base struct of all ExCrypt RSA keys
typedef struct _XECRYPT_RSA
{
  uint32_t num_digits;
  uint32_t pub_exponent;
  uint64_t reserved;
} XECRYPT_RSA;

typedef struct _XECRYPT_RSAPUB_1024
{
  XECRYPT_RSA rsa;
  uint64_t modulus[16];
} XECRYPT_RSAPUB_1024;

typedef struct _XECRYPT_RSAPUB_2048
{
  XECRYPT_RSA rsa;
  uint64_t modulus[32];
} XECRYPT_RSAPUB_2048;

#endif // XECRYPT_H_
