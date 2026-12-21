# Build shared libraries exposing LBLRTM to C / Python hosts (macOS, gfortran).
#
#   make -C wrapper            # both sgl and dbl
#   make -C wrapper sgl        # only liblblrtm_sgl.dylib
#
# Prerequisites: the Fortran objects in build/lblrtm_v12.17_OS_X_gnu_{sgl,dbl}.obj
# must exist (cd build && gmake -f make_lblrtm osxGNUsgl / osxGNUdbl).  The
# osxGNU* targets pass -fPIC (see build/makefile.common) and blank_common.c
# is compiled with -fPIC too (build/make_lblrtm), so the objects can be
# linked into a dylib.

ROOT     := $(abspath ..)
BUILD    := $(ROOT)/build
HERE     := $(abspath .)
OBJBUILD := $(HERE)/build
SGL_OBJ  := $(BUILD)/lblrtm_v12.17_OS_X_gnu_sgl.obj
DBL_OBJ  := $(BUILD)/lblrtm_v12.17_OS_X_gnu_dbl.obj
SGL_OBJS := $(wildcard $(SGL_OBJ)/*.o)
DBL_OBJS := $(wildcard $(DBL_OBJ)/*.o)

FC       ?= gfortran
CC       ?= cc
# Same netCDF location as build/addlibs.inc; override NCL on the make command
# line if netCDF lives elsewhere.
NCL      ?= /Users/zrl/sci_lib/netcdf/lib
LDLIBS   ?= -L$(NCL) -lnetcdff -lnetcdf

WRAPPER_OBJ := $(OBJBUILD)/lblrtm_wrapper.o
HELPER_OBJ  := $(OBJBUILD)/lblrtm_helper.o

all: sgl dbl

sgl: liblblrtm_sgl.dylib
dbl: liblblrtm_dbl.dylib

$(OBJBUILD):
	mkdir -p $(OBJBUILD)

$(WRAPPER_OBJ): lblrtm_wrapper.c lblrtm_api.h | $(OBJBUILD)
	$(CC) -O2 -fPIC -fno-common -Wall -I$(HERE) -c $< -o $@

$(HELPER_OBJ): lblrtm_helper.f90 | $(OBJBUILD)
	$(FC) -O2 -fPIC -c $< -o $@

liblblrtm_sgl.dylib: $(WRAPPER_OBJ) $(HELPER_OBJ) $(SGL_OBJS)
	@test -n "$(SGL_OBJS)" || (echo "missing $(SGL_OBJ)/*.o; build LBLRTM first" && false)
	$(FC) -shared -o $@ $(WRAPPER_OBJ) $(HELPER_OBJ) $(SGL_OBJS) $(LDLIBS) \
		-Wl,-exported_symbols_list,$(HERE)/exports.txt

liblblrtm_dbl.dylib: $(WRAPPER_OBJ) $(HELPER_OBJ) $(DBL_OBJS)
	@test -n "$(DBL_OBJS)" || (echo "missing $(DBL_OBJ)/*.o; build LBLRTM first" && false)
	$(FC) -shared -o $@ $(WRAPPER_OBJ) $(HELPER_OBJ) $(DBL_OBJS) $(LDLIBS) \
		-Wl,-exported_symbols_list,$(HERE)/exports.txt

clean:
	rm -rf $(OBJBUILD) liblblrtm_sgl.dylib liblblrtm_dbl.dylib

.PHONY: all sgl dbl clean
