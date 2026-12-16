"""Exercise the local BLE pairing screen with a modelled phone and the real LCD driver."""
import re
import subprocess
import sys


def check_pairing(folder):
    with subprocess.Popen(
        [sys.executable, 'emu/boot_chain.py', '--isa', '../pi32v2-isa', '--dir', folder,
         '--serve', '--lcd', '--texts', '--pins', '--bt'],
        stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True, encoding='latin-1', bufsize=1,
    ) as radio:
        events = []

        def send(command=''):
            start = len(events)
            radio.stdin.write((command if command.startswith('!') else command + '\n!ping') + '\n\n')
            radio.stdin.flush()
            for line in radio.stdout:
                events.append(line.strip())
                if line.startswith('@ok'):
                    return events[start:]
            raise RuntimeError(f'No reply to {command!r}')

        def uptime():
            return int(next(re.search(r'up_ms (\d+)', line)[1] for line in send('!state') if 'up_ms ' in line))

        def wait(ms):
            start = len(events)
            until = uptime() + ms
            while uptime() < until:
                for _ in range(25):
                    send()
            return events[start:]

        def press(code):
            start = len(events)
            send(f'KEY {code}')
            for _ in range(55):
                send()
            return events[start:]

        def saw(lines, message):
            assert any(message in line for line in lines), (message, lines[-20:])

        def steady(lines):
            assert '#cls' not in lines, 'pairing screen repainted in full'
            assert not any(line.startswith(('#lcd-power 10 ', '#lcd-power 28 ')) for line in lines), 'LCD powered down'
            assert not any(line.startswith('#pb ') and not (int(line[4:], 16) & 0x80) for line in lines), 'backlight went out'

        try:
            send()
            press(5)
            for _ in range(4):
                press(7)
            press(5)
            press(7)
            send('BTPAIR bonded')
            asked = press(5)
            saw(asked, 'DISCONNECT TO PAIR?')
            untouched = asked + wait(1400) + press(8)
            assert not any('FIND RADIO VIA BLE' in line or line.startswith('#bt-disconnect') for line in untouched), (
                'opening or canceling the prompt interrupted the active link')
            saw(press(5), 'DISCONNECT TO PAIR?')
            closing = press(5) + wait(1500)
            saw(closing, '#bt-disconnect 0040')
            saw(closing, 'DISCONNECTING BT')
            assert not any('FIND RADIO VIA BLE' in line or re.match(r'#text 77 49 \d+ s$', line) for line in closing), (
                'pairing countdown began before the old link was gone')
            saw(send('BTPAIR drop') + wait(500), 'FIND RADIO VIA BLE')
            send('BTPAIR link')
            stalled = press(5)
            saw(stalled, '#bt-disconnect 0040')
            saw(stalled, 'DISCONNECTING BT')
            saw(send('BTPAIR drop') + wait(500), 'FIND RADIO VIA BLE')
            start = uptime()
            discovery = wait(16000)
            steady(discovery)
            assert any(re.match(r'#text 77 49 \d+ s$', line) for line in discovery), 'discovery countdown stopped'

            send(f'ELAPSE {start + 110000 - uptime()}')
            position = len(events)
            pin_start = uptime()
            send('BTPAIR pin 123456')
            pin = wait(16000)
            saw(events[position:], '123456')
            assert sum('123456' in line for line in events[position:]) == 1, 'PIN was repainted without a change'
            steady(pin)
            assert not any(line.startswith('#bt-disconnect') for line in events[position:]), 'discovery timer cut a live PIN'
            while_pin = press(5)
            steady(while_pin)
            assert not any(line.startswith('#bt-disconnect') or 'FIND RADIO VIA BLE' in line for line in while_pin), (
                'MENU canceled a PIN while the client was waiting for it')

            # Run the final ticks before the deadline so pairing can refresh the backlight.
            send(f'ELAPSE {pin_start + 119500 - uptime()}')
            position = len(events)
            wait(1100)
            saw(events[position:], 'BT PAIRING CLOSED')
            saw(events[position:], '#bt-disconnect 0040')
            retry = press(5)  # restart before the old link's disconnect event arrives
            saw(retry, 'DISCONNECTING BT')
            assert not any('123456' in line or 'BT PAIR FAILED' in line for line in retry), 'stale PIN leaked into retry'
            saw(send('BTPAIR drop') + wait(500), 'FIND RADIO VIA BLE')
            position = len(events)
            send('BTPAIR pin 654321')
            wait(500)
            saw(events[position:], '654321')

            saw(send('BTPAIR drop') + wait(500), 'BT LINK LOST')
            saw(press(5), 'FIND RADIO VIA BLE')
            send('BTPAIR pin 222222')
            position = len(events)
            send('BTPAIR failed')
            wait(500)
            saw(events[position:], 'BT PAIR FAILED')
            saw(events[position:], '#bt-disconnect 0040')
            send('BTPAIR drop')
            saw(press(5), 'FIND RADIO VIA BLE')
            send('BTPAIR pin 111111')
            wait(500)
            canceled = press(8)
            saw(canceled, '#bt-disconnect 0040')
            saw(canceled, 'BT PAIRING')

            send('BTPAIR drop')
            saw(press(5), 'FIND RADIO VIA BLE')
            position = len(events)
            send('BTPAIR done')
            wait(500)
            saw(events[position:], 'DEVICE PAIRED')
            assert not any(line.startswith('#bt-disconnect') for line in events[position:]), 'paired client was disconnected'
            saw(press(8), 'BT PAIRING')
            press(7)
            press(7)
            opened = press(5) + wait(600)
            saw(opened, 'ACTIVE LINKS')
            saw(opened, 'WAITING')
            disconnected = send('BTPAIR drop') + wait(700)
            saw(disconnected, 'NO LINK')
            steady(disconnected)
            saved = press(7) + wait(600)
            saw(saved, 'PAIRED DEVICES')
            saw(saved, 'BONDS')
            press(8)
            print(f'{folder}: pairing, live link status and the saved bonds page checked')
        finally:
            radio.stdin.close()
            radio.wait(timeout=10)


if __name__ == '__main__':
    check_pairing(sys.argv[1])
