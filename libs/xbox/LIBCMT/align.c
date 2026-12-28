/* Memory that begins on a line of 16, 32 ... bytes. In front of it stands the address that malloc gave.
   After the published source of the runtime (Visual C++ 7.0, crt/src/align.c), adapted. Copyright (c) 1989-2001, Microsoft Corporation. All rights reserved. */
#include "runtime.h"

#define IS_2_POW_N(X) (((X) & (X - 1)) == 0)
#define PTR_SZ sizeof(void *)

void *__cdecl _aligned_malloc(size_t size, size_t alignment)
{
    return _aligned_offset_malloc(size, alignment, 0);
}

/* The place `offset` bytes behind the beginning stands on the line. */
void *__cdecl _aligned_offset_malloc(size_t size, size_t align, size_t offset)
{
    unsigned int ptr, retptr, gap;

    if (!IS_2_POW_N(align)) {
        errno = EINVAL;
        return NULL;
    }
    if (offset >= size && offset != 0) {
        errno = EINVAL;
        return NULL;
    }
    align = (align > PTR_SZ ? align : PTR_SZ) - 1;
    gap = (0 - offset) & (PTR_SZ - 1);          /* so that the address in front stands on a line of 4 */
    if ((ptr = (unsigned int)malloc(PTR_SZ + gap + align + size)) == (unsigned int)NULL)
        return NULL;
    retptr = ((ptr + PTR_SZ + gap + align + offset) & ~align) - offset;
    ((unsigned int *)(retptr - gap))[-1] = ptr;
    return (void *)retptr;
}

void __cdecl _aligned_free(void *memblock)
{
    unsigned int ptr;

    if (memblock == NULL)
        return;
    ptr = (unsigned int)memblock;
    ptr = (ptr & ~(PTR_SZ - 1)) - PTR_SZ;       /* where the address of malloc stands */
    ptr = *((unsigned int *)ptr);
    free((void *)ptr);
}
