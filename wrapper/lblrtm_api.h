/*
 * Public C API of liblblrtm_{sgl,dbl}.dylib (see lblrtm_wrapper.c).
 *
 *   #include "lblrtm_api.h"
 *   char msg[LBLRTM_MSG_MAX];
 *   int rc = lblrtm_run("/path/to/run_dir", msg, sizeof msg);
 *
 * rc == 0 : Fortran STOP with a normal "LBLRTM EXIT" message, or the
 *           Fortran program returned from main.
 * rc == 1 : Fortran STOP with another message (error STOP).
 * rc >  1 : numeric STOP <code>.
 * rc <  0 : setup error (-1 getcwd, -2 chdir, -3 restore cwd, -100 nested).
 * The message buffer always receives a NUL-terminated description.
 */
#ifndef LBLRTM_API_H
#define LBLRTM_API_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

#define LBLRTM_MSG_MAX 512

/* Version string of the shim (not the LBLRTM model version). */
const char *lblrtm_version(void);

/* Run one LBLRTM case in `workdir` (which must contain TAPE5 and whatever
 * TAPE3 / xs / absco input the case needs).  The process cwd is restored.
 * NULL or "" runs in the current directory.  Callers must serialise calls;
 * see the thread-safety note above. */
int lblrtm_run(const char *workdir, char *message, size_t message_cap);

/* Copy the message of the most recent lblrtm_run into `message`. */
int lblrtm_last_message(char *message, size_t message_cap);

#ifdef __cplusplus
}
#endif

#endif /* LBLRTM_API_H */
