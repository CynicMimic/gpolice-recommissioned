/* Replacing a file on Windows while another program has it open.
 *
 * Antivirus, backup and search programs open a file for a moment after it is
 * written. Until they close it, Windows refuses to replace it: a sharing
 * violation, or plain "access denied" from MoveFileExW. Linux has no such
 * refusal. A save must wait for them, but a real refusal (a read-only file, a
 * folder in the way) must still fail at once. C and C++, both games. */
#ifndef GP_WINDOWS_REPLACE_H
#define GP_WINDOWS_REPLACE_H
#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#define GP_FILE_BUSY_MS 2000u
typedef struct {ULONGLONG start;DWORD delay;} GPFileWait;
/* After a failed attempt: sleeps and returns 1 to try again, or returns 0 when
 * the error is not a busy file or two seconds have passed. */
static inline int gp_file_busy(GPFileWait *wait,DWORD error) {
    if(error!=ERROR_SHARING_VIOLATION && error!=ERROR_LOCK_VIOLATION && error!=ERROR_ACCESS_DENIED)return 0;
    const ULONGLONG now=GetTickCount64();
    if(!wait->delay){wait->start=now;wait->delay=5;}
    else if(now-wait->start>=GP_FILE_BUSY_MS)return 0;
    Sleep(wait->delay);
    if(wait->delay<80)wait->delay*=2;
    return 1;
}
/* MoveFileExW that waits for a busy target. The last error is that of the final attempt. */
static inline BOOL gp_move_file(const wchar_t *from,const wchar_t *to,DWORD flags) {
    GPFileWait wait={0,0};
    for(;;) {
        if(MoveFileExW(from,to,flags))return TRUE;
        const DWORD error=GetLastError(),kind=GetFileAttributesW(to);
        if(kind!=INVALID_FILE_ATTRIBUTES && (kind&(FILE_ATTRIBUTE_READONLY|FILE_ATTRIBUTE_DIRECTORY))) {
            SetLastError(error);return FALSE;
        }
        if(!gp_file_busy(&wait,error)){SetLastError(error);return FALSE;}
    }
}
#endif
#endif
