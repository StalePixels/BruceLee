; Cells of 8 x 8 pixels on Layer 2. In C, with the same names:
;
;   void rows_over(void)
;   {
;       uint8_t *to = put_to, n = put_rows, k;
;       const uint8_t *from = put_from;
;       do {
;           for (k = 8; k; --k, ++to, ++from)
;               if (*from != 227)
;                   *to = *from;
;           to += 248;
;       } while (--n);
;   }
;
; rows_copy is the same without the test. rows_back copies 8 rows from
; put_to + 0x2000, where both places have rows of 256 bytes.
; Each keeps IX and IY, and changes AF, BC, DE and HL.

SECTION BANK_17

PUBLIC _rows_over, _rows_copy, _rows_back
PUBLIC _put_to, _put_from, _put_rows

_rows_over:
    ld hl,(_put_from)
    ld de,(_put_to)
    ld a,(_put_rows)
over_row:
    ex af,af'
    ld bc,8
    ld a,227
    ldirx
    add de,248
    ex af,af'
    dec a
    jr nz,over_row
    ret

_rows_copy:
    ld hl,(_put_from)
    ld de,(_put_to)
    ld a,(_put_rows)
copy_row:
    ldi
    ldi
    ldi
    ldi
    ldi
    ldi
    ldi
    ldi
    add de,248
    dec a
    jr nz,copy_row
    ret

_rows_back:
    ld hl,(_put_to)
    ld d,h
    ld e,l
    ld a,h
    add a,0x20
    ld h,a
    ld a,8
back_row:
    ldi
    ldi
    ldi
    ldi
    ldi
    ldi
    ldi
    ldi
    add de,248
    add hl,248
    dec a
    jr nz,back_row
    ret

_put_to:    defs 2
_put_from:  defs 2
_put_rows:  defs 1
