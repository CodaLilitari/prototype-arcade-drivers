#!/usr/bin/env python3
"""Assembles the coin programs that are built into the drivers for Space Lords and Elimination.

They stand in for the sound programs, which aren't in the releases of the games. They make no
sound. They only count coins and answer command 3 of the main program with 2-bit counters, one
for each coin slot. The board of Gauntlet has four slots, and System 1 has three.

Prints the tables for the drivers in mame/src/mame/atari.
"""

ORG = 0xC000
# where the board has the commands, the coin switches and the answers, the bit of every coin slot,
# and what acknowledges the interrupt
BOARDS = {
    "spacelords.cpp": {"COMMAND": "$1010", "COINS": "$1020", "ANSWER": "$1000", "BITS": "$08,$04,$02,$01", "ACK": "STA $1830"},
    "elimination.cpp": {"COMMAND": "$1810", "COINS": "$1820", "ANSWER": "$1810", "BITS": "$01,$02,$04,$00", "ACK": ""}}
SRC = """
start:  SEI
        CLD
        LDX #$FF
        TXS
        LDA #$00
        LDX #$1F
clear:  STA $00,X
        DEX
        BPL clear
        LDA COMMAND    ; drop a command that came during the reset
loop:   LDA COINS      ; coin switches, active low
        EOR #$FF
        STA $01
        LDX #$00
slot:   LDA $01
        AND bits,X
        BNE closed
        STA $10,X
        BEQ next
closed: LDA $10,X
        CMP #$FF
        BEQ next
        INC $10,X
        LDA $10,X
        CMP #$08       ; closed eight times in a row: one coin
        BNE next
        LDA $00
        CLC
        ADC one,X
        AND field,X
        STA $02
        LDA field,X
        EOR #$FF
        AND $00
        ORA $02
        STA $00
next:   INX
        CPX #$04
        BNE slot
        LDY #$00       ; wait about a millisecond
wait:   DEY
        BNE wait
        ACK            ; the interrupt, which is not used
        JMP loop
nmi:    PHA
        LDA COMMAND     ; command from the main program
        CMP #$03
        BNE done
        LDA $00
        STA ANSWER
done:   PLA
irq:    RTI
bits:   .byte BITS
one:    .byte $01,$04,$10,$40
field:  .byte $03,$0C,$30,$C0
"""

IMP = {'SEI': 0x78, 'CLD': 0xD8, 'TXS': 0x9A, 'DEX': 0xCA, 'INX': 0xE8, 'DEY': 0x88, 'CLC': 0x18, 'PHA': 0x48, 'PLA': 0x68, 'RTI': 0x40}
REL = {'BPL': 0x10, 'BNE': 0xD0, 'BEQ': 0xF0}
OPS = {  # immediate, zero page, zero page X, absolute, absolute X
    'LDA': (0xA9, 0xA5, 0xB5, 0xAD, 0xBD), 'LDX': (0xA2, 0xA6, None, 0xAE, None), 'LDY': (0xA0, 0xA4, 0xB4, 0xAC, 0xBC),
    'STA': (None, 0x85, 0x95, 0x8D, 0x9D), 'EOR': (0x49, 0x45, 0x55, 0x4D, 0x5D), 'AND': (0x29, 0x25, 0x35, 0x2D, 0x3D),
    'ORA': (0x09, 0x05, 0x15, 0x0D, 0x1D), 'CMP': (0xC9, 0xC5, 0xD5, 0xCD, 0xDD), 'CPX': (0xE0, 0xE4, None, 0xEC, None),
    'ADC': (0x69, 0x65, 0x75, 0x6D, 0x7D), 'INC': (None, 0xE6, 0xF6, 0xEE, 0xFE), 'JMP': (None, None, None, 0x4C, None)}


def assemble(board):
    source = SRC
    for name, value in board.items():
        source = source.replace(name, value)
    labels = {}
    for run in (0, 1):
        out = bytearray()
        for line in source.split('\n'):
            line = line.split(';')[0].rstrip()
            if ':' in line:
                name, line = line.split(':', 1)
                labels[name.strip()] = ORG + len(out)
            part = line.split(None, 1)
            if not part:
                continue
            op, arg = part[0], part[1].strip() if len(part) > 1 else ''
            if op == '.byte':
                out += bytes(int(x[1:], 16) for x in arg.split(','))
            elif op in IMP:
                out.append(IMP[op])
            elif op in REL:
                rel = labels.get(arg, ORG) - (ORG + len(out) + 2)
                assert not run or -128 <= rel < 128
                out += bytes((REL[op], rel & 255))
            else:
                x = arg.endswith(',X')
                a = arg[:-2] if x else arg
                if a.startswith('#$'):
                    out += bytes((OPS[op][0], int(a[2:], 16)))
                elif a.startswith('$') and len(a) == 3:
                    out += bytes((OPS[op][2 if x else 1], int(a[1:], 16)))
                else:
                    v = int(a[1:], 16) if a.startswith('$') else labels.get(a, 0xFFFF)
                    out += bytes((OPS[op][4 if x else 3], v & 255, v >> 8))
    vectors = b"".join(labels[name].to_bytes(2, "little") for name in ("nmi", "start", "irq"))
    return bytes(out), vectors


def table(data):
    lines = [", ".join("0x%02x" % x for x in data[i:i + 16]) for i in range(0, len(data), 16)]
    return ",\n".join("\t" + line for line in lines)


if __name__ == "__main__":
    for driver, board in BOARDS.items():
        program, vectors = assemble(board)
        print(driver + "\nf_coin_program, at $C000:\n" + table(program))
        print("vectors, at $FFFA:\n" + table(vectors))
