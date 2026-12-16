#!/usr/bin/env python3
"""OUR image's whole power-on in the emulator: the core, a system patch that waits (--patch: a made-up change of the
running system, put in the stage and the journal as the updater does), the system's start, then the main loop.

    python emu/boot_chain.py --isa ../pi32v2-isa [--patch] [--ticks 3] [--held] [--serve [--ext FILE] [--equals]]

Keys up (--held: PTT-A + = down, so the update mode must start). The flash functions, which drive the flash controller
the emulator lacks, are Python here: the same calls, on a raw flash image with the stored bytes encrypted.
--serve: then the main loop goes on, with stdin's lines as bytes from the cable and what the radio sends on stdout
(tests/settings_emu.mjs drives the remote link's settings that way); the external flash is a blank one, or FILE.
--lcd: with --serve, the display is drawn (slower), and the line LCD prints #lcd, the emulated milliseconds and the
128x128 screen as RGB565 hex, or same when nothing changed since the last LCD. emu/ui_sim.py shows it in a browser with a keypad.
"""
import argparse
import os
import struct
import sys
import zlib

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(ROOT, 'tools'))
import aes
import uv5r_emu as E  # noqa: E402
import mkpatch as P  # noqa: E402
from fm_cost import symbols  # noqa: E402
from jl_ufw_unpack import jl_crypt  # noqa: E402

APP, APP_END = 0x4000, 0x7C000             # flash.bin (its app area at 0x3000) sits at flash 0x1000


