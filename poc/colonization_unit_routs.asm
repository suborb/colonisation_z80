;Some routines to search through the unit list

        defc    unit_tabl = 49152


                MODULE  search

                XDEF    search_unit_position



;Search through unit table looking for anything
;Entry   ix=addr of routine to do check
;Exit    If no unit nc
;        If   unit   c

.searc_unit
          ld   hl,unit_tabl
          ld   a,(unit_flag)
          bit  0,a
          jr   z,search_u2
          ld   hl,(unit_addr)
;At the first byte of a unit
.searc_u2 push hl
;Get number of bytes in this unit
          ld   a,(hl)
          rrca
          rrca
          rrca
          rrca
          and  15
          jr   nz,searc_u3
;It's the end of the table, get out of here...
          ld   hl,unit_flag
          res  0,(hl)
          and  a
          ret
.searc_u3 ld   b,a  ;b holds number of bytes
;Now, increment to position on map
          call jumpix
          jr   nz,searc_u9
;Okay, this has matched the position
          pop  hl
          push hl
;Store addr of next unit, set half search, out of here
.searc_u4 inc  hl
          djnz searc_u4
          ld   (unit_addr),hl
          ld   hl,unit_flags
          set  0,(hl)
          pop  hl
          scf
          ret
;It's no good, hop to next one now!!
.searc_u9 pop  hl
.searc_ua inc  hl
          djnz searc_ua
;Now on next position...
          jr   searc_u2
.jumpix   jp   (ix)

;Check for unit at position
;Entry   d=y,e=x
;Exit    nc=nomatch
;          c=match+hl=addr of unit

.search_unit_position
          ld   ix,unit_position
          jp   search_unit


;Check for unit at position ix routine
;Exit nz, no match, z=match
.unit_position
;Increment to x location
          inc  hl
          inc  hl
          inc  hl
          ld   a,e
          cp   (hl)
          ret  nz
          inc   hl
          ld   a,d
          cp   (hl)
          ret



;Flags for searching through units
;bit 0=half way through searching

.unit_flag     defb   0
.unit_addr     defw   0
