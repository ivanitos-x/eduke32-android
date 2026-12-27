// Derived from the RSA Data Security, Inc. MD4 Message-Digest Algorithm.
#include "md4.h"
extern "C" {
void AndroidMd4_once(const unsigned char *, unsigned int, unsigned char [16]);
void AndroidMd4_init(MD4_CTX *);
void AndroidMd4_block(MD4_CTX *, const unsigned char *, unsigned int);
void AndroidMd4_finish(unsigned char [16], MD4_CTX *);
void md4once(const unsigned char *block, unsigned int len, unsigned char digest[16]) { AndroidMd4_once(block, len, digest); }
void md4init(MD4_CTX *ctx) { AndroidMd4_init(ctx); }
void md4block(MD4_CTX *ctx, const unsigned char *block, unsigned int len) { AndroidMd4_block(ctx, block, len); }
void md4finish(unsigned char digest[16], MD4_CTX *ctx) { AndroidMd4_finish(digest, ctx); }
}