def crypt(at, b):
    return b''.join(jl_crypt(b[o:o + 32], 0xB50F ^ ((at + o - APP >> 2) & 0xFFFF)) for o in range(0, len(b), 32))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--isa', default=os.path.join(os.path.dirname(ROOT), 'pi32v2-isa'))
    ap.add_argument('--dir', default=os.path.join(ROOT, 'build', 'fw'))
    ap.add_argument('--tools', default=os.environ.get('PI32V2_TOOLS', 'E:/toolchains/pi32v2-llvm/bin'), help='pi32v2-llvm bin folder (default: PI32V2_TOOLS)')
    ap.add_argument('--patch', action='store_true')
    ap.add_argument('--held', action='store_true')
    ap.add_argument('--equals', action='store_true')
    ap.add_argument('--ticks', type=int, default=3)
    ap.add_argument('--serve', action='store_true')
    ap.add_argument('--ble-link', action='store_true', help='with --serve: model Bluetooth monitor input; UART hex injects wired data')
    ap.add_argument('--uart-hex', action='store_true', help='with --serve: exchange wired bytes as UART / #uart-out hex lines')
    ap.add_argument('--bt', action='store_true', help='with --serve: Bluetooth goes on and off, with nothing behind it')
    ap.add_argument('--ext')
    ap.add_argument('--calib', action='store_true', help='with --serve: a made-up transmit calibration, so that it transmits')
    ap.add_argument('--ptt-no-pulls', action='store_true', help='model lost paddle pull-ups at startup and trace CW sidetone')
    ap.add_argument('--texts', action='store_true', help='with --serve: what is printed, and the power-hold latch (PB10), as event lines')
    ap.add_argument('--update-draw', action='store_true', help='trace and check the patch progress bar, or trace the live bar with --serve')
    ap.add_argument('--lcd', action='store_true', help='with --serve: the display is drawn, and LCD prints the screen')
    ap.add_argument('--boot-lcd', action='store_true', help='with --serve: capture the LCD before the first main loop tick')
    ap.add_argument('--boot-adc', type=int, choices=range(1024), metavar='0-1023', help='initial battery ADC reading')
    ap.add_argument('--boot-watch', type=int, choices=range(1, 5), help='with --serve: hold a watch-mode digit at startup')
    ap.add_argument('--pins', action='store_true', help='with --serve: changes of the lamp/backlight/LED pins and the P33 red LED, as event lines')
    ap.add_argument('--drop', type=lambda x: int(x, 16), help='a module address to leave empty')
    ap.add_argument('--add', action='append', default=[], metavar='ADDR=FILE', help='a module put into the flash at an address')
    ap.add_argument('--limit', type=int, default=120_000_000)
    a = ap.parse_args()
    if a.boot_lcd and not a.serve:
        ap.error('--boot-lcd requires --serve')
    a.lcd = a.lcd or a.boot_lcd
    nm = os.path.join(a.tools, 'llvm-nm')
    binf = os.path.join(a.dir, 'firmware.bin')
    core, sysm = symbols(nm, os.path.join(a.dir, 'core', 'core.elf')), symbols(nm, os.path.join(a.dir, 'firmware.elf'))
    image = open(binf, 'rb').read()
    if a.drop:
        o = a.drop - 0x01E00100
        image = image[:o] + bytes([255]) * 64 + image[o + 64:]
    for x in a.add:
        at, f = x.split('=', 1)
        o, d = int(at, 16) - 0x01E00100, open(f, 'rb').read()
        image = image[:o] + b'\xFF' * (o - len(image)) + d + image[o + len(d):]
    m = E.Machine(a.isa, binf, log=lambda s: None)
    xip = bytearray(b'\xFF' * 0x100 + image)
    xip += b'\xFF' * (APP_END - APP - len(xip))
    m.bus.flash = xip
    nor = m.bus.nor
    n = 0x100 + len(image) + 31 & ~31
    nor[APP:APP + n] = crypt(APP, bytes(xip[:n]))
    nor[APP + n:APP_END] = b'\xFF' * (APP_END - APP - n)          # the rest is erased, as stored
    xip[n:] = crypt(APP + n, bytes(nor[APP + n:APP_END]))
    old = P.system_of(image)
    want = old
    if a.patch:
        new = bytearray(old)
        end = P.head_of(old)['end'] - P.SYSTEM + 31 & ~31
        new[24:32] = b'PATCHED!'                      # its build name, and what follows the image: nothing that runs
        for at in range(end, P.SYS_LEN - 64, 0x400):
            new[at:at + 64] = b'PATCHED!' * 8
        want = bytes(new[:P.SYS_LEN])
        data, i = P.make(old, want)
        fl = lambda x: x - 0x01E00000 + APP
        h = struct.pack('<8I', 0x314A554F, i['layout'], i['kind'], i['steps'], i['len'], i['crc'], i['old'], i['new']) + bytes(28)
        h += struct.pack('<I', zlib.crc32(h))
        waiting_patch = data
        nor[fl(0x01E69000):fl(0x01E69000) + 64] = h
        print('a patch of %d bytes, %d sectors, waits' % (len(data), i['steps']))
    state = {'sym': core, 'ticks': 0, 'what': ''}
    cpu, bus, p = m.cpu, m.bus, m.periph
    region = bus._region
    bus._region = lambda x: (bus.ram, x - 0x02000000) if state['sym']['__ramfunc_start'] <= x < state['sym']['__ramfunc_end'] else region(x)
    outside = []

    def ret(v=0):
        cpu.R[0] = v
        cpu.pc = cpu.rets

    core_bar, core_pc = [], []
    ext_image = open(a.ext, 'rb').read() if a.ext else b''

    def core_fill(c):
        x, y, w, h = (c.R[i] & 255 for i in range(4))
        if y == 58 and h == 8:
            core_bar.append((x, w))

    def core_text(c):
        if a.patch and a.update_draw and c.R[1] & 255 == 49 and c.R[2] & 255 == 70:
            core_pc.append(int(bus.read(c.R[0], 3)))
        if a.texts:
            msg = bus.read(c.R[0], 22).split(b'\0')[0].decode('latin-1')
            print('#core-text ' + msg, flush=True)

    if a.patch and a.update_draw:
        m.observe[core['ST7735S_FillRect']] = core_fill
    if a.texts or (a.patch and a.update_draw):
        m.observe[core['UI_PrintString']] = core_text

    # The flash is read by driving pins: until its chip select, the clock, the data line and the LCD's chip select are
    # outputs (DIR bit clear; inputs at reset), nothing is sent and the pulled-up MISO reads 0xFF. On a radio the
    # core once read the waiting patch this way and dropped it (2026-12-08).
    PA_DIR, PB_DIR = 0x1E5008, 0x1E5048
    p.regs.setdefault(PA_DIR, 0xFFFFFFFF)
    p.regs.setdefault(PB_DIR, 0xFFFFFFFF)

    def core_ext_read(c):                       # the core reads the settings or the waiting patch
        if p.regs[PA_DIR] & 1 << 3 or p.regs[PB_DIR] & (1 << 0 | 1 << 1 | 1 << 5):
            bus.write(c.R[1], bytes([255]) * c.R[2])
            return ret()
        off = c.R[0] - 0x0CA000
        got = (waiting_patch[off:off + c.R[2]] if a.patch and 0 <= off < len(waiting_patch)
               else ext_image[c.R[0]:c.R[0] + c.R[2]])
        bus.write(c.R[1], bytes(got) + bytes([255]) * (c.R[2] - len(got)))
        ret()

    for n, f in (('EXTFLASH_Read', core_ext_read),):
        if n in core:
            m.observe[core[n]] = f

    def sync(at, n):                             # the window shows the new bytes
        s = at & ~31
        e = (at + n + 31) & ~31
        if APP <= s and e <= APP_END:
            xip[s - APP:e - APP] = crypt(s, bytes(nor[s:e]))

    def allowed(at, n):
        ok = (0xA000 <= at and at + n <= 0x7B000) if state['sym'] is core else (0x56000 <= at and at + n <= 0x7B000)
        if not ok:
            outside.append((at, n))
        return ok

    def flash(c):
        s, R = state['sym'], cpu.R
        if c.pc == s['FLASH_Read']:
            bus.write(R[1], bytes(nor[R[0]:R[0] + R[2]]))
        elif c.pc == s['FLASH_Erase4K']:
            if allowed(R[0], 0x1000):
                nor[R[0]:R[0] + 0x1000] = b'\xFF' * 0x1000
                sync(R[0], 0x1000)
        else:
            d = bus.read(R[1], R[2])
            if allowed(R[0], R[2]):
                for k, v in enumerate(d):
                    nor[R[0] + k] &= v
                sync(R[0], R[2])
        ret()

    def drop(at, n):                             # the code made from what was there: until then the old one runs, as with the CPU's cache
        for d in (cpu.fast, cpu.cache, m.hot):
            for pc in [x for x in d if at <= x < at + n]:
                del d[pc]
    rom_call = m.rom.call

    def ram(c):
        s = state['sym']
        if c.pc in (s['FLASH_Read'], s['FLASH_Erase4K'], s['FLASH_Program']):
            flash(c)
        elif c.pc == s.get('FLASH_DropCache'):
            drop(cpu.R[0], cpu.R[1])
            ret()
        elif s['__ramfunc_start'] <= c.pc < s['__ramfunc_end']:
            c.step()
        else:
            rom_call(c)
    m.rom.call = ram
    low = ()
    ptt = [0]                                    # the PTT switches: PA4 and PA12, held low
    ptt_until = 0                                # timed releases also work while the radio silences the cable in TX
    ptt_steps = []

    def ptt_next():
        nonlocal ptt_until
        if not ptt_steps:
            ptt[0] = ptt_until = 0
            if a.pins:
                print('#ptt-step -', flush=True)
            return
        side, duration = ptt_steps.pop(0)
        ptt[0] = (0x10 if 'a' in side else 0) | (0x1000 if 'b' in side else 0)
        ptt_until = state['ticks'] + int(duration) if duration else 0
        if a.pins:
            print('#ptt-step', side, flush=True)
    for at in (0x1E5004, 0x1E5044, 0x1E5084, 0x1E50C4):      # the ports' inputs: nothing pressed
        p.read_hooks[at] = lambda base: 0xFFFF
    p.read_hooks[0x1E5004] = lambda base: 0xFFFF & ~ptt[0]
    pa_pull_up, ptt_pins = 0x1E5010, 0x1010        # PA pull-up register, PA4 and PA12
    if a.ptt_no_pulls:
        # Model floating paddle inputs reading low, independently of a physically held contact.
        p.read_hooks[0x1E5004] = lambda base: 0xFFFF & ~(ptt[0] | (ptt_pins & ~p.regs.get(pa_pull_up, 0)))

        def cw_sidetone(c):
            if c.R[0] == 700:
                print('#cw-sidetone', flush=True)

        m.observe[sysm['RADIO_Beep']] = cw_sidetone
    p.read_hooks[0x1E3100] = lambda base: p.regs[base] | 0x80
    if a.boot_adc is not None:
        p.read_hooks[0x1E3104] = lambda base: a.boot_adc
    if a.equals:                                 # = alone held at power-on: the menu at its hidden items
        p.read_hooks[0x1E5084] = lambda base: 0xFFFB
    if a.held:
        low = ('UPDATE_Requested',)

    for s in (core, sysm):
        for n in ('SYSTEM_DelayMs', 'SYSTEM_DelayUs', 'delay', 'delay_us', 'udelay'):
            if n in s:
                m.observe[s[n]] = lambda c: ret(c.R[0])
    clock = [0]                                  # every look at the clock: a millisecond later

    def ms(c):
        clock[0] += 1
        ret(clock[0])
    m.observe[sysm['SYSTEM_Ms']] = ms
    if 'SYSTEM_WaitUntil' in sysm:
        m.observe[sysm['SYSTEM_WaitUntil']] = lambda c: ret()
    if low:
        m.observe[core['UPDATE_Requested']] = lambda c: ret(1)
    lcd_text = []

    def note(what, stop=False):
        def f(c):
            print('%-28s after %9d steps' % (what, cpu.steps), flush=True)
            state['what'] = what
            if stop:
                raise StopIteration
        return f

    def entered(c):
        note('the system starts')(c)
        state['sym'] = sysm
    if a.serve:
        ext = bytearray(ext_image if a.ext else bytes([255]) * 0x200000)
        waiting, held = [], [(0, 9, 10, 11, 13)[a.boot_watch or 0], 60 if a.boot_watch else 0]
        ble_in = bytearray()
        cable_paused = False

        pb10, sw, later = [1], [0], [-1]
        lcd_last = [None]
        bt_peer = [0, -1, False, False]
        if a.lcd:                                # MADCTL 0xA8 (row/column exchange) addresses columns 32..159
            m.lcd.W = m.lcd.H = 162
            m.lcd.ram = [[0] * 162 for _ in range(162)]

        def keys(c):
            if later[0] >= 0 and not pb10[0]:
                held[:] = [later[0], 60]
                later[0] = -1
            if held[1]:
                held[1] -= 1
                ret(held[0])
            else:
                ret(255)

        def ext_read(c):
            bus.write(c.R[1], bytes(ext[c.R[0]:c.R[0] + c.R[2]]))
            ret()

        def ext_ok(at, n):
            good = at + n <= 0xB000 or 0xB000 <= at and at + n <= 0xC000 or 0xC0000 <= at and at + n <= 0xC8000 or 0xC8000 <= at and at + n <= 0xC9000 or 0xC9000 <= at and at + n <= 0x100000 or 0x100000 <= at and at + n <= 0x200000
            if not good:
                print('EXT WRITE OUTSIDE %x' % at, flush=True)
            return good

        def ext_erase(c):
            at = c.R[0]
            if ext_ok(at, 0x1000):
                ext[at:at + 0x1000] = bytes([255]) * 0x1000
            ret(0)

        def ext_prog(c):
            if ext_ok(c.R[0], c.R[2]):
                for k, v in enumerate(bus.read(c.R[1], c.R[2])):
                    ext[c.R[0] + k] &= v
            ret(0)

        def lcd_pixels():
            return b''.join(struct.pack('>128H', *m.lcd.ram[y][32:160]) for y in range(128))

        def serve_line():
            nonlocal rx_settle_ms
            print('.', flush=True)           # nothing left: the next line
            line = sys.stdin.readline()
            if not line or line.startswith('QUIT'):
                raise StopIteration
            if line.startswith('KEY '):      # KEY n [polls]: a physical key, down for a number of keyboard reads
                key, *polls = line[4:].split()
                held[:] = [int(key), int(polls[0]) if polls else 60]
                line = ''
            if line.startswith('PTT '):      # PTT a|b|ab|- [ticks]: hold the switches, optionally for a fixed time
                w, *duration = line[4:].split()
                ptt_steps[:] = [(w, duration[0] if duration else None)]
                ptt_next()
                line = ''
            if line.startswith('PTTSEQ '):   # e.g. PTTSEQ b 100 - 25 a 100, without serial activity during TX
                args = line[7:].split()
                ptt_steps[:] = zip(args[::2], args[1::2])
                ptt_next()
                line = ''
            if line.startswith('KEYLATER '):  # as KEY, once the power-hold latch is low
                later[0] = int(line[9:])
                line = ''
            if line.startswith('EXT '):      # the external flash as it is now, into a file
                open(line[4:].strip(), 'wb').write(ext)
                line = ''
            if line.startswith('ELAPSE '):   # advance the application clock for tests with long timers
                at = sysm['gAppsUptimeMs']
                now, = struct.unpack('<I', bus.read(at, 4))
                bus.write(at, struct.pack('<I', (now + int(line[7:])) & 0xFFFFFFFF))
                line = ''
            if a.bt and line.startswith('BTPAIR '):
                phase, *pin = line[7:].split()
                connected = phase != 'drop'
                if connected and bus.read(sysm['s_conn'], 1) == b'\0':
                    bus.write(sysm['s_closing'], b'\0')
                    bus.write(sysm['s_handle'], b'\x40\0')
                bus.write(sysm['s_conn'], bytes([connected]))
                bt_peer[:] = [{'drop': 0, 'link': 0, 'pin': 1, 'done': 2, 'bonded': 2, 'failed': 3}[phase],
                              int(pin[0]) if pin else -1, phase in ('done', 'bonded'), phase == 'done']
                line = ''
            if line.startswith('SWITCH '):
                sw[0] = int(line[7:])
                line = ''
            if line.startswith('RX '):       # RX f [raw RSSI [receiver settle in ms]], f in 10 Hz; 1 everywhere, 0 none
                freq, *level = line[3:].split()
                signal[0] = int(freq)
                signal_rssi[0] = int(level[0]) if level else 180
                rx_settle_ms = int(level[1]) if len(level) > 1 else 0
                line = ''
            if line.startswith('TUNED'):     # report the synthesizer frequency, including the transmitted offset
                print('#tuned', bk.get(0x38, 0) | bk.get(0x39, 0) << 16, flush=True)
                line = ''
            if line.startswith('BATT '):     # BATT 694: the battery's ADC result, 10.875 mV a step. BATT 540 3000 600: 540 for 3000 looks, then 600
                batt = [int(x) for x in line[5:].split()] + [0, 0]
                def adc(base, b=batt):
                    if b[1]:
                        b[1] -= 1
                        if not b[1]:
                            b[0] = b[2]
                    return b[0]
                p.read_hooks[0x1E3104] = adc
                line = ''
            if line.startswith('DTMF '):     # DTMF D123D: heard, while there is a signal
                dtmf[:] = ['0123456789ABCD*#'.index(x) for x in line[5:].strip()]
                line = ''
            if line.startswith('LCDSTATE'):   # count LCD pixel windows without dumping the framebuffer
                print('#lcdstate %d' % m.lcd.frames, flush=True)
                line = ''
            if line.startswith('LCD'):        # LCD: #lcd, SYSTEM_Ms's count, and 128x128 RGB565 hex, or same
                px = lcd_pixels()
                print('#lcd %d %s' % (clock[0], 'same' if px == lcd_last[0] else px.hex()), flush=True)
                lcd_last[0] = px
                line = ''
            if line.startswith('FSK '):      # FSK hex: a packet at the BK4819's modem, as a transmitter's FIFO had it
                fsk[:] = [bytes.fromhex(line[4:]), -2]
                line = ''
            if (a.ble_link or a.uart_hex) and line.startswith('UART '):
                if not cable_paused:
                    waiting.extend(bytes.fromhex(line[5:]))
                return b''
            return line.strip().encode() + b'\r\n' if line.strip() else b''

        def uart_pause(c):
            nonlocal cable_paused
            cable_paused = bool(c.R[0])
            waiting.clear()
            ret()

        def uart_rx(c):
            if not waiting and not a.ble_link:
                waiting.extend(serve_line())
            n = min(c.R[1], len(waiting))
            if n:
                bus.write(c.R[0], bytes(waiting[:n]))
                del waiting[:n]
            ret(n)

        def ble_tick(c):
            if not ble_in:
                ble_in.extend(serve_line())
            n = min(len(ble_in), 128)
            if not n:
                ret()
                return
            # Model one received packet. Use a spare part of scratch for the test packet.
            at = sysm['gScratch'] + 0x3F80
            bus.write(at, bytes(ble_in[:n]))
            del ble_in[:n]
            c.R[0], c.R[1] = at, n
            c.pc = sysm['MON_BtReceive']

        def ble_tx(c):
            n = c.R[1] & 0xFFFF
            sys.stdout.write(bus.read(c.R[0], n).decode('latin1'))
            ret(n)

        def wired_output(at, n):
            data = bus.read(at, n)
            if a.ble_link or a.uart_hex:
                print('#uart-out ' + data.hex(), flush=True)
            else:
                sys.stdout.write(data.decode('latin1'))

        def uart_tx(c):
            wired_output(c.R[0], c.R[1])
            ret()

        def uart_start(c):
            n = c.R[1]                           # whole lines: "." above would land in the middle of one
            wired_output(c.R[0], n)
            ret(n)

        if 'UART_PauseRx' in sysm:
            m.observe[sysm['UART_PauseRx']] = uart_pause
        if a.ble_link:
            m.observe[sysm['BTLE_Tick']] = ble_tick
            m.observe[sysm['BT_Send']] = ble_tx
        for n, f in (('EXTFLASH_Init', lambda c: ret()), ('EXTFLASH_ReadId', lambda c: ret(0xC46015)), ('EXTFLASH_Read', ext_read),
                     ('EXTFLASH_Erase4K', ext_erase), ('EXTFLASH_Program', ext_prog), ('EXTFLASH_ReadStatus', lambda c: ret()),
                     ('UART_Receive', uart_rx), ('UART_Send', uart_tx), ('UART_SendStart', uart_start), ('KEYBOARD_Poll', keys)):
            m.observe[sysm[n]] = f
        def menu(c):                             # what the menu says at the bottom, as an event line
            s = lambda a: bus.read(a, 22).split(b'\0')[0].decode('latin1') if a else ''
            print('#menu %s|%s' % tuple(s(int.from_bytes(bus.read(c.R[0] + o, 4), 'little')) for o in (92, 96)), flush=True)
        m.observe[sysm['UI_MenuDraw']] = menu
        def adv_start(c):                        # Bluetooth advertising: what it would send, as an event line
            print('#adv %d %s' % (c.R[2] & 0xFFFF, bus.read(c.R[0], c.R[1] & 0xFF).hex()), flush=True)
            ret(1)

        def adv_stop(c):
            print('#adv off', flush=True)
            ret()
        for n, f in (('BT_LeAdvStart', adv_start), ('BT_LeAdvStop', adv_stop)):
            if n in sysm:
                m.observe[sysm[n]] = f
        bt = [0]

        def bt_init(c):                          # the serial link, or an app's own links
            if bool(c.R[0]) != bool(bt[0]):
                print('#bt %d' % bool(c.R[0]), flush=True)
            bt[0] = c.R[0]
            ret()

        def bt_disconnect(c):
            print('#bt-disconnect %04x' % c.R[0], flush=True)
            ret(0)
        if a.bt:                                 # no controller: on and off only
            for n, f in (('BT_Init', bt_init), ('BT_Raw', lambda c: (bt_init(c), ret(1))), ('BTLE_IsOn', lambda c: ret(int(bool(bt[0])))), ('BT_LeScanStart', lambda c: ret(1)), ('BT_LeScanStop', lambda c: ret()),
                         ('BT_LePoll', lambda c: ret(0)), ('BTLE_Tick', lambda c: ret()), ('malloc', lambda c: ret(0x4000)),
                         ('free', lambda c: ret())):
                m.observe[sysm[n]] = f
            for n, f in (('SMP_State', lambda c: ret(bt_peer[0])), ('SMP_Passkey', lambda c: ret(bt_peer[1] & 0xFFFFFFFF)),
                         ('SMP_IsEncrypted', lambda c: ret(bt_peer[2])), ('SMP_NewBond', lambda c: ret(bt_peer[3])),
                         ('ll_hci_disconnect', bt_disconnect)):
                if n in sysm:
                    m.observe[sysm[n]] = f
        bk = {}
        slept = [0]                              # ms waited with the transmitter on (REG_30) since the last packet
        if 'SYSTEM_DelayMs' in sysm:
            def delay_ms(c):
                slept[0] += c.R[0] if bk.get(0x30, 0) & 8 else 0
                ret()
            m.observe[sysm['SYSTEM_DelayMs']] = delay_ms
        bar, mark = [''], [0]

        def status(c):                           # what the top bar shows (UiStatus_t, ui/status.h), as an event line
            u = bus.read(sysm['gUiStatus'], 31)
            s = lambda b: b.split(b'\0')[0].decode('latin1')
            t = '%s|%s|%d|%d' % (s(u[12:29]), s(u[4:10]), u[10] | u[11] << 8, u[29])
            if t != bar[0]:
                bar[0] = t
                print('#bar ' + t, flush=True)
            if u[0] != mark[0]:                  # its place on the left: UI_F_
                mark[0] = u[0]
                print('#mark %d' % u[0], flush=True)
        m.observe[sysm['sleep_tick' if 'sleep_tick' in sysm else 'BATTERY_Level']] = status
        signal = [0]
        signal_rssi = [180]
        rx_settle_ms = rx_ready_ms = 0
        fsk, air, dtmf = [], [], []

        def uptime_ms():
            return int.from_bytes(bus.read(sysm['gAppsUptimeMs'], 4), 'little')

        def carrier_here():
            return (bk.get(0x30, 0) and signal[0] in (1, bk.get(0x38, 0) | bk.get(0x39, 0) << 16)
                    and (not rx_settle_ms or uptime_ms() >= rx_ready_ms))

        def fsk_there():
            return fsk and bk.get(0x59, 0) & 0x1000 and bk.get(0x3F, 0) & 0x1000

        def bk_read(c):
            if c.R[0] == 0x0C and (fsk_there() or bk.get(0x59, 0) & 0x800):
                return ret(1 | (2 if carrier_here() else 0))   # the squelch's bit beside the interrupt's
            if c.R[0] == 0x0C and dtmf and signal[0] == 1:
                return ret(3)
            if c.R[0] in (0x0C, 0x67):
                heard = carrier_here()
                if c.R[0] == 0x0C:
                    return ret(2 if heard else 0)
                return ret(signal_rssi[0] if heard else 60)
            if c.R[0] == 0x5F and fsk:
                b, n = fsk
                fsk[1] = n + 2
                v = b[n] | b[n + 1] << 8 if n + 1 < len(b) else 0
                if n + 2 >= len(b):
                    fsk.clear()
                return ret(v)
            return ret(bk.get(c.R[0], 0))
        m.observe[sysm['BK4819_ReadRegister']] = bk_read

        def bk_write(c):
            nonlocal rx_ready_ms
            r, v = c.R[0], c.R[1]
            bk[r] = v
            if rx_settle_ms and r == 0x30 and v == 0xBFF1:
                rx_ready_ms = uptime_ms() + rx_settle_ms
            if r == 0x59 and v & 0x8000:
                air.clear()
            if r == 0x5F:
                air.extend((v & 255, v >> 8 & 255))
            if r == 0x59 and v & 0x800:          # the modem sends what is in its FIFO, as an event line
                print('#fsk %d %d %s %d %d' % (bk.get(0x38, 0) | bk.get(0x39, 0) << 16, bk.get(0x36, 0), bytes(air).hex(), bk.get(0x72, 0), slept[0]), flush=True)
                slept[0] = 0
            if r == 0x02:                        # the flags that were there
                bk[2] = 0x8000 if bk.get(0x59, 0) & 0x800 else 0
                if dtmf and signal[0] == 1:
                    bk[2], bk[0x0B] = 0x800, dtmf.pop(0) << 8
                elif fsk_there():
                    k = (bk.get(0x5E, 0) & 7) * 2
                    bk[2] = 2 if fsk[1] < 0 else 0x1000 if fsk[1] + k < len(fsk[0]) else 0x3000
                    fsk[1] = max(fsk[1], 0)
            ret()
        m.observe[sysm['BK4819_WriteRegister']] = bk_write
        if 'BK4819_TxOn' in sysm:
            def trace_ptt(c):
                if ptt[0]:
                    print('#ptt-tx', bk.get(0x38, 0) | bk.get(0x39, 0) << 16, flush=True)
            m.observe[sysm['BK4819_TxOn']] = trace_ptt
        if a.calib:
            for n, v in (('CALIB_Present', lambda c: 1), ('CALIB_PaBias', lambda c: 40 if c.R[1] & 255 else 100), ('CALIB_PaGain', lambda c: 0x80)):
                m.observe[sysm[n]] = lambda c, v=v: ret(v(c))
        skip_lcd = {'ST7735S_Init', 'ST7735S_SetWindow', 'ST7735S_PushPixel', 'ST7735S_End', 'ST7735S_FillRect'}
        for n in sysm if not a.lcd else ():      # skip drawing, but run the power state machine and its pin writes
            if n in skip_lcd or n in ('UI_PrintString', 'UI_MainDraw', 'UI_PrintPadded'):
                m.observe[sysm[n]] = lambda c: ret()
        if a.texts or a.update_draw:
            def fill(c):
                x, y, w, h = (c.R[i] & 255 for i in range(4))
                if a.texts and w == 128 and h == 128:
                    print('#cls', flush=True)
                if a.update_draw and y == 66 and h == 6:
                    print('#update-bar', x, w, flush=True)
                if not a.lcd:
                    ret()
            m.observe[sysm['ST7735S_FillRect']] = fill
        if a.texts:
            def text(c):
                if sw[0] < 0 and bus.read(c.R[0], 7) == b'OFF NOW':
                    sw[0] = -sw[0]
                print('#text %d %d %s' % (c.R[2] & 255, c.R[1] & 255, bus.read(c.R[0], 24).split(b'\0')[0].decode('latin1')), flush=True)
                if not a.lcd:
                    ret()

            def latch(base, v):
                if v >> 10 & 1 != pb10[0]:
                    pb10[0] = v >> 10 & 1
                    print('#latch %d' % pb10[0], flush=True)
            m.observe[sysm['UI_PrintString']] = m.observe[sysm['UI_PrintPadded']] = text
            p.write_hooks[0x1E5040] = latch
        ak, ad = [], []                          # the AES block (src/driver/aes.c)

        def aes_con(base, v):
            if v & 1 and len(ak) >= 4 and len(ad) >= 4:
                o = aes.encrypt(b''.join(ak[-4:]), b''.join(ad[-4:]))[::-1]
                if os.environ.get('EMU_AES_BAD'):
                    o = bytes(16)
                for i in range(4):
                    p.regs[0x1E430C + 4 * i] = int.from_bytes(o[4 * i:4 * i + 4], 'little')
            p.regs[0x1E4300] = 0
            ak[:-4] = []
            ad[:-4] = []
        p.write_hooks[0x1E4300] = aes_con
        p.write_hooks[0x1E4308] = lambda base, v: ak.append(v.to_bytes(4, 'little'))
        p.write_hooks[0x1E4304] = lambda base, v: ad.append(v.to_bytes(4, 'little'))
        if a.pins:                               # PB6 lamp, PB7 backlight, PB8 speaker, PB9 green; PR0 red
            if a.lcd:
                m.lcd.on_display = lambda on: print('#panel %d' % on, flush=True)
                m.lcd.on_power_command = lambda cmd, frames: print('#lcd-power %02x %d %d' % (cmd, clock[0], frames), flush=True)
            pb_last = [None]
            pb_old = p.write_hooks.get(0x1E5040)

            def pb_watch(base, v):
                if pb_old:
                    pb_old(base, v)
                mask = (1 << 6) | (1 << 7) | (1 << 8) | (1 << 9)
                if pb_last[0] is None or (v ^ pb_last[0]) & mask:
                    pb_last[0] = v
                    print('#pb %04x' % (v & 0xFFFF), flush=True)
            p.write_hooks[0x1E5040] = pb_watch
            pr_last = [-1]

            def pr_watch(reg, v):
                if (v ^ pr_last[0]) & 1:
                    print('#pr %02x' % v, flush=True)
                pr_last[0] = v
            p.p33_watch = pr_watch
        seed = [1]

        def rand(base):
            seed[0] = seed[0] * 1103515245 + 12345 & 0xFFFFFFFF
            return seed[0]
        p.read_hooks[0x1E3B00] = p.read_hooks[0x1E3B04] = rand
        def power_switch(base):                  # PB11 low: the power switch is on. SWITCH 1: off while the latch is low; SWITCH -n: off for n looks once OFF NOW is printed
            if sw[0] < 0:
                return 0xF7FF
            if sw[0] > 1:
                sw[0] -= 1
                return 0xFFFF
            return 0xFFFF if sw[0] and not pb10[0] else 0xF7FF
        p.read_hooks[0x1E5044] = power_switch
        a.limit = 1 << 60
    m.observe[core['CORE_Main']] = note('the core')
    m.observe[core['UART_Init' if a.held and a.texts else 'UPDATE_Mode']] = note('the update mode', True)
    m.observe[sysm['_start']] = entered

    def tick(c):
        if a.boot_lcd and not state['ticks']:
            print('#boot-lcd ' + lcd_pixels().hex(), flush=True)
        if a.ptt_no_pulls and not state['ticks']:   # APP_Init set the pulls before the first tick
            p.regs[pa_pull_up] = p.regs.get(pa_pull_up, 0) & ~ptt_pins
        state['ticks'] += 1
        if ptt_until and state['ticks'] >= ptt_until:
            ptt_next()
        if state['ticks'] > a.ticks and not a.serve:
            note('the main loop ran %d times' % a.ticks, True)(c)
    if not a.serve:                              # its flash is always busy: the radio's new name is not kept, without the wait
        m.observe[sysm['EXTFLASH_Program']] = lambda c: ret(0xFFFFFFFF)
    m.observe[sysm['APP_Init']] = note('APP_Init')
    m.observe[sysm['APP_Tick']] = tick
    # the system's own addresses may be another function's in the core's eyes: only the system area is observed there
    err = None
    try:
        m.run(a.limit)
        err = 'too many steps'
    except StopIteration:
        pass
    except Exception as e:      # noqa: BLE001
        err = repr(e)
    if err:
        s = state['sym']
        near = min(((n, cpu.pc - v) for n, v in s.items() if 0 <= cpu.pc - v < 0x4000), key=lambda t: t[1], default=('?', 0))
        print('stopped at pc %x (%s+%#x): %s' % (cpu.pc, near[0], near[1], err))
    ok = err is None and not outside
    if not a.held:
        # APP_Init's PC6 guard: the pin is an input with no pull-up, pull-down or digital input. The host executes the
        # guard itself; this is the boot sequence around it, on the real image.
        c = 0x1E5080
        bit = 1 << 6
        d, pu, pd, die = (p.regs.get(c + n, 0) for n in (8, 16, 20, 12))
        pc6 = bool(d & bit) and not (pu & bit or pd & bit or die & bit)
        print('PC6 after APP_Init: DIR %#x PU %#x PD %#x DIE %#x' % (d, pu, pd, die), flush=True)
        if not pc6:
            print('FAIL: PC6 is not an input with no pulls and no digital input after APP_Init', flush=True)
        ok &= pc6
    if outside:
        print('writes outside: ' + str(outside[:4]))
    if a.patch and not a.held:
        have = bytes(xip[0x6000:0x52000])
        print('the system in flash is the %s one' % ('new' if have == want else 'old' if have == old else 'DAMAGED'))
        ok &= have == want
        if a.update_draw:
            tail = core_bar[1:]
            painted = [x + w - 14 for x, w in tail]
            steady = (core_bar[:1] == [(14, 100)] and core_pc[:1] == [0] and core_pc[-1:] == [100]
                      and 50 in core_pc and core_pc[1:] == painted and all(w > 0 for _, w in tail)
                      and [x - 14 for x, _ in tail] == [0] + painted[:-1])
            print('patch LCD: %s (%s%%)' % ('adds columns through verification and copy' if steady else 'FAIL', core_pc))
            ok &= steady
    ok &= bytes(xip[0x100:0x6000]) == image[:0x5F00]
    ok &= state['what'] == ('the update mode' if a.held else 'the main loop ran %d times' % a.ticks)
    print('ok' if ok else 'FAIL')
    return 0 if ok else 1


if __name__ == '__main__':
    sys.exit(main())
