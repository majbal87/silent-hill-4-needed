/* Closes all streams but stdin, stdout and stderr.
   After the published source of the runtime (Visual C++ 7.0, crt/src/closeall.c), adapted. Copyright (c) 1985-2001, Microsoft Corporation. All rights reserved. */
#include "runtime.h"

int __cdecl _fcloseall(void)
{
    int count = 0;
    int i;

    _lock(_IOB_SCAN_LOCK);
    __try {
        for (i = 3; i < _nstream; i++) {
            if (__piob[i] != NULL) {
                if (inuse((FILE *)__piob[i]) && fclose(__piob[i]) != EOF)
                    count++;
                if (i >= _IOB_ENTRIES) {
                    free(__piob[i]);
                    __piob[i] = NULL;
                }
            }
        }
    } __finally {
        _unlock(_IOB_SCAN_LOCK);
    }
    return count;
}
