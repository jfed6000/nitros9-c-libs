                    IFDEF NITROS9_C3
                    use ../include/os9.d
                    use ../include/stdio.d
                    section code
_exit               EXPORT
__exit              EXPORT
__iob               EXTERNAL
_fclose             EXTERNAL
_exit:
                    pshs d,u
                    leau __iob,y
close_next:
                    ldd FILE_FLAG,u
                    bitb #_READ|_WRITE
                    beq close_skip
                    tfr u,d
                    lbsr _fclose
close_skip:
                    leau FILE_SIZE,u
                    leax __iob+FILE_SIZE*16,y
                    pshs u
                    cmpx ,s++
                    bne close_next
                    puls d,u
__exit:
                    os9 F_Exit
                    endsect
                    ELSE
                    use       ../include/os9.d ; shared OS-9 service constants

* CMOC names C's exit() _exit and C's _exit() __exit. exit() flushes every
* stream first (__tidyup, C's _tidyup) and leaves closing the paths to
* F$Exit; _exit() ends the process at once, as the C3 entry above does.
_exit               EXPORT    ;         export exit(): flush streams, then exit
__exit              EXPORT    ;         export _exit(): exit at once

__tidyup            EXTERNAL  ;         stdio/runtime cleanup hook

                    section   code      ; begin code section

_exit:
                    lbsr      __tidyup  ; flush every stream that has output waiting
__exit:
stk_exit_ret        equ       0         ; caller return address, unused because F$Exit does not return
stk_exit_status     equ       2         ; process exit status argument
                    ldd       stk_exit_status,s ; pass caller-supplied status to F$Exit
                    os9       F_Exit    ; terminate the current process

                    endsect   ;         end code section

                    ENDC
