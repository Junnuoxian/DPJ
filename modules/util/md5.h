#ifndef DEMO_MD5_H
#define DEMO_MD5_H

#include <stddef.h>
#include <stdint.h>

/*
 * Pointer preconditions: result/expected are non-NULL; input is non-NULL when
 * size is nonzero. Violating these compatibility-API preconditions is invalid.
 */
void demo_md5_digest(const uint8_t *input, size_t size, uint8_t result[16]);
int demo_md5_verify(const uint8_t *input, size_t size,
                    const uint8_t expected[16]);

#endif
