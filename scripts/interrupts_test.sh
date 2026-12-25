#!/usr/bin/env bash
# Boot the ISO headless, type shell commands with the QEMU monitor (sendkey) and
# check the KFS-4 requirements on the screen and in the CPU state.
set -euo pipefail

ISO="${1:-kfs.iso}"
WAIT="${WAIT:-4}"

# Colors only on a terminal, and not with NO_COLOR=1 / TERM=dumb.
if [ -t 1 ] && [ -z "${NO_COLOR:-}" ] && [ "${TERM:-}" != "dumb" ]; then
    C_OK=$'\e[32m'; C_FAIL=$'\e[31m'; C_RESET=$'\e[0m'
else
    C_OK=""; C_FAIL=""; C_RESET=""
fi

# Monitor commands for one argument of session():
#   @<key>      one QEMU key (e.g. @ctrl-c), no Enter
#   @sleep <n>  wait n seconds
#   %<text>     type the text without Enter
#   <text>      type the text, then Enter
# Text: lowercase letters, digits and spaces.
keys() {
    local s="$1" enter=1 i c
    case "$s" in
        "@sleep "*) sleep "${s#@sleep }"; return ;;
        @*)         echo "sendkey ${s#@}"; sleep 0.2; return ;;
        %*)         s="${s#%}"; enter=0 ;;
    esac
    for ((i = 0; i < ${#s}; i++)); do
        c="${s:i:1}"
        if [ "$c" = " " ]; then c=spc; fi
        echo "sendkey $c 20"
        sleep 0.06
    done
    if [ "$enter" = 1 ]; then echo "sendkey ret 20"; sleep 0.3; fi
}

# Boot once, run every argument through keys(), then dump the CPU and the screen.
session() {
    { sleep "$WAIT"
      for arg in "$@"; do keys "$arg"; done
      sleep 1
      echo "info registers"; echo "info pic"; echo "xp /2000xh 0xb8000"; echo "quit"; } \
        | qemu-system-i386 -cdrom "$ISO" -display none -monitor stdio 2>/dev/null \
        | tr -d '\r'
}

# Text of the screen: keep the low byte (ASCII) of every cell of the xp dump.
# Plain POSIX awk (no gawk strtonum): works with the macOS awk too.
screen_text() {
    grep -E '^0*b8[0-9a-f]*:' | awk '
        function hexbyte(h,    v) {
            h = tolower(substr(h, length(h) - 1))
            v = (index("0123456789abcdef", substr(h, 1, 1)) - 1) * 16
            return v + index("0123456789abcdef", substr(h, 2, 1)) - 1
        }
        { for (i = 2; i <= NF; i++) { v = hexbyte($i); s = s sprintf("%c", (v >= 32 && v < 127) ? v : 32) } }
        END { for (r = 0; r < 25; r++) print substr(s, r * 80 + 1, 80) }'
}

fail=0
check() {   # check <description> <text> <extended regex>
    if grep -Eq -- "$3" <<< "$2"; then
        echo "${C_OK}[ok]${C_RESET}   $1"
    else
        echo "${C_FAIL}[FAIL]${C_RESET} $1"
        echo "$2" | grep -vE '^0*b8[0-9a-f]*:|^ *$' | sed 's/^/       | /' || true
        fail=1
    fi
}

# ------------------------------------------------------- IDT and exceptions --
out=$(session "clear" "fault bp" "fault of" "int 66" "int 13" "int 32")
scr=$(screen_text <<< "$out")
check "IDT loaded: 256 gates (limit 0x7ff)"      "$out" '^IDT= +[0-9a-f]{8} 000007ff'
check "breakpoint is a trap: execution resumes"  "$scr" '^resumed after int3'
check "overflow is a trap: execution resumes"    "$scr" '^resumed after into'
check "software interrupt returns (int 0x42)"    "$scr" '^back from int 0x42'
check "int refused on an error code vector"      "$scr" '^int 0x0d .*refused'
check "int refused on a hardware vector (IRQ 0)" "$scr" '^int 0x20 .*refused'
check "PIC 1 moved: IRQ 0-7 at 0x20"             "$out" '^pic0: .*irq_base=20'
check "PIC 2 moved: IRQ 8-15 at 0x28"            "$out" '^pic1: .*irq_base=28'
check "timer open, every interrupt ended (EOI)"  "$out" '^pic0: .*imr=[0-9a-f][02468ace] isr=00'

out=$(session "clear" "idt" "fault gp")
scr=$(screen_text <<< "$out")
check "idt shows the timer and its count"        "$scr" '^0x20 .* [1-9][0-9]* +Timer'
check "#GP is caught with its error code"        "$scr" 'exception 0x0d: General protection fault \(error code 0x38\)'
check "fault stops the CPU, interrupts off"      "$out" 'EFL=[0-9a-f]*[014589cd][0-9a-f]{2} .*HLT=1'

# -------------------------------------------------------------------- timer --
out=$(session "clear" "uptime" "@sleep 1" "uptime")
scr=$(screen_text <<< "$out")
check "uptime shows the time since boot"         "$scr" '^up [0-9]+\.[0-9]{2} s \([0-9]+ ticks\)'
# More than 1 s between the two: at least 80 ticks at 100 Hz (36 or less at the BIOS speed).
passed=$(awk '/^up /{ gsub(/[^0-9]/, "", $4); t[n++] = $4 } END { print t[1] - t[0] }' <<< "$scr")
check "about 100 ticks per second"               "ticks between the two: $passed" ': ([89][0-9]|[1-9][0-9]{2})$'

if [ "$fail" -ne 0 ]; then
    exit 1
fi
echo "${C_OK}[PASS]${C_RESET} KFS-4 interrupts"
