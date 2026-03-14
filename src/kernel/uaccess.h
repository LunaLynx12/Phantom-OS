#ifndef UACCESS_H
#define UACCESS_H

#include <stddef.h>
#include <stdint.h>

#define USER_BASE  0x2000000ull
#define USER_LIMIT 0x4000000ull

#define EFAULT (-14)

int user_ptr_valid(uintptr_t addr, size_t len);
int copy_from_user(void *dst, const void *usr, size_t n);
int copy_to_user(void *usr, const void *src, size_t n);

#endif
