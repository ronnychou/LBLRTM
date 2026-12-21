# here the following variables must be defined
# NCL netCDF lib location
# NCI netCDF include location
# ADDLIB any additional libs required by netCDF lib to compile
ADDLIB = 

NETCDF = yes
NCL = /Users/zrl/sci_lib/netcdf/lib
NCI = /Users/zrl/sci_lib/netcdf/include
INCLUDES:= -I. -I$(NCI) 

