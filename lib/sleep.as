                    use       ../include/os9.d ; shared OS-9 service constants

__os9_sleep         EXPORT    ;         export sleep wrapper

_oserr              EXTERNAL  ; invalid required pointer
_osret              EXTERNAL  ;         common successful return helper

                    section   code      ; begin code section

__os9_sleep:
stk_os9_sleep_ret   equ       0         ; caller return address
stk_os9_sleep_ticksp equ       2         ; pointer to sleep tick count
                    pshs      y
                    ldy       stk_os9_sleep_ticksp+2,s ; required in/out pointer
                    beq       sleep_badaddr
                    ldx       ,y
                    os9       F_Sleep
                    stx       ,y        ; preserve the caller pointer across F$Sleep
                    puls      y
                    lbra      _osret
sleep_badaddr
                    puls      y
                    ldb       #210      ; E$BPAddr
                    lbra      _oserr

                    endsect   ;         end code section
