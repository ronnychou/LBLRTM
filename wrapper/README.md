# LBLRTM shared-library wrapper (`.so` / gfortran)

This directory turns the LBLRTM executable into a shared library that can be
loaded from Python with `ctypes` (or called from any C host) and invoked
in-process, without spawning a subprocess for every case.  The artifact is a
platform-generic `.so` on both macOS and Linux.  It is a thin shim in the
spirit of the RTTOV wrapper: LBLRTM still reads TAPE5 / TAPE3 / data files
from a working directory, but the call and its STOP are handled in-process.

## Files

| File | Purpose |
|---|---|
| `lblrtm_api.h` | Public C API (`lblrtm_run`, `lblrtm_version`, `lblrtm_last_message`). |
| `lblrtm_wrapper.c` | C shim: chdir into the run directory, invoke the gfortran program entry point (`_main` on macOS, `main` on ELF), intercept Fortran `STOP` with `setjmp`/`longjmp`, restore cwd. |
| `lblrtm_helper.f90` | Fortran helper `lblrtm_close_units()`: closes/flushes open units 7..999 after each run. |
| `exports.txt` | macOS Mach-O exported-symbol list: only the three API symbols are exported; `_main` and everything else stays library-internal. |
| `exports.map` | Linux ELF version script with the same three exported API symbols. |
| `Makefile` | Links `liblblrtm_sgl.so` and `liblblrtm_dbl.so` from the already built object files, selecting the export mechanism for the host OS. |

## Build

Prerequisite: the model objects must be built (they are compiled with `-fPIC`
by the `osxGNUsgl` / `osxGNUdbl` targets, and `blank_common.c` is compiled with
`-fPIC` too):

```sh
cd build
gmake -f make_lblrtm osxGNUsgl
gmake -f make_lblrtm osxGNUdbl
cd ../wrapper
make                 # -> liblblrtm_sgl.so, liblblrtm_dbl.so
make sgl             # only single precision
```

The netCDF library directory defaults to `/Users/zrl/sci_lib/netcdf/lib`
(same as `build/addlibs.inc`); override with `make NCL=/path/to/netcdf/lib`.
`make clean` removes the wrapper objects and `.so` artifacts (plus legacy
`.dylib` leftovers).

## C API

```c
#include "lblrtm_api.h"
char msg[LBLRTM_MSG_MAX];
int rc = lblrtm_run("/path/to/run_dir", msg, sizeof msg);
```

`run_dir` must contain `TAPE5` and the input files the case needs (`TAPE3`,
`xs/`, `FSCDXS`, `absco-ref_wv-mt-ckd.nc`, ...).  The process working directory
is switched to `run_dir` for the call and restored afterwards.

Return codes: `0` = Fortran STOP with the normal `LBLRTM EXIT` /
`LBLRTM EXIT; EOF ON TAPE 5` message (or a normal return from main); `1` =
Fortran STOP with another message (error STOP); `>1` = numeric STOP code;
`<0` = setup error (`-1` getcwd, `-2` chdir, `-3` restore cwd, `-100` nested
call).  `msg` always receives a NUL-terminated description.

## Python

```python
import ctypes
lib = ctypes.CDLL("/Users/zrl/model/rtm/aer/lblrtm/wrapper/liblblrtm_sgl.so")
lib.lblrtm_run.argtypes = [ctypes.c_char_p, ctypes.c_char_p, ctypes.c_size_t]
lib.lblrtm_run.restype = ctypes.c_int
msg = ctypes.create_string_buffer(512)
rc = lib.lblrtm_run(b"/path/to/run_dir", msg, len(msg))
print(rc, msg.value)
```

`lblrtm_toolkit.dylib` in the companion toolkit repository wraps this
(`LBLRTMLibrary`, `LBLRTMResult`) and adds a Python-side lock because the
wrapper is not thread-safe.

## Notes and limitations

- **Single-threaded**: LBLRTM uses global COMMON blocks and Fortran I/O state;
  calls must be serialised (the Python wrapper uses a `threading.Lock`).
- The gfortran program entry (`_main` on macOS, `main` on ELF) is called with
  `argc=1, argv={"lblrtm"}`; no TAPE5 from stdin or command-line options are
  supported.
- Only Fortran `STOP` (`_gfortran_stop_string` / `_gfortran_stop_numeric`) is
  caught.  Runtime errors raised inside libgfortran itself (e.g. "Bad value
  during integer read") still terminate the host process; validate inputs
  or run those cases in a subprocess.
- After `longjmp` every open Fortran unit 7..999 is closed, which flushes
  TAPE6/TAPE10/TAPE11/TAPE12/TAPE27 and allows the next call to reopen them in
  a different directory.  Units 5 and 6 (process stdin/stdout) are untouched.
- Repeated in-process calls with different TAPE5 inputs were verified against
  fresh executable runs: TAPE12 radiance/transmittance data are bit-identical
  (header date/time bytes differ), e.g. TBOUND 250 K then 300 K then 250 K in
  one process.
- Built and tested on macOS arm64 with Homebrew gfortran 16.2.0.  The ELF
  path uses the standard `main` entry point and `exports.map`; it has not been
  tested on a Linux host here.
