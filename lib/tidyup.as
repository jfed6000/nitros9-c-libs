                    IFDEF NITROS9_C3
                    section   code      ; begin code section

_tidyup             EXPORT    ;         export runtime cleanup hook

_tidyup:
stk_tidyup_ret      equ       0         ; caller return address
                    rts                 ; C3's exit closes the streams itself (cfinish.as)

                    endsect   ;         end current section
                    ELSE
* exit()'s cleanup, as c_reference/tidyup.c's: flush every stream. The
* loop is setbase.as's, which stores its address in __exitfl the first
* time a stream is set up; a program that never uses one links nothing of
* stdio here and has nothing to flush. (F$Exit closes the paths.)
* __tidyup is C's _tidyup, which exit() calls (cfinish.as, and CMOC's exit
* through setbase.as's destructors entry); _tidyup is tidyup().

__tidyup            EXPORT    ;         export exit's stream cleanup
_tidyup             EXPORT    ;         export tidyup() for programs
__exitfl            EXPORT    ;         export the flush hook setbase sets

                    section   bss       ; begin bss section
__exitfl            rmb       2         ; setbase's flush loop, 0 until a stream is used
                    endsect   ;         end bss section

                    section   code      ; begin code section

__tidyup:
_tidyup:
                    ldx       __exitfl,y ; flush loop, if any stream was set up
                    beq       L_tidyup_done ; none: nothing to flush
                    jmp       ,x        ; run it; it returns to our caller
L_tidyup_done       rts                 ; return

                    endsect   ;         end current section
                    ENDC
