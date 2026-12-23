/*
 * In-process C shim for LBLRTM (gfortran, .so shared library).
 *
 * This file, together with the already compiled LBLRTM object files and the
 * small Fortran helper in lblrtm_helper.f90, is linked into
 * liblblrtm_{sgl,dbl}.so.  It lets Python (ctypes) or any C host run a
 * complete LBLRTM case without spawning a separate process:
 *
 *   lblrtm_run("/path/with/TAPE5", msg, sizeof msg);
 *
 * The shim is intentionally thin:
 *  - the gfortran generated C entry point (_main) of the Fortran program is
 *    called through a shared-library-internal alias (the symbol is not exported);
 *  - Fortran STOP (gfortran _gfortran_stop_string / _gfortran_stop_numeric)
 *    is intercepted with setjmp/longjmp instead of terminating the host
 *    process; the message and an exit status are returned to the caller;
 *  - every Fortran unit opened by LBLRTM is closed (flushed) afterwards so
 *    TAPE6/TAPE10/TAPE11/TAPE12/TAPE27 are complete and a following call can
 *    reopen them in another working directory.
 *
 * Thread-safety: NOT thread-safe (LBLRTM keeps global COMMON blocks and
 * Fortran I/O state).  Callers must serialise calls; the Python wrapper does.
 * Runtime errors raised by libgfortran itself (e.g. bad formatted read)
 * still abort the process; only Fortran STOP is caught.
 */
#include <errno.h>
#include <limits.h>
#include <setjmp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "lblrtm_api.h"

static jmp_buf g_return;
static int g_active = 0;
static int g_stop_code = 0;
static char g_message[LBLRTM_MSG_MAX];

/* _main (Mach-O) / main (ELF) is the gfortran-generated C main() of the
 * Fortran program. */
#ifdef __APPLE__
extern int lblrtm_program_main(int argc, char **argv) __asm__("_main");
#else
extern int lblrtm_program_main(int argc, char **argv) __asm__("main");
#endif
/* Fortran helper: close/flush every open LBLRTM unit (7..999). */
extern void lblrtm_close_units_(void);

const char *
lblrtm_version(void)
{
    return "lblrtm-shared-1";
}

static void
set_message(const char *s, size_t len)
{
    size_t i0 = 0, i1;

    while (i0 < len && (s[i0] == ' ' || s[i0] == '\t'))
        i0++;
    i1 = len;
    while (i1 > i0 && (s[i1 - 1] == ' ' || s[i1 - 1] == '\t'))
        i1--;
    if (i1 - i0 >= sizeof(g_message))
        i1 = i0 + sizeof(g_message) - 1;
    memcpy(g_message, s + i0, i1 - i0);
    g_message[i1 - i0] = '\0';
}

static void
copy_message(char *message, size_t cap)
{
    if (message != NULL && cap > 0)
        snprintf(message, cap, "%s", g_message);
}

/* Called by the Fortran runtime for STOP <string>.  ABI (gfortran >= 8):
 *   void _gfortran_stop_string (const char *string, size_t len, bool quiet)
 * The caller is always the Fortran main program of this dylib. */
void
_gfortran_stop_string(const char *s, size_t len, int quiet)
{
    (void)quiet;
    if (!g_active) {
        if (s != NULL && len > 0)
            (void)!write(2, s, len);
        _exit(1);
    }
    if (s != NULL)
        set_message(s, len);
    else
        g_message[0] = '\0';
    /* Normal termination messages of LBLRTM are "LBLRTM EXIT" and
     * "LBLRTM EXIT; EOF ON TAPE 5".  Anything else is an error STOP. */
    g_stop_code = (strstr(g_message, "LBLRTM EXIT") != NULL) ? 0 : 1;
    longjmp(g_return, 1);
}

void
_gfortran_stop_numeric(int code, int quiet)
{
    (void)quiet;
    if (!g_active)
        _exit(code == 0 ? 0 : code);
    g_stop_code = code;
    snprintf(g_message, sizeof(g_message), "Fortran STOP %d", code);
    longjmp(g_return, 1);
}

int
lblrtm_run(const char *workdir, char *message, size_t message_cap)
{
    char oldcwd[PATH_MAX];
    int j;
    int rc;

    if (g_active) {
        if (message != NULL && message_cap > 0)
            snprintf(message, message_cap, "lblrtm_run: nested call is not allowed");
        return -100;
    }
    if (getcwd(oldcwd, sizeof(oldcwd)) == NULL) {
        if (message != NULL && message_cap > 0)
            snprintf(message, message_cap, "lblrtm_run: getcwd failed: %s", strerror(errno));
        return -1;
    }
    if (workdir != NULL && workdir[0] != '\0' && chdir(workdir) != 0) {
        int e = errno;
        if (message != NULL && message_cap > 0)
            snprintf(message, message_cap, "lblrtm_run: cannot chdir to %s: %s", workdir, strerror(e));
        return -2;
    }

    g_message[0] = '\0';
    g_stop_code = 0;
    g_active = 1;
    j = setjmp(g_return);
    if (j == 0) {
        char *argv[] = { (char *)"lblrtm", NULL };
        (void)lblrtm_program_main(1, argv);
        if (g_message[0] == '\0') {
            g_stop_code = 0;
            snprintf(g_message, sizeof(g_message), "LBLRTM returned from main");
        }
    }
    /* Either way, flush/close Fortran units before returning to the host. */
    g_active = 0;
    lblrtm_close_units_();
    rc = g_stop_code;
    if (chdir(oldcwd) != 0) {
        if (message != NULL && message_cap > 0)
            snprintf(message, message_cap, "lblrtm_run: cannot restore cwd %s: %s", oldcwd, strerror(errno));
        return -3;
    }
    copy_message(message, message_cap);
    return rc;
}

int
lblrtm_last_message(char *message, size_t message_cap)
{
    copy_message(message, message_cap);
    return (int)strlen(g_message);
}
