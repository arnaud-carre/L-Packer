; Library prefix for the generated Amiga depackers (L-Packer -library).
; Assemble with: vasmm68k_mot -m68000 -Fbin -no-opt -o prefix.bin amiga_library.asm
; The bytes are embedded in bootstrap.cpp; normal builds need no assembler.
;
; RAMLIB calls the first segment when no Resident tag is visible in the
; loaded file, with the segment list BPTR in A0. Refuse ordinary CLI
; execution, where A0 is the argument pointer instead.
;
; The unchanged depacker follows this prefix. Its first instruction,
; movem.l d0/a0,-(sp), saves the segment list. L-Packer redirects the
; depacker's exit (movem.l (sp)+,a0-a1 / movem.l (sp)+,d0/a0 / jmp (a1))
; to "finish", and adjusts the depacker's two "lea <start>(pc)" segment
; list references to address this prefix's first byte instead.
lib_entry:
        lea     lib_entry-4(pc),a1  ; segment link before the hunk
        move.l  a0,d0
        lsl.l   #2,d0
        cmpa.l  d0,a1
        beq.s   initialize
        moveq   #-1,d0
        rts
; Stack: 2nd hunk, 1st hunk, D0, A0 = segment list, d2-d7/a2-a6, return.
; L-Packer patches the stack displacement (4 for a Resident in the first
; hunk, 0 for the second) and the Resident offset within that hunk.
finish:
        movea.l 4(sp),a1
        adda.l  #$12345678,a1
        move.l  12(sp),d1       ; segment list for the library's expunge
        lea     16(sp),sp
        movea.l 4.w,a6
        jsr     -102(a6)        ; InitResident(A1=Resident, D1=segList)
        movem.l (sp)+,d2-d7/a2-a6
        rts                     ; D0 = library base or 0
initialize:
        movem.l d2-d7/a2-a6,-(sp)
depacker:
