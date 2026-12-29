/* What an update file is, whether it is ours, and the new program made from it. No console code in here, so a PC can test all of it.
   Update file: 256 bytes of facts, 384 bytes of signature over them (RSA-3072, SHA-256, PKCS#1 v1.5), then the patch, gzipped:
     0 "COU1"   4 format, 1   8 build number   12 version, 20 characters, ended by a zero
     32 size of the original   36 size of the new file   40 size of the gzipped patch   44 size of the patch
     48 SHA-256 of the original   80 of the new file   112 of the gzipped patch   144 of up to three other originals that give
     the same file   240 zeros
   All numbers little endian. The patch itself is the web page's: "COP1", see patcher/make_patch.py. */
#ifndef UPDATE_PATCH_H
#define UPDATE_PATCH_H
#include <stdint.h>
#include <stddef.h>

enum { FACTS = 256, SIGNATURE = 384, HEAD = FACTS + SIGNATURE, LARGEST = 16 << 20 };

typedef enum { U_OK, U_DAMAGED, U_SIGNATURE, U_FORMAT, U_ORIGINAL, U_DATA, U_MEMORY, U_RESULT } u_result;

struct update { uint32_t build, from_size, to_size, data_size, ops_size; char version[20]; uint8_t from_sha[32], to_sha[32], data_sha[32], also_sha[3][32]; };

struct sha { uint32_t h[8]; uint64_t n; uint8_t b[64]; };
void sha_start(struct sha *);
void sha_add(struct sha *, const void *, size_t);
void sha_end(struct sha *, uint8_t out[32]);
void sha_of(const void *, size_t, uint8_t out[32]);

/* is the head signed by us, and sane? U_FORMAT: ours, but for updaters newer than this one */
u_result update_head(const uint8_t head[HEAD], struct update *);
/* is this the digest of an original the update can be made from? */
int update_from(const struct update *, const uint8_t sha[32]);
/* the original and the gzipped patch -> the new file, checked; update_free() it */
u_result update_make(const struct update *, const uint8_t *from, size_t from_size, const uint8_t *data, uint8_t **to);
const char *u_text(u_result);
#endif
