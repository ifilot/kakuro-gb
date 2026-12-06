;; SPDX-License-Identifier: GPL-3.0-only
;; flash_cmd.s -- SST39SF0x0 commands, run from work RAM: flash.c copies
;; flash_code to flash_ram, which is as large as it.
;;
;; While the flash erases, programs or shows its ID, a read returns status
;; bits instead of code, so nothing may run from ROM until it is done: the
;; caller disables interrupts, and between flash_code and flash_code_end
;; there are only relative jumps (JR), no CALL or JP.
;;
;; In:  fl_cmd   0x90 read the ID into fl_id[0..1]
;;               0x80 erase the 4 KiB sector at fl_addr
;;               0xA0 program fl_len (1-255) bytes from fl_src to fl_addr
;;      fl_addr  an address in 0x4000-0x7FFF, in the bank selected
;; Out: fl_status 0 done, 1 the flash stayed busy (about 1 s), 2 a byte
;;               read back wrong (fl_addr points at it)
;;
;; The caller selects an odd bank: 0x5555 lies in the banked area and needs
;; flash A14 = 1 (the flash decodes A0-A14 for its commands). 0x2AAA is
;; outside the CPLD's bank register (0x2000-0x27FF), so it reaches the flash.

        .module flash_cmd

        .globl  _fl_cmd, _fl_addr, _fl_src, _fl_len, _fl_id, _fl_status

        .area   _DATA

_flash_ram::
        .ds     _flash_code_end - _flash_code

        UNLOCK1 = 0x5555
        UNLOCK2 = 0x2AAA

        .macro  UNLOCK
        ld      a, #0xAA
        ld      (UNLOCK1), a
        ld      a, #0x55
        ld      (UNLOCK2), a
        .endm

        .area   _CODE

_flash_code_size::
        .dw     _flash_code_end - _flash_code

_flash_code::
        ld      hl, #_fl_addr
        ld      a, (hl+)
        ld      h, (hl)
        ld      l, a                    ; HL = the flash address
        ld      a, (_fl_src)
        ld      e, a
        ld      a, (_fl_src + 1)
        ld      d, a                    ; DE = the bytes to program
        ld      a, (_fl_len)
        ld      b, a                    ; B = how many
        ld      a, (_fl_cmd)
        cp      #0x90
        jr      z, 7$
        cp      #0xA0
        jr      z, 1$

        UNLOCK                          ; erase: 0x80, then the sector
        ld      a, #0x80
        ld      (UNLOCK1), a
        UNLOCK
        ld      a, #0x30
        ld      (hl), a
        jr      2$

1$:     UNLOCK                          ; program the byte at DE
        ld      a, #0xA0
        ld      (UNLOCK1), a
        ld      a, (de)
        ld      (hl), a

2$:     push    de                      ; busy while DQ6 toggles
        ld      de, #0
3$:     ld      a, (hl)
        ld      c, a
        ld      a, (hl)
        xor     c
        and     #0x40
        jr      z, 4$
        dec     de
        ld      a, d
        or      e
        jr      nz, 3$
        pop     de
        ld      a, #1
        jr      6$
4$:     pop     de
        ld      a, (_fl_cmd)
        cp      #0x80
        jr      z, 5$                   ; erased
        ld      a, (de)
        cp      (hl)
        jr      nz, 8$
        inc     de
        inc     hl
        dec     b
        jr      nz, 1$
5$:     xor     a
6$:     ld      (_fl_status), a
        ret

7$:     UNLOCK                          ; ID mode: maker, then device
        ld      a, #0x90
        ld      (UNLOCK1), a
        ld      a, (0x0000)
        ld      (_fl_id), a
        ld      a, (0x0001)
        ld      (_fl_id + 1), a
        ld      a, #0xF0                ; back to reading
        ld      (UNLOCK1), a
        xor     a
        jr      6$

8$:     ld      a, l                    ; where it went wrong
        ld      (_fl_addr), a
        ld      a, h
        ld      (_fl_addr + 1), a
        ld      a, #2
        jr      6$
_flash_code_end::
