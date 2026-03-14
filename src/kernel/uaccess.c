#include "kernel/uaccess.h"

/* Range-only check; full PTE checks live in usercopy.c */
int user_ptr_valid(uintptr_t addr, size_t len)
{
    if (len == 0)
        return 1;
    if (addr < USER_BASE)
        return 0;
    if (addr >= USER_LIMIT)
        return 0;
    if (len > USER_LIMIT - USER_BASE)
        return 0;
    if (addr + len < addr)
        return 0;
    if (addr + len > USER_LIMIT)
        return 0;
    return 1;
}
