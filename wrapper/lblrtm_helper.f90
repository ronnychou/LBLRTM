! Helper for the LBLRTM shared-library wrapper (lblrtm_wrapper.c).
! Closes (and therefore flushes) every Fortran unit opened by LBLRTM.
! Units 5 and 6 (process stdin/stdout/stderr) are deliberately left alone;
! LBLRTM itself uses units 55 (TAPE5) and 66 (TAPE6).
subroutine lblrtm_close_units()
  implicit none
  integer :: i, ios
  logical :: opened

  do i = 7, 999
     inquire(unit=i, opened=opened)
     if (opened) close(i, iostat=ios)
  end do
end subroutine lblrtm_close_units
