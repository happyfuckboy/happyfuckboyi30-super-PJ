"""GD13MY 블루투스(Parrot) 모듈 흉내. 에뮬레이터의 COM4에 연결한다.

COM4는 외부 직렬 칩(quart.dll)의 첫 채널이다: 주소 0x18000000, 레지스터 간격 2바이트, 인터럽트 GPIO 28.
리셋은 GPIO3의 28번이다. 주소는 순정 ROM의 default.hv, 리셋 선은 부팅 중 관찰로 확인했다. 명령은 CR/LF로 끝나는 글자이며, 모르는 명령에는 OK만 답한다.
"""
import os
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
    '*PGMT=P1': ('*PGMT:P1,1',),
    '*PLPD=?': ('*PLPD:1',),
    '*PLPD': (f"*PLPD:P1,'TEST PHONE',{PHONE},7A020C,1,1,1,1",),
}

# 서비스 번호와 상태. 순정이 *PBSN을 처리하는 코드에서 읽었고, 이름은 저장 위치와 동작으로 짐작했다.
CALL, MUSIC, CONTROL = 1, 3, 5
CONNECTED, FAILED, CLOSED = 0, 1, 3
PLAY_KEY, PAUSE_KEY, NEXT_KEY, PREVIOUS_KEY = 5, 6, 8, 4
PLAYING, STOPPED = 1, 2
TITLE, ARTIST = 1, 2
SONGS = (('첫 번째 시험 곡', '시험 가수'), ('아주 긴 제목이 화면에서 어떻게 잘리는지 보는 두 번째 시험 곡', '다른 가수'))
CONNECT_SECONDS = 2.0
FAIL_SECONDS = 5.0


def read_scenario(text):
    """'60:loss,150:back'을 [(60.0, 'loss'), (150.0, 'back')]로 바꾼다. 시각은 리셋이 풀린 뒤의 초."""
    steps = (step.split(':') for step in text.split(',') if step)
    return [(float(seconds), action) for seconds, action in steps]


class ParrotModule:
    """글자 명령을 받아 응답 줄을 만든다.

    환경변수 PARROT_SCENARIO로 상황을 만든다: 신호가 끊김(loss, 경고가 나중), 신호가 끊김(warn, 경고가 먼저), 폰이 스스로 끊음(leave), 폰이 돌아옴(back).
    PARROT_DEAF는 주소를 알린 뒤 명령을 못 듣는 시간(초)이다. 모듈의 준비가 늦은 경우를 흉내 낸다.
    """

    def __init__(self, send, log):
        self.send_bytes = send
        self.log = log
        self.buffer = bytearray()
        self.queue = deque()
        self.scenario = read_scenario(os.environ.get('PARROT_SCENARIO', ''))
        self.events = []
        self.phone_near = True
        self.services = set()
        self.song = 0
        self.key_down = False
        self.deaf_seconds = float(os.environ.get('PARROT_DEAF', '0'))
        self.deaf_until = 0.0

    def later(self, seconds, line):
        self.queue.append((monotonic() + seconds, line))

    def boot(self):
        self.buffer.clear()
        self.queue.clear()
        self.services.clear()
        now = monotonic()
        self.deaf_until = now + BOOT_SECONDS + 0.2 + self.deaf_seconds
        self.events = [(now + seconds, action) for seconds, action in self.scenario]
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
            deaf = monotonic() < self.deaf_until
            self.log(f'> {line}' + (' (못 들음)' if deaf else ''))
            if not deaf:
                self.command(line)

    def command(self, line):
        name = line[2:] if line.upper().startswith('AT') else line
        for answer in ANSWERS.get(name, ()):
            self.say(answer)
        self.say('OK')
        if name.startswith('*PBSC=P1,'):
            _, turn_on, service = name.split(',')
            self.connect(int(service)) if turn_on == '1' else self.close({int(service)})
        elif name.startswith('*PKEV='):
            self.press(int(name[6:].split(',')[0]))
        elif name.startswith('*DGED='):
            self.tell_song()

    def press(self, key):
        """순정은 한 번 누를 때 같은 명령을 두 번 보낸다. 둘째에서 폰이 반응한 것으로 친다."""
        self.key_down = not self.key_down
        if self.key_down or CONTROL not in self.services:
            return
        if key in (NEXT_KEY, PREVIOUS_KEY):
            self.song = (self.song + (1 if key == NEXT_KEY else -1)) % len(SONGS)
        self.say(f'*DGPS:P1,{STOPPED if key == PAUSE_KEY else PLAYING},0')
        self.tell_song()

    def tell_song(self):
        title, artist = SONGS[self.song]
        self.say(f"*DGED:P1,{TITLE},'{title}'")
        self.say(f"*DGED:P1,{ARTIST},'{artist}'")

    def connect(self, service):
        if not self.phone_near:
            self.later(FAIL_SECONDS, f'*PBSN:P1,{FAILED},{service}')
            # 링크 실패도 알려야 순정이 다음 시도를 한다.
            self.later(FAIL_SECONDS, f'*PSBD:P1,{FAILED}')
            return
        if not self.services:
            self.later(CONNECT_SECONDS, f'*PSBD:P1,{CONNECTED}')
        # 폰은 통화가 붙으면 음악과 곡 제어도 이어서 연결한다.
        wanted = (CALL, MUSIC, CONTROL) if service == CALL else (service,)
        for order, item in enumerate(item for item in wanted if item not in self.services):
            self.later(CONNECT_SECONDS + 0.2 + order, f'*PBSN:P1,{CONNECTED},{item}')
            self.services.add(item)

    def close(self, services):
        for service in sorted(services & self.services, reverse=True):
            self.say(f'*PBSN:P1,{CLOSED},{service}')
            self.services.discard(service)
        if not self.services:
            self.say(f'*PSBD:P1,{CLOSED}')

    def act(self, action):
        self.log(f'# {action}')
        self.phone_near = action == 'back'
        # 순정은 이 경고를 받아야 다시 연결하기를 되풀이한다. 실제 모듈이 경고를 언제 보내는지는 모른다.
        warning = '*PWNG:2,P1' if self.services else None
        if action == 'warn' and warning:
            self.say(warning)
        if not self.phone_near:
            self.close(set(self.services))
        if action == 'loss' and warning:
            self.say(warning)

    def poll(self):
        now = monotonic()
        while self.events and self.events[0][0] <= now:
            self.act(self.events.pop(0)[1])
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
