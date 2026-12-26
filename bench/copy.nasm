; copy_words: copies 16 * R3 words from R1 to R2, 16 to a pass, as nice_cpu's
; nice_bitmap_copy does, which copies only the 20480 words of the bitmap
; mode. R3 is not 0. Uses R1-R3 and the flags. nice_cpu's issue #259 plans
; nice_hires_copy, which can take its place.
                .ALIGN  2
_copy_words
                MOVE    @R2++, @R1++
                MOVE    @R2++, @R1++
                MOVE    @R2++, @R1++
                MOVE    @R2++, @R1++
                MOVE    @R2++, @R1++
                MOVE    @R2++, @R1++
                MOVE    @R2++, @R1++
                MOVE    @R2++, @R1++
                MOVE    @R2++, @R1++
                MOVE    @R2++, @R1++
                MOVE    @R2++, @R1++
                MOVE    @R2++, @R1++
                MOVE    @R2++, @R1++
                MOVE    @R2++, @R1++
                MOVE    @R2++, @R1++
                MOVE    @R2++, @R1++
                DEC[M]  R3, R3
        ?!Z     JMPR    _copy_words
                RET
