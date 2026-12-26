"""GD13MY 블루투스(Parrot) 모듈 흉내. 에뮬레이터의 COM4에 연결한다.

COM4는 외부 직렬 칩(quart.dll)의 첫 채널이다: 주소 0x18000000, 레지스터 간격 2바이트, 인터럽트 GPIO 28.
리셋은 GPIO3의 28번이다. 주소는 순정 ROM의 default.hv, 리셋 선은 부팅 중 관찰로 확인했다. 명령은 CR/LF로 끝나는 글자이며, 모르는 명령에는 OK만 답한다.
"""
from collections import deque
from time import monotonic

BASE = 0x18000000
GPIO1_BASE = 0x48310000
GPIO1_IRQ = 29
GPIO3_BASE = 0x49052000
RESET_PIN = 1 << 28  # 내리면 모듈 정지, 올리면 다시 시작
DATA_OUT = 0x3c
PIN = 1 << 28
BOOT_SECONDS = 1.0

ADDRESS = '00267E000001'  # 시험용 가짜 주소. 순정은 콜론 없는 16진수 12자리만 읽는다

PHONE = '001122334455'  # 페어링된 것으로 꾸민 시험용 폰

# 질문 명령에 돌려줄 줄. 여기 없는 명령은 OK만 보낸다.
# 콜론 뒤에 빈칸을 넣으면 순정이 줄을 통째로 버린다.
ANSWERS = {
    '+CGMI': ('+CGMI:PARROT',),
    '+CGMM': ('+CGMM:CK5050P',),
    '+CGMR': ('+CGMR:1.00',),
    '+CGMREX': ("+CGMREX:'1.00',1,'1.00','1.00',0001",),
    '*PPAU?': ("*PPAU:1,'0000'",),
    '*PSFN?': ("*PSFN:'i30'",),
    '*PSCM?': ('*PSCM:0',),
    '*PSCA?': ('*PSCA:1',),
    '*PSDM?': ('*PSDM:0',),
    '*PBSM?': ('*PBSM:0',),
    '*PLPD=?': ('*PLPD:1',),
    '*PLPD': (f"*PLPD:P1,'TEST PHONE',{PHONE},7A020C,1,1,1,1",),
}


class ParrotModule:
    """글자 명령을 받아 응답 줄을 만든다."""

    def __init__(self, send, log):
        self.send_bytes = send
        self.log = log
        self.buffer = bytearray()
        self.queue = deque()

    def later(self, seconds, line):
        self.queue.append((monotonic() + seconds, line))

    def boot(self):
        self.buffer.clear()
        self.queue.clear()
        self.later(BOOT_SECONDS, '*PSTU')
        # 주소를 받아야 순정이 준비 상태로 보고 첫 명령을 보낸다.
        self.later(BOOT_SECONDS + 0.2, f'*PBDADDR:{ADDRESS}')

    def say(self, line):
        self.log(f'< {line}')
        self.send_bytes(f'\r\n{line}\r\n'.encode('utf-8'))

    def receive(self, value):
        if value not in b'\r\n':
            self.buffer.append(value)
            return
        line = self.buffer.decode('utf-8', 'replace').strip()
        self.buffer.clear()
        if line:
            self.log(f'> {line}')
            self.command(line)

    def command(self, line):
        name = line[2:] if line.upper().startswith('AT') else line
        for answer in ANSWERS.get(name, ()):
            self.say(answer)
        self.say('OK')

    def poll(self):
        now = monotonic()
        while self.queue and self.queue[0][0] <= now:
            self.say(self.queue.popleft()[1])


def attach(devices, uart_class, gpio_class, log):
    """에뮬레이터 장치 표에 모듈을 연결하고 ParrotModule을 돌려준다."""
    gpio = gpio_class(PIN)

    class QuartUart(uart_class):
        """레지스터가 2바이트 간격으로 놓인 16550 채널."""

        def __init__(self):
            super().__init__()
            self.latched = {}

        def is_latched(self, offset):
            """속도 설정 모드(LCR 7번 비트)에서는 IER, FCR 자리가 다른 레지스터가 된다."""
            return offset in (2, 4) and self.data[0x0c] & 0x80

        def update(self):
            gpio.set_input(PIN, self.irq_pending())

        def read(self, offset, size):
            if offset >= 16 or offset % 2:
                return 0
            if self.is_latched(offset):
                return self.latched.get(offset, 0)
            value = super().read(offset * 2, size)
            self.update()
            return value

        def write(self, offset, size, value):
            if self.is_latched(offset):
                self.latched[offset] = value & 0xff
            elif offset < 16 and offset % 2 == 0:
                super().write(offset * 2, size, value)
                self.update()

    uart = QuartUart()

    def send(data):
        uart.input.extend(data)
        uart.update()

    module = ParrotModule(send, log)
    reset_bank = devices[GPIO3_BASE][1]
    write_reset_bank = reset_bank.write

    def watch_reset(offset, size, value):
        before = reset_bank.read(DATA_OUT, 4) & RESET_PIN
        write_reset_bank(offset, size, value)
        after = reset_bank.read(DATA_OUT, 4) & RESET_PIN
        if after and not before:
            log('# 리셋 풀림')
            module.boot()

    reset_bank.write = watch_reset
    uart.peer = module.receive
    devices[BASE] = ('BT Parrot UART', uart)
    devices[GPIO1_BASE] = ('GPIO1', gpio)
    devices[0x48200000][1].sources[GPIO1_IRQ] = gpio
    return module
