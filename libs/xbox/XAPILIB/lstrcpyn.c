/* Copies a text of at most so many characters, the zero counted; a bad address gives NULL instead of an end of the program. Written from the program. */
typedef char *LPSTR;
typedef const char *LPCSTR;
#define NULL 0
#define EXCEPTION_EXECUTE_HANDLER 1

LPSTR __stdcall lstrcpynA(LPSTR lpString1, LPCSTR lpString2, int iMaxLength)
{
    LPCSTR pszFrom;
    LPSTR pszTo;

    __try {
        pszFrom = lpString2;
        pszTo = lpString1;
        if (iMaxLength) {
            while (iMaxLength && *pszFrom) {
                *pszTo++ = *pszFrom++;
                iMaxLength--;
            }
            if (iMaxLength) {
                *pszTo = 0;
            } else {                                 /* no room left: the last character gives way */
                pszTo--;
                *pszTo = 0;
            }
        }
        return lpString1;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return NULL;
    }
}
